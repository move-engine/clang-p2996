//===----------------- ModulesBuilder.cpp ------------------------*- C++-*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ModulesBuilder.h"
#include "Compiler.h"
#include "SourceCode.h"
#include "support/Logger.h"
#include "clang/Frontend/FrontendAction.h"
#include "clang/Frontend/FrontendActions.h"
#include "clang/Serialization/ASTReader.h"
#include "clang/Serialization/ModuleCache.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/StringMap.h"
#include <atomic>
#include <map>
#include <mutex>

namespace clang {
namespace clangd {

namespace {

// Create a path to store module files. Generally it should be:
//
//   {TEMP_DIRS}/clangd/module_files/{hashed-file-name}-%%%%%%/.
//
// {TEMP_DIRS} is the temporary directory for the system, e.g., "/var/tmp"
// or "C:/TEMP".
//
// '%%' means random value to make the generated path unique.
//
// \param MainFile is used to get the root of the project from global
// compilation database.
//
// TODO: Move these module fils out of the temporary directory if the module
// files are persistent.
llvm::Expected<llvm::SmallString<256>>
getUniqueModuleFilesPath(PathRef MainFile) {
  llvm::SmallString<128> HashedPrefix = llvm::sys::path::filename(MainFile);
  // There might be multiple files with the same name in a project. So appending
  // the hash value of the full path to make sure they won't conflict.
  HashedPrefix += std::to_string(llvm::hash_value(MainFile));

  llvm::SmallString<256> ResultPattern;

  llvm::sys::path::system_temp_directory(/*erasedOnReboot=*/true,
                                         ResultPattern);

  llvm::sys::path::append(ResultPattern, "clangd");
  llvm::sys::path::append(ResultPattern, "module_files");

  if (auto EC = llvm::sys::fs::create_directories(ResultPattern))
    return llvm::errorCodeToError(EC);
  llvm::sys::path::append(ResultPattern, HashedPrefix);

  llvm::SmallString<256> Result;
  if (auto EC = llvm::sys::fs::createUniqueDirectory(ResultPattern, Result))
    return llvm::errorCodeToError(EC);
  return Result;
}

// Get a unique module file path under \param ModuleFilesPrefix.
std::string getModuleFilePath(llvm::StringRef ModuleName,
                              PathRef ModuleFilesPrefix) {
  llvm::SmallString<256> ModuleFilePath(ModuleFilesPrefix);
  auto [PrimaryModuleName, PartitionName] = ModuleName.split(':');
  llvm::sys::path::append(ModuleFilePath, PrimaryModuleName);
  if (!PartitionName.empty()) {
    ModuleFilePath.append("-");
    ModuleFilePath.append(PartitionName);
  }

  ModuleFilePath.append(".pcm");
  return std::string(ModuleFilePath);
}

// FailedPrerequisiteModules - stands for the PrerequisiteModules which has
// errors happened during the building process.
class FailedPrerequisiteModules : public PrerequisiteModules {
public:
  ~FailedPrerequisiteModules() override = default;

  bool failed() const override { return true; }

  void adjustHeaderSearchOptions(HeaderSearchOptions &Options) const override {
    Options.PrebuiltModuleFiles.clear();
  }

  // FailedPrerequisiteModules can never be reused.
  bool
  canReuse(const CompilerInvocation &CI,
           llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem>,
           std::optional<llvm::MemoryBufferRef>) const override {
    return false;
  }
};

struct ModuleFile {
  ModuleFile(
      StringRef ModuleName, Path ModuleFilePath, Path Source,
      tooling::CompileCommand Command,
      llvm::SmallVector<std::pair<std::string, std::string>, 4> DepPaths)
      : ModuleName(ModuleName.str()), ModuleFilePath(std::move(ModuleFilePath)),
        Source(std::move(Source)), Command(std::move(Command)),
        DependencyPaths(std::move(DepPaths)) {}

  ModuleFile(const ModuleFile &) = delete;
  ModuleFile &operator=(const ModuleFile &) = delete;
  ~ModuleFile() {
    llvm::sys::fs::remove(ModuleFilePath);
    llvm::sys::fs::remove(llvm::sys::path::parent_path(ModuleFilePath));
  }

  PathRef getSource() const { return Source; }
  const tooling::CompileCommand &getCommand() const { return Command; }

  StringRef getModuleName() const { return ModuleName; }

  StringRef getModuleFilePath() const { return ModuleFilePath; }

  llvm::ArrayRef<std::pair<std::string, std::string>>
  getDependencyPaths() const {
    return DependencyPaths;
  }

private:
  std::string ModuleName;
  std::string ModuleFilePath;
  Path Source;
  tooling::CompileCommand Command;
  llvm::SmallVector<std::pair<std::string, std::string>, 4> DependencyPaths;
};

// One immutable provider map per selected project and change generation.
class ProviderSnapshot {
public:
  PathRef lookup(ProjectModules &MDB, StringRef Name) {
    std::call_once(Once, [&] { Sources = MDB.scanProviders(); });
    auto It = Sources.find(Name);
    return It == Sources.end() ? PathRef() : PathRef(It->second);
  }

  std::atomic<bool> Current{true};
  // Retry a missing name without cancelling unrelated builds on this snapshot.
  std::atomic<bool> RetryDiscovery{false};

private:
  std::once_flag Once;
  llvm::StringMap<Path> Sources;
};

class ReusablePrerequisiteModules : public PrerequisiteModules {
public:
  ReusablePrerequisiteModules(const GlobalCompilationDatabase &CDB,
                              std::optional<StringRef> Contents,
                              std::vector<std::string> Imports)
      : DirectImports(std::move(Imports)), CDB(CDB) {
    if (Contents)
      MainFileDigest = digest(*Contents);
  }

  const std::vector<std::string> DirectImports;
  std::shared_ptr<ProviderSnapshot> Providers;

  bool failed() const override { return false; }

  void adjustHeaderSearchOptions(HeaderSearchOptions &Options) const override {
    // Appending all built module files.
    for (const auto &RequiredModule : RequiredModules)
      Options.PrebuiltModuleFiles.insert_or_assign(
          RequiredModule->getModuleName().str(),
          RequiredModule->getModuleFilePath().str());
  }

  bool canReuse(const CompilerInvocation &CI,
                llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem>,
                std::optional<llvm::MemoryBufferRef>) const override;

  bool isModuleUnitBuilt(llvm::StringRef ModuleName) const {
    return BuiltModuleNames.contains(ModuleName);
  }

  void addModuleFile(std::shared_ptr<const ModuleFile> ModuleFile) {
    BuiltModuleNames.try_emplace(ModuleFile->getModuleName(),
                                 ModuleFile->getModuleFilePath());
    RequiredModules.emplace_back(std::move(ModuleFile));
  }

  llvm::SmallVector<std::pair<std::string, std::string>, 4>
  snapshotModulePaths(llvm::ArrayRef<std::string> Imports) const {
    llvm::SmallVector<std::pair<std::string, std::string>, 4> Snapshot;
    Snapshot.reserve(Imports.size());
    for (const auto &Name : Imports)
      Snapshot.emplace_back(Name, BuiltModuleNames.at(Name));
    return Snapshot;
  }

  bool matchesDependencies(const ModuleFile &MF,
                           llvm::ArrayRef<std::string> Imports) const {
    auto Paths = MF.getDependencyPaths();
    if (Paths.size() != Imports.size())
      return false;
    for (size_t I = 0; I != Paths.size(); ++I)
      if (Paths[I].first != Imports[I] ||
          Paths[I].second != BuiltModuleNames.at(Imports[I]))
        return false;
    return true;
  }

private:
  const GlobalCompilationDatabase &CDB;
  std::optional<FileDigest> MainFileDigest;
  llvm::SmallVector<std::shared_ptr<const ModuleFile>, 8> RequiredModules;
  // The paths are owned by the module files above. Record only the actual
  // imports of each module, never earlier siblings in the traversal.
  llvm::StringMap<StringRef> BuiltModuleNames;
};

bool IsModuleFileUpToDate(PathRef ModuleFilePath,
                          const PrerequisiteModules &RequisiteModules,
                          llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem> VFS) {
  HeaderSearchOptions HSOpts;
  RequisiteModules.adjustHeaderSearchOptions(HSOpts);
  HSOpts.ForceCheckCXX20ModulesInputFiles = true;
  HSOpts.ValidateASTInputFilesContent = true;

  clang::clangd::IgnoreDiagnostics IgnoreDiags;
  DiagnosticOptions DiagOpts;
  IntrusiveRefCntPtr<DiagnosticsEngine> Diags =
      CompilerInstance::createDiagnostics(*VFS, DiagOpts, &IgnoreDiags,
                                          /*ShouldOwnClient=*/false);

  LangOptions LangOpts;
  LangOpts.SkipODRCheckInGMF = true;

  FileManager FileMgr(FileSystemOptions(), VFS);

  SourceManager SourceMgr(*Diags, FileMgr);

  HeaderSearch HeaderInfo(HSOpts, SourceMgr, *Diags, LangOpts,
                          /*Target=*/nullptr);

  PreprocessorOptions PPOpts;
  TrivialModuleLoader ModuleLoader;
  Preprocessor PP(PPOpts, *Diags, LangOpts, SourceMgr, HeaderInfo,
                  ModuleLoader);

  IntrusiveRefCntPtr<ModuleCache> ModCache = createCrossProcessModuleCache();
  PCHContainerOperations PCHOperations;
  ASTReader Reader(PP, *ModCache, /*ASTContext=*/nullptr,
                   PCHOperations.getRawReader(), {}, /*isysroot=*/"",
                   DisableValidationForModuleKind::None,
                   /*AllowASTWithCompilerErrors=*/false,
                   /*AllowConfigurationMismatch=*/false,
                   /*ValidateSystemInputs=*/true,
                   /*ForceValidateUserInputs=*/true,
                   /*ValidateASTInputFilesContent=*/true);

  // We don't need any listener here. By default it will use a validator
  // listener.
  Reader.setListener(nullptr);

  if (Reader.ReadAST(ModuleFilePath, serialization::MK_MainFile,
                     SourceLocation(),
                     ASTReader::ARR_None) != ASTReader::Success)
    return false;

  bool UpToDate = true;
  Reader.getModuleManager().visit([&](serialization::ModuleFile &MF) -> bool {
    Reader.visitInputFiles(
        MF, /*IncludeSystem=*/true, /*Complain=*/false,
        [&](const serialization::InputFile &IF, bool isSystem) {
          if (!IF.getFile() || IF.isOutOfDate())
            UpToDate = false;
        });
    return !UpToDate;
  });
  return UpToDate;
}

llvm::Expected<std::shared_ptr<const ModuleFile>>
buildModuleFile(StringRef ModuleName, Path Source, tooling::CompileCommand Cmd,
                const ThreadsafeFS &TFS, llvm::ArrayRef<std::string> Imports,
                const ReusablePrerequisiteModules &BuiltModuleFiles) {
  ParseInputs Inputs;
  Inputs.TFS = &TFS;
  Inputs.CompileCommand = std::move(Cmd);

  IgnoreDiagnostics IgnoreDiags;
  auto CI = buildCompilerInvocation(Inputs, IgnoreDiags);
  if (!CI)
    return llvm::createStringError("Failed to build compiler invocation");

  auto FS = Inputs.TFS->view(Inputs.CompileCommand.Directory);
  auto Buf = FS->getBufferForFile(Inputs.CompileCommand.Filename);
  if (!Buf)
    return llvm::createStringError("Failed to create buffer");

  // In clang's driver, we will suppress the check for ODR violation in GMF.
  // See the implementation of RenderModulesOptions in Clang.cpp.
  CI->getLangOpts().SkipODRCheckInGMF = true;

  // Hash the contents of input files and store the hash value to the BMI files.
  // So that we can check if the files are still valid when we want to reuse the
  // BMI files.
  CI->getHeaderSearchOpts().ValidateASTInputFilesContent = true;

  BuiltModuleFiles.adjustHeaderSearchOptions(CI->getHeaderSearchOpts());

  // Keep the original command intact for comparison with the next CDB lookup.
  auto Directory = getUniqueModuleFilesPath(Source);
  if (!Directory)
    return Directory.takeError();
  auto Output = getModuleFilePath(ModuleName, *Directory);
  auto Cleanup = llvm::make_scope_exit([&] {
    llvm::sys::fs::remove(Output);
    llvm::sys::fs::remove(*Directory);
  });
  CI->getFrontendOpts().OutputFile = Output;
  auto Clang =
      prepareCompilerInstance(std::move(CI), /*Preamble=*/nullptr,
                              std::move(*Buf), std::move(FS), IgnoreDiags);
  if (!Clang)
    return llvm::createStringError("Failed to prepare compiler instance");

  GenerateModuleInterfaceAction Action;
  if (!Clang->ExecuteAction(Action) || Clang->getDiagnostics().hasErrorOccurred())
    return llvm::createStringError("Compilation failed");

  // Reopen the product with a fresh filesystem view. A generated input
  // may have disappeared after the compiler read it, even without a watch.
  if (!IsModuleFileUpToDate(Output, BuiltModuleFiles,
                            TFS.view(Inputs.CompileCommand.Directory)))
    return llvm::createStringError("Module or inputs changed during compilation");

  Cleanup.release();
  return std::make_shared<const ModuleFile>(
      ModuleName, std::move(Output), std::move(Source),
      std::move(Inputs.CompileCommand),
      BuiltModuleFiles.snapshotModulePaths(Imports));
}

bool ReusablePrerequisiteModules::canReuse(
    const CompilerInvocation &CI,
    llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem> VFS,
    std::optional<llvm::MemoryBufferRef> MainFile) const {
  // Import declarations can follow the preamble. A body edit need not
  // invalidate it, but a change to the direct imports must.
  if (MainFile && MainFileDigest != digest(MainFile->getBuffer())) {
    auto File = MainFile->getBufferIdentifier();
    auto MDB = CDB.getProjectModules(File);
    if (!MDB)
      return false;
    auto Info = MDB->getModuleInfo(File, MainFile->getBuffer());
    if (!Info || Info->RequiredModules != DirectImports)
      return false;
  }
  if (Providers && !Providers->Current)
    return false;
  // The importer's command can be unchanged while a provider selects a
  // different declaration. Check commands before opening any module files.
  for (const auto &MF : RequiredModules)
    if (CDB.getCompileCommand(MF->getSource()) != MF->getCommand())
      return false;
  return llvm::all_of(RequiredModules, [&](const auto &MF) {
    return IsModuleFileUpToDate(MF->getModuleFilePath(), *this, VFS);
  });
}

// Retain the most recent product for each source, including between
// background jobs with no open document. Readers own older versions.
class ModuleFileCache {
public:
  struct Entry {
    std::mutex Mu;
    std::shared_ptr<const ModuleFile> Product;
  };

  Entry &get(PathRef Source) {
    std::lock_guard<std::mutex> Lock(Mu);
    // Entries have stable addresses and live as long as the builder.
    return Files.try_emplace(Source).first->second;
  }

private:
  std::mutex Mu;
  llvm::StringMap<Entry> Files;
};

// Share discovery between workers, but never across compilation databases.
// Invalidation must not wait for a scanner: the editor thread delivers saves
// and command changes while a worker may still be scanning the old project.
class ProviderCache {
public:
  std::shared_ptr<ProviderSnapshot> get(ProjectModules &MDB) {
    auto Project = MDB.getProject();
    std::lock_guard<std::mutex> Lock(Mu);
    auto &Entry = Projects[std::move(Project)];
    if (!Entry || Entry->RetryDiscovery) {
      if (Entry)
        Entry->Current = false;
      Entry = std::make_shared<ProviderSnapshot>();
    }
    return Entry;
  }

  void invalidate() {
    std::lock_guard<std::mutex> Lock(Mu);
    for (auto &Entry : Projects)
      Entry.second->Current = false;
    Projects.clear();
  }

private:
  std::mutex Mu;
  std::map<std::shared_ptr<const tooling::CompilationDatabase>,
           std::shared_ptr<ProviderSnapshot>> Projects;
};

// One scan visits the entire import closure. Keep the reverse edges even
// when a provider stops compiling, so that repairing it wakes its importers.
class ModuleDependencies {
public:
  void record(PathRef File, llvm::StringSet<> Sources, bool Complete) {
    std::lock_guard<std::mutex> Lock(Mu);
    if (Complete)
      Failed.erase(File);
    else
      Failed.insert(File);
    auto It = Dependencies.find(File);
    if (It != Dependencies.end() && Complete) {
      for (auto &Old : It->second) {
        auto Users = Importers.find(Old.getKey());
        Users->second.erase(File);
        if (Users->second.empty())
          Importers.erase(Users);
      }
      Dependencies.erase(It);
    }
    for (auto &Source : Sources)
      if (Dependencies[File].insert(Source.getKey()).second)
        Importers[Source.getKey()].insert(File);
  }

  llvm::StringSet<> allImporters() {
    std::lock_guard<std::mutex> Lock(Mu);
    llvm::StringSet<> Result;
    for (const auto &File : Dependencies)
      Result.insert(File.getKey());
    for (const auto &File : Failed)
      Result.insert(File.getKey());
    return Result;
  }

  llvm::StringSet<> getImporters(llvm::ArrayRef<Path> Sources,
                                 bool IncludeFailed) {
    llvm::StringSet<> Result;
    std::lock_guard<std::mutex> Lock(Mu);
    for (auto &Source : Sources)
      if (auto It = Importers.find(Source); It != Importers.end())
        for (auto &User : It->second)
          if (IncludeFailed || !Failed.contains(User.getKey()))
            Result.insert(User.getKey());
    return Result;
  }

private:
  std::mutex Mu;
  llvm::StringMap<llvm::StringSet<>> Dependencies, Importers;
  llvm::StringSet<> Failed;
};

struct ModuleBuild {
  ProjectModules &MDB;
  llvm::StringSet<> Sources;
  llvm::StringSet<> Visiting;

  explicit ModuleBuild(ProjectModules &MDB) : MDB(MDB) {}
};

} // namespace

class ModulesBuilder::ModulesBuilderImpl {
public:
  ModulesBuilderImpl(const GlobalCompilationDatabase &CDB)
      : CDB(CDB), CommandsChanged(CDB.watch(
                        [this](const auto &) { Providers.invalidate(); })) {}

  ProviderCache Providers;
  const GlobalCompilationDatabase &getCDB() const { return CDB; }
  ModuleDependencies Dependencies;

  llvm::Error
  getOrBuildModuleFile(StringRef ModuleName, const ThreadsafeFS &TFS,
                       ModuleBuild &Build,
                       ReusablePrerequisiteModules &BuiltModuleFiles);

private:
  const GlobalCompilationDatabase &CDB;
  ModuleFileCache Cache;
  GlobalCompilationDatabase::CommandChanged::Subscription CommandsChanged;
};

llvm::Error ModulesBuilder::ModulesBuilderImpl::getOrBuildModuleFile(
    StringRef ModuleName, const ThreadsafeFS &TFS, ModuleBuild &Build,
    ReusablePrerequisiteModules &BuiltModuleFiles) {
  if (BuiltModuleFiles.isModuleUnitBuilt(ModuleName))
    return llvm::Error::success();
  if (!Build.Visiting.insert(ModuleName).second)
    return llvm::createStringError(
        llvm::formatv("Cyclic import of module {0}", ModuleName));
  auto Pop = llvm::make_scope_exit([&] { Build.Visiting.erase(ModuleName); });

  auto &Snapshot = *BuiltModuleFiles.Providers;
  auto Source = Snapshot.lookup(Build.MDB, ModuleName);
  if (Source.empty()) {
    // A missed notification must not pin a failed discovery across retries.
    Snapshot.RetryDiscovery = true;
    return llvm::createStringError(
        llvm::formatv("No unique provider for module {0}", ModuleName));
  }

  Build.Sources.insert(Source);
  auto Info = Build.MDB.getModuleInfo(Source);
  if (!Info || Info->ModuleName != ModuleName) {
    Snapshot.RetryDiscovery = true;
    return llvm::createStringError(
        llvm::formatv("Failed to verify provider of {0} at {1}", ModuleName,
                      Source));
  }
  const auto &Imports = Info->RequiredModules;
  for (const auto &Import : Imports)
    if (auto Err = getOrBuildModuleFile(Import, TFS, Build, BuiltModuleFiles))
      return Err;

  // Never hold two entries at once: import order can differ, and even a
  // cyclic graph must be diagnosed rather than deadlock two workers.
  auto &Entry = Cache.get(Source);
  std::lock_guard<std::mutex> Lock(Entry.Mu);
  if (!Snapshot.Current)
    return llvm::createStringError("Module discovery superseded");

  auto Cmd = getCDB().getCompileCommand(Source);
  if (!Cmd)
    return llvm::createStringError(
        llvm::formatv("No compile command for {0}", Source));

  auto &Cached = Entry.Product;
  if (Cached && Cached->getModuleName() == ModuleName &&
      Cached->getCommand() == *Cmd &&
      BuiltModuleFiles.matchesDependencies(*Cached, Imports) &&
      IsModuleFileUpToDate(Cached->getModuleFilePath(), BuiltModuleFiles,
                           TFS.view(Cmd->Directory))) {
    log("Reusing module {0} from {1}", ModuleName, Cached->getModuleFilePath());
    BuiltModuleFiles.addModuleFile(Cached);
    return llvm::Error::success();
  }
  Cached.reset();

  auto MF = buildModuleFile(ModuleName, Source.str(), std::move(*Cmd), TFS,
                            Imports, BuiltModuleFiles);
  if (!MF)
    return MF.takeError();

  if (getCDB().getCompileCommand(Source) != (*MF)->getCommand() ||
      !Snapshot.Current)
    return llvm::createStringError("Module build superseded");

  log("Built module {0} to {1}", ModuleName, (*MF)->getModuleFilePath());
  Cached = *MF;
  BuiltModuleFiles.addModuleFile(std::move(*MF));
  return llvm::Error::success();
}

std::unique_ptr<PrerequisiteModules>
ModulesBuilder::buildPrerequisiteModulesFor(PathRef File, const ThreadsafeFS &TFS,
                                            std::optional<StringRef> Contents) {
  std::unique_ptr<ProjectModules> MDB = Impl->getCDB().getProjectModules(File);
  if (!MDB) {
    elog("Failed to get Project Modules information for {0}", File);
    return std::make_unique<FailedPrerequisiteModules>();
  }
  ModuleBuild Build(*MDB);
  bool Complete = false;
  auto Record = llvm::make_scope_exit([&] {
    Build.Sources.erase(File);
    Impl->Dependencies.record(File, std::move(Build.Sources), Complete);
  });
  auto Info = MDB->getModuleInfo(File, Contents);
  if (!Info)
    return std::make_unique<FailedPrerequisiteModules>();
  auto RequiredModules = std::make_unique<ReusablePrerequisiteModules>(
      Impl->getCDB(), Contents, std::move(Info->RequiredModules));
  if (!RequiredModules->DirectImports.empty())
    RequiredModules->Providers = Impl->Providers.get(*MDB);
  for (llvm::StringRef RequiredModuleName : RequiredModules->DirectImports) {
    // Return early if there is any error.
    if (llvm::Error Err = Impl->getOrBuildModuleFile(
            RequiredModuleName, TFS, Build, *RequiredModules)) {
      elog("Failed to build module {0}; due to {1}", RequiredModuleName,
           toString(std::move(Err)));
      return std::make_unique<FailedPrerequisiteModules>();
    }
  }

  if (RequiredModules->Providers && !RequiredModules->Providers->Current)
    return std::make_unique<FailedPrerequisiteModules>();
  Complete = true;
  return RequiredModules;
}

llvm::StringSet<>
ModulesBuilder::getImporters(llvm::ArrayRef<Path> Sources) const {
  return Impl->Dependencies.getImporters(Sources, /*IncludeFailed=*/true);
}

llvm::StringSet<> ModulesBuilder::getBuiltImporters(PathRef Source) const {
  return Impl->Dependencies.getImporters({Source.str()}, /*IncludeFailed=*/false);
}

llvm::StringSet<> ModulesBuilder::filesChanged(llvm::ArrayRef<Path> Sources) {
  if (Sources.empty())
    return {};
  Impl->Providers.invalidate();
  // A previously unrelated file may now provide a conflicting module.
  // Recheck consumers on their workers, retaining validated compiled files.
  return Impl->Dependencies.allImporters();
}

ModulesBuilder::ModulesBuilder(const GlobalCompilationDatabase &CDB) {
  Impl = std::make_unique<ModulesBuilderImpl>(CDB);
}

ModulesBuilder::~ModulesBuilder() {}

} // namespace clangd
} // namespace clang

//===------------------ ProjectModules.h -------------------------*- C++-*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ProjectModules.h"
#include "support/Logger.h"
#include "clang/Tooling/DependencyScanning/DependencyScanningService.h"
#include "clang/Tooling/DependencyScanning/DependencyScanningTool.h"

namespace clang::clangd {
namespace {
/// A scanner to query the dependency information for C++20 Modules.
///
/// Scan the selected compilation database, not every program in the workspace.
class ModuleDependencyScanner {
public:
  ModuleDependencyScanner(
      std::shared_ptr<const clang::tooling::CompilationDatabase> CDB,
      const ThreadsafeFS &TFS)
      : CDB(CDB), TFS(TFS),
        Service(tooling::dependencies::ScanningMode::CanonicalPreprocessing,
                tooling::dependencies::ScanningOutputFormat::P1689) {}

  std::optional<ProjectModules::ModuleInfo>
  scan(PathRef FilePath, const ProjectModules::CommandMangler &Mangler,
       std::optional<llvm::StringRef> Contents = std::nullopt);

  llvm::StringMap<Path>
  scanProviders(const ProjectModules::CommandMangler &Mangler);

  std::shared_ptr<const tooling::CompilationDatabase> getProject() { return CDB; }

private:
  std::shared_ptr<const clang::tooling::CompilationDatabase> CDB;
  const ThreadsafeFS &TFS;
  clang::tooling::dependencies::DependencyScanningService Service;
};

std::optional<ProjectModules::ModuleInfo>
ModuleDependencyScanner::scan(PathRef FilePath,
                              const ProjectModules::CommandMangler &Mangler,
                              std::optional<llvm::StringRef> Contents) {
  auto Candidates = CDB->getCompileCommands(FilePath);
  if (Candidates.empty())
    return std::nullopt;

  // Choose the first candidates as the compile commands as the file.
  // Following the same logic with
  // DirectoryBasedGlobalCompilationDatabase::getCompileCommand.
  tooling::CompileCommand Cmd = std::move(Candidates.front());

  if (Mangler)
    Mangler(Cmd, FilePath);

  using namespace clang::tooling::dependencies;

  llvm::SmallString<128> FilePathDir(FilePath);
  llvm::sys::path::remove_filename(FilePathDir);
  auto FS = TFS.view(FilePathDir);
  if (Contents) {
    // Only this synchronous scan sees the draft. In particular, don't add
    // unsaved declarations to the project's module-to-source mapping.
    auto Main = llvm::makeIntrusiveRefCnt<llvm::vfs::InMemoryFileSystem>();
    Main->addFile(FilePath, 0,
                  llvm::MemoryBuffer::getMemBuffer(*Contents, FilePath));
    auto Overlay = llvm::makeIntrusiveRefCnt<llvm::vfs::OverlayFileSystem>(FS);
    Overlay->pushOverlay(Main);
    FS = std::move(Overlay);
  }
  DependencyScanningTool ScanningTool(Service, std::move(FS));

  llvm::Expected<P1689Rule> ScanningResult =
      ScanningTool.getP1689ModuleDependencyFile(Cmd, Cmd.Directory);

  if (auto E = ScanningResult.takeError()) {
    elog("Scanning modules dependencies for {0} failed: {1}", FilePath,
         llvm::toString(std::move(E)));
    return std::nullopt;
  }

  ProjectModules::ModuleInfo Result;

  if (ScanningResult->Provides)
    Result.ModuleName = ScanningResult->Provides->ModuleName;

  for (auto &Required : ScanningResult->Requires)
    Result.RequiredModules.push_back(Required.ModuleName);

  return Result;
}

llvm::StringMap<Path> ModuleDependencyScanner::scanProviders(
    const ProjectModules::CommandMangler &Mangler) {
  llvm::StringMap<Path> ModuleNameToSource;

  for (const auto &File : CDB->getAllFiles()) {
    auto Info = scan(File, Mangler);
    if (!Info || !Info->ModuleName)
      continue;
    // Repeated rows for one path are not distinct providers. Keep an
    // ambiguity unresolved even if another row follows it.
    auto [It, Inserted] =
        ModuleNameToSource.try_emplace(*Info->ModuleName, File);
    if (!Inserted && !It->second.empty() && It->second != File) {
      elog("Multiple providers of module {0}: {1} and {2}", It->getKey(),
           It->second, File);
      It->second.clear();
    }
  }

  return ModuleNameToSource;
}

} // namespace

class ScanningAllProjectModules : public ProjectModules {
public:
  ScanningAllProjectModules(
      std::shared_ptr<const clang::tooling::CompilationDatabase> CDB,
      const ThreadsafeFS &TFS)
      : Scanner(CDB, TFS) {}

  ~ScanningAllProjectModules() override = default;

  std::optional<ModuleInfo>
  getModuleInfo(PathRef File, std::optional<llvm::StringRef> Contents) override {
    return Scanner.scan(File, Mangler, Contents);
  }

  void setCommandMangler(CommandMangler Mangler) override {
    this->Mangler = std::move(Mangler);
  }

  std::shared_ptr<const tooling::CompilationDatabase> getProject() override {
    return Scanner.getProject();
  }

  llvm::StringMap<Path> scanProviders() override {
    return Scanner.scanProviders(Mangler);
  }

private:
  ModuleDependencyScanner Scanner;
  CommandMangler Mangler;
};

std::unique_ptr<ProjectModules> scanningProjectModules(
    std::shared_ptr<const clang::tooling::CompilationDatabase> CDB,
    const ThreadsafeFS &TFS) {
  return std::make_unique<ScanningAllProjectModules>(CDB, TFS);
}

} // namespace clang::clangd

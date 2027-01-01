//===--------------- PrerequisiteModulesTests.cpp -------------------*- C++
//-*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

/// FIXME: Skip testing on windows temporarily due to the different escaping
/// code mode.
#ifndef _WIN32

#include "Annotations.h"
#include "CodeComplete.h"
#include "Compiler.h"
#include "ModulesBuilder.h"
#include "ParsedAST.h"
#include "ScanningProjectModules.h"
#include "SyncAPI.h"
#include "TUScheduler.h"
#include "TestTU.h"
#include "index/Background.h"
#include "support/Threading.h"
#include "support/ThreadsafeFS.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/raw_ostream.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include <future>

namespace clang::clangd {
namespace {

class GlobalScanningCounterProjectModules : public ProjectModules {
public:
  GlobalScanningCounterProjectModules(
      std::unique_ptr<ProjectModules> Underlying, std::atomic<unsigned> &Count)
      : Underlying(std::move(Underlying)), Count(Count) {}

  std::optional<ModuleInfo>
  getModuleInfo(PathRef File, std::optional<StringRef> Contents) override {
    return Underlying->getModuleInfo(File, Contents);
  }

  void setCommandMangler(CommandMangler Mangler) override {
    Underlying->setCommandMangler(std::move(Mangler));
  }

  std::shared_ptr<const tooling::CompilationDatabase> getProject() override {
    return Underlying->getProject();
  }

  llvm::StringMap<Path> scanProviders() override {
    Count++;
    return Underlying->scanProviders();
  }

private:
  std::unique_ptr<ProjectModules> Underlying;
  std::atomic<unsigned> &Count;
};

class MockDirectoryCompilationDatabase : public MockCompilationDatabase {
public:
  MockDirectoryCompilationDatabase(StringRef TestDir, const ThreadsafeFS &TFS)
      : MockCompilationDatabase(TestDir),
        MockedCDBPtr(std::make_shared<MockClangCompilationDatabase>(*this)),
        TFS(TFS), GlobalScanningCount(0) {
    this->ExtraClangFlags.push_back("-std=c++20");
    this->ExtraClangFlags.push_back("-c");
  }

  void addFile(llvm::StringRef Path, llvm::StringRef Contents);

  std::unique_ptr<ProjectModules> getProjectModules(PathRef) const override {
    return std::make_unique<GlobalScanningCounterProjectModules>(
        scanningProjectModules(MockedCDBPtr, TFS), GlobalScanningCount);
  }

  unsigned getGlobalScanningCount() const { return GlobalScanningCount; }

private:
  class MockClangCompilationDatabase : public tooling::CompilationDatabase {
  public:
    MockClangCompilationDatabase(MockDirectoryCompilationDatabase &MCDB)
        : MCDB(MCDB) {}

    std::vector<tooling::CompileCommand>
    getCompileCommands(StringRef FilePath) const override {
      std::optional<tooling::CompileCommand> Cmd =
          MCDB.getCompileCommand(FilePath);
      EXPECT_TRUE(Cmd);
      return {*Cmd};
    }

    std::vector<std::string> getAllFiles() const override { return Files; }

    void AddFile(StringRef File) { Files.push_back(File.str()); }

  private:
    MockDirectoryCompilationDatabase &MCDB;
    std::vector<std::string> Files;
  };

  std::shared_ptr<MockClangCompilationDatabase> MockedCDBPtr;
  const ThreadsafeFS &TFS;

  mutable std::atomic<unsigned> GlobalScanningCount;
};

// Add files to the working testing directory and the compilation database.
void MockDirectoryCompilationDatabase::addFile(llvm::StringRef Path,
                                               llvm::StringRef Contents) {
  ASSERT_FALSE(llvm::sys::path::is_absolute(Path));

  SmallString<256> AbsPath(Directory);
  llvm::sys::path::append(AbsPath, Path);

  ASSERT_FALSE(
      llvm::sys::fs::create_directories(llvm::sys::path::parent_path(AbsPath)));

  std::error_code EC;
  llvm::raw_fd_ostream OS(AbsPath, EC);
  ASSERT_FALSE(EC);
  OS << Contents;

  MockedCDBPtr->AddFile(AbsPath);
}

class PrerequisiteModulesTests : public ::testing::Test {
protected:
  void SetUp() override {
    ASSERT_FALSE(llvm::sys::fs::createUniqueDirectory("modules-test", TestDir));
  }

  void TearDown() override {
    ASSERT_FALSE(llvm::sys::fs::remove_directories(TestDir));
  }

public:
  // Get the absolute path for file specified by Path under testing working
  // directory.
  std::string getFullPath(llvm::StringRef Path) {
    SmallString<128> Result(TestDir);
    llvm::sys::path::append(Result, Path);
    EXPECT_TRUE(llvm::sys::fs::exists(Result.str()));
    return Result.str().str();
  }

  ParseInputs getInputs(llvm::StringRef FileName,
                        const GlobalCompilationDatabase &CDB) {
    std::string FullPathName = getFullPath(FileName);

    ParseInputs Inputs;
    std::optional<tooling::CompileCommand> Cmd =
        CDB.getCompileCommand(FullPathName);
    EXPECT_TRUE(Cmd);
    Inputs.CompileCommand = std::move(*Cmd);
    Inputs.TFS = &FS;

    if (auto Contents = FS.view(TestDir)->getBufferForFile(FullPathName))
      Inputs.Contents = Contents->get()->getBuffer().str();

    return Inputs;
  }

  SmallString<256> TestDir;
  // FIXME: It will be better to use the MockFS if the scanning process and
  // build module process doesn't depend on reading real IO.
  RealThreadsafeFS FS;

  DiagnosticConsumer DiagConsumer;
};

TEST_F(PrerequisiteModulesTests, NonModularTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("foo.h", R"cpp(
inline void foo() {}
  )cpp");

  CDB.addFile("NonModular.cpp", R"cpp(
#include "foo.h"
void use() {
  foo();
}
  )cpp");

  ModulesBuilder Builder(CDB);

  // NonModular.cpp is not related to modules. So nothing should be built.
  auto NonModularInfo =
      Builder.buildPrerequisiteModulesFor(getFullPath("NonModular.cpp"), FS);
  EXPECT_TRUE(NonModularInfo);

  HeaderSearchOptions HSOpts;
  NonModularInfo->adjustHeaderSearchOptions(HSOpts);
  EXPECT_TRUE(HSOpts.PrebuiltModuleFiles.empty());

  auto Invocation =
      buildCompilerInvocation(getInputs("NonModular.cpp", CDB), DiagConsumer);
  EXPECT_TRUE(NonModularInfo->canReuse(*Invocation, FS.view(TestDir)));
}

TEST_F(PrerequisiteModulesTests, ModuleWithoutDepTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("foo.h", R"cpp(
inline void foo() {}
  )cpp");

  CDB.addFile("M.cppm", R"cpp(
module;
#include "foo.h"
export module M;
  )cpp");

  ModulesBuilder Builder(CDB);

  auto MInfo = Builder.buildPrerequisiteModulesFor(getFullPath("M.cppm"), FS);
  EXPECT_TRUE(MInfo);

  // Nothing should be built since M doesn't dependent on anything.
  HeaderSearchOptions HSOpts;
  MInfo->adjustHeaderSearchOptions(HSOpts);
  EXPECT_TRUE(HSOpts.PrebuiltModuleFiles.empty());

  auto Invocation =
      buildCompilerInvocation(getInputs("M.cppm", CDB), DiagConsumer);
  EXPECT_TRUE(MInfo->canReuse(*Invocation, FS.view(TestDir)));
}

TEST_F(PrerequisiteModulesTests, ModuleWithArgumentPatch) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.ExtraClangFlags.push_back("-invalid-unknown-flag");

  CDB.addFile("Dep.cppm", R"cpp(
export module Dep;
  )cpp");

  CDB.addFile("M.cppm", R"cpp(
export module M;
import Dep;
  )cpp");

  auto File = getFullPath("M.cppm");
  auto ProjectModules = CDB.getProjectModules(File);
  EXPECT_FALSE(ProjectModules->getModuleInfo(File));
  ModulesBuilder Builder(CDB);
  auto Failed = Builder.buildPrerequisiteModulesFor(File, FS);
  EXPECT_TRUE(Failed->failed());
  HeaderSearchOptions Opts;
  Opts.PrebuiltModuleFiles["Dep"] = "old.pcm";
  Failed->adjustHeaderSearchOptions(Opts);
  EXPECT_TRUE(Opts.PrebuiltModuleFiles.empty());

  // Set the mangler to filter out the invalid flag
  ProjectModules->setCommandMangler([](tooling::CompileCommand &Command,
                                       PathRef) {
    auto const It = llvm::find(Command.CommandLine, "-invalid-unknown-flag");
    Command.CommandLine.erase(It);
  });

  auto Info = ProjectModules->getModuleInfo(File);
  ASSERT_TRUE(Info);
  EXPECT_THAT(Info->RequiredModules, testing::ElementsAre("Dep"));
}

TEST_F(PrerequisiteModulesTests, ModuleWithDepTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("foo.h", R"cpp(
inline void foo() {}
  )cpp");

  CDB.addFile("M.cppm", R"cpp(
module;
#include "foo.h"
export module M;
  )cpp");

  CDB.addFile("N.cppm", R"cpp(
export module N;
import :Part;
import M;
  )cpp");

  CDB.addFile("N-part.cppm", R"cpp(
// Different module name with filename intentionally.
export module N:Part;
  )cpp");

  ModulesBuilder Builder(CDB);

  auto NInfo = Builder.buildPrerequisiteModulesFor(getFullPath("N.cppm"), FS);
  EXPECT_TRUE(NInfo);

  ParseInputs NInput = getInputs("N.cppm", CDB);
  std::unique_ptr<CompilerInvocation> Invocation =
      buildCompilerInvocation(NInput, DiagConsumer);
  // Test that `PrerequisiteModules::canReuse` works basically.
  EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

  {
    // Check that
    // `PrerequisiteModules::adjustHeaderSearchOptions(HeaderSearchOptions&)`
    // can appending HeaderSearchOptions correctly.
    HeaderSearchOptions HSOpts;
    NInfo->adjustHeaderSearchOptions(HSOpts);

    EXPECT_TRUE(HSOpts.PrebuiltModuleFiles.count("M"));
    EXPECT_TRUE(HSOpts.PrebuiltModuleFiles.count("N:Part"));
  }

  {
    // Check that
    // `PrerequisiteModules::adjustHeaderSearchOptions(HeaderSearchOptions&)`
    // can replace HeaderSearchOptions correctly.
    HeaderSearchOptions HSOpts;
    HSOpts.PrebuiltModuleFiles["M"] = "incorrect_path";
    HSOpts.PrebuiltModuleFiles["N:Part"] = "incorrect_path";
    NInfo->adjustHeaderSearchOptions(HSOpts);

    EXPECT_TRUE(StringRef(HSOpts.PrebuiltModuleFiles["M"]).ends_with(".pcm"));
    EXPECT_TRUE(
        StringRef(HSOpts.PrebuiltModuleFiles["N:Part"]).ends_with(".pcm"));
  }
}

TEST_F(PrerequisiteModulesTests, ReusabilityTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("foo.h", R"cpp(
inline void foo() {}
  )cpp");

  CDB.addFile("M.cppm", R"cpp(
module;
#include "foo.h"
export module M;
  )cpp");

  CDB.addFile("N.cppm", R"cpp(
export module N;
import :Part;
import M;
  )cpp");

  CDB.addFile("N-part.cppm", R"cpp(
// Different module name with filename intentionally.
export module N:Part;
  )cpp");

  ModulesBuilder Builder(CDB);

  auto NInfo = Builder.buildPrerequisiteModulesFor(getFullPath("N.cppm"), FS);
  EXPECT_TRUE(NInfo);
  EXPECT_TRUE(NInfo);

  ParseInputs NInput = getInputs("N.cppm", CDB);
  std::unique_ptr<CompilerInvocation> Invocation =
      buildCompilerInvocation(NInput, DiagConsumer);
  EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

  // Test that we can still reuse the NInfo after we touch a unrelated file.
  {
    CDB.addFile("L.cppm", R"cpp(
module;
#include "foo.h"
export module L;
export int ll = 43;
  )cpp");
    EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

    CDB.addFile("bar.h", R"cpp(
inline void bar() {}
inline void bar(int) {}
  )cpp");
    EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));
  }

  // Test that we can't reuse the NInfo after we touch a related file.
  {
    CDB.addFile("M.cppm", R"cpp(
module;
#include "foo.h"
export module M;
export int mm = 44;
  )cpp");
    EXPECT_FALSE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

    NInfo = Builder.buildPrerequisiteModulesFor(getFullPath("N.cppm"), FS);
    EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

    CDB.addFile("foo.h", R"cpp(
inline void foo() {}
inline void foo(int) {}
  )cpp");
    EXPECT_FALSE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

    NInfo = Builder.buildPrerequisiteModulesFor(getFullPath("N.cppm"), FS);
    EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));
  }

  CDB.addFile("N-part.cppm", R"cpp(
export module N:Part;
// Intentioned to make it uncompilable.
export int NPart = 4LIdjwldijaw
  )cpp");
  EXPECT_FALSE(NInfo->canReuse(*Invocation, FS.view(TestDir)));
  NInfo = Builder.buildPrerequisiteModulesFor(getFullPath("N.cppm"), FS);
  EXPECT_TRUE(NInfo);
  EXPECT_FALSE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

  CDB.addFile("N-part.cppm", R"cpp(
export module N:Part;
export int NPart = 43;
  )cpp");
  EXPECT_TRUE(NInfo);
  EXPECT_FALSE(NInfo->canReuse(*Invocation, FS.view(TestDir)));
  NInfo = Builder.buildPrerequisiteModulesFor(getFullPath("N.cppm"), FS);
  EXPECT_TRUE(NInfo);
  EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

  // Test that if we changed the modification time of the file, the module files
  // info is still reusable if its content doesn't change.
  CDB.addFile("N-part.cppm", R"cpp(
export module N:Part;
export int NPart = 43;
  )cpp");
  EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));

  CDB.addFile("N.cppm", R"cpp(
export module N;
import :Part;
import M;

export int nn = 43;
  )cpp");
  // NInfo should be reusable after we change its content.
  EXPECT_TRUE(NInfo->canReuse(*Invocation, FS.view(TestDir)));
}

TEST_F(PrerequisiteModulesTests, ProviderCommandChange) {
  struct Database : MockDirectoryCompilationDatabase {
    using MockDirectoryCompilationDatabase::MockDirectoryCompilationDatabase;
    bool Alternate = false;
    void setAlternate(bool Enabled) {
      Alternate = Enabled;
      OnCommandChanged.broadcast({std::string(Directory) + "/A.cppm"});
    }
    std::optional<tooling::CompileCommand>
    getCompileCommand(PathRef File) const override {
      auto Cmd = MockDirectoryCompilationDatabase::getCompileCommand(File);
      if (Alternate && llvm::sys::path::filename(File) == "A.cppm")
        Cmd->CommandLine.push_back("-DALTERNATE");
      return Cmd;
    }
  } CDB(TestDir, FS);
  CDB.addFile("A.cppm", R"cpp(export module A;
#ifdef ALTERNATE
export using Choice = double;
#else
export using Choice = int;
#endif
)cpp");
  CDB.addFile("B.cppm", "export module B; export import A;");
  CDB.addFile("Use.cpp", "import B;\nvoid pick(Choice) {}");
  ModulesBuilder Builder(CDB);
  auto Use = getFullPath("Use.cpp");
  auto CI = buildCompilerInvocation(getInputs("Use.cpp", CDB), DiagConsumer);
  ASSERT_TRUE(CI);
  auto First = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_TRUE(First->canReuse(*CI, FS.view(TestDir)));
  CDB.Alternate = true;
  EXPECT_FALSE(First->canReuse(*CI, FS.view(TestDir)));
  auto Second = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_TRUE(Second->canReuse(*CI, FS.view(TestDir)));
  HeaderSearchOptions Before, After;
  First->adjustHeaderSearchOptions(Before);
  Second->adjustHeaderSearchOptions(After);
  EXPECT_NE(Before.PrebuiltModuleFiles.at("A"), After.PrebuiltModuleFiles.at("A"));
  EXPECT_NE(Before.PrebuiltModuleFiles.at("B"), After.PrebuiltModuleFiles.at("B"));
  CDB.Alternate = false;
  EXPECT_TRUE(First->canReuse(*CI, FS.view(TestDir)));
  EXPECT_FALSE(Second->canReuse(*CI, FS.view(TestDir)));

  BackgroundIndex::Options Opts;
  Opts.EnableModules = true;
  BackgroundIndex Idx(FS, CDB, BackgroundIndexStorage::createDiskBackedStorageFactory(
                                   [&](PathRef F) { return CDB.getProjectInfo(F); }),
                      Opts);
  Idx.enqueue({Use});
  ASSERT_TRUE(Idx.blockUntilIdleForTest());
  auto Initial = runFuzzyFind(Idx, "pick");
  ASSERT_EQ(1u, Initial.size());
  for (bool Alternate : {true, false}) {
    CDB.setAlternate(Alternate);
    ASSERT_TRUE(Idx.blockUntilIdleForTest());
    auto Current = runFuzzyFind(Idx, "pick");
    ASSERT_EQ(1u, Current.size());
    EXPECT_EQ(!Alternate, Initial.begin()->ID == Current.begin()->ID);
  }
}

TEST_F(PrerequisiteModulesTests, SameTimestampSystemHeader) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.ExtraClangFlags.push_back("-isystem");
  CDB.ExtraClangFlags.push_back(TestDir.str().str());
  auto WriteHeader = [&](int Value) {
    int FD;
    ASSERT_FALSE(llvm::sys::fs::openFileForWrite(TestDir + "/config.h", FD));
    llvm::raw_fd_ostream OS(FD, /*shouldClose=*/true);
    OS << "#define VALUE " << Value << "\n";
    OS.flush();
    ASSERT_FALSE(llvm::sys::fs::setLastAccessAndModificationTime(
        FD, llvm::sys::toTimePoint(1700000000)));
  };
  WriteHeader(7);
  CDB.addFile("A.cppm", "module;\n#include <config.h>\nexport module A;\n"
                        "export constexpr int value = VALUE;");
  CDB.addFile("Use.cpp", "import A;");
  ModulesBuilder Builder(CDB);
  auto Use = getFullPath("Use.cpp");
  auto CI = buildCompilerInvocation(getInputs("Use.cpp", CDB), DiagConsumer);
  ASSERT_TRUE(CI);
  auto First = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_TRUE(First->canReuse(*CI, FS.view(TestDir)));
  WriteHeader(8);
  EXPECT_FALSE(First->canReuse(*CI, FS.view(TestDir)));
  auto Second = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_TRUE(Second->canReuse(*CI, FS.view(TestDir)));
  WriteHeader(7);
  EXPECT_TRUE(First->canReuse(*CI, FS.view(TestDir)));
  EXPECT_FALSE(Second->canReuse(*CI, FS.view(TestDir)));
}

TEST_F(PrerequisiteModulesTests, AmbiguousProviderAndSwitch) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  llvm::StringLiteral Provider = "export module A;\nexport int value;";
  CDB.addFile("First.cppm", Provider);
  CDB.addFile("Second.cppm", Provider);
  CDB.addFile("Use.cpp", "import A;\nint use = value;");
  ModulesBuilder Builder(CDB);
  auto Use = getFullPath("Use.cpp");
  ASSERT_TRUE(Builder.buildPrerequisiteModulesFor(Use, FS)->failed());
  CDB.addFile("Second.cppm", "export module Other;");
  auto Other = getFullPath("Second.cppm");
  EXPECT_TRUE(Builder.filesChanged({Other}).contains(Use));
  auto First = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_FALSE(First->failed());
  EXPECT_TRUE(Builder.getImporters({getFullPath("First.cppm")}).contains(Use));
  auto CI = buildCompilerInvocation(getInputs("Use.cpp", CDB), DiagConsumer);
  ASSERT_TRUE(CI);
  ASSERT_TRUE(First->canReuse(*CI, FS.view(TestDir)));
  CDB.addFile("Second.cppm", Provider);
  EXPECT_TRUE(Builder.filesChanged({Other}).contains(Use));
  EXPECT_FALSE(First->canReuse(*CI, FS.view(TestDir)));
  ASSERT_TRUE(Builder.buildPrerequisiteModulesFor(Use, FS)->failed());
  CDB.addFile("First.cppm", "export module Other;");
  auto Second = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_FALSE(Second->failed());
  EXPECT_FALSE(Builder.getImporters({getFullPath("First.cppm")}).contains(Use));
  EXPECT_TRUE(Builder.getImporters({getFullPath("Second.cppm")}).contains(Use));
  HeaderSearchOptions Before, After;
  First->adjustHeaderSearchOptions(Before);
  Second->adjustHeaderSearchOptions(After);
  EXPECT_NE(Before.PrebuiltModuleFiles.at("A"), After.PrebuiltModuleFiles.at("A"));
}

TEST_F(PrerequisiteModulesTests, ReorderImportsAndRepairCycle) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.addFile("A.cppm", "export module A;\nexport int a();");
  CDB.addFile("B.cppm", "export module B;\nexport int b();");
  CDB.addFile("Use.cpp", "import A;\nimport B;\n");
  auto Use = getFullPath("Use.cpp");
  ModulesBuilder Builder(CDB);
  auto AB = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_FALSE(AB->failed());
  HeaderSearchOptions Before, After;
  AB->adjustHeaderSearchOptions(Before);
  auto BA = Builder.buildPrerequisiteModulesFor(Use, FS, "import B;\nimport A;");
  ASSERT_FALSE(BA->failed());
  BA->adjustHeaderSearchOptions(After);
  EXPECT_EQ(Before.PrebuiltModuleFiles, After.PrebuiltModuleFiles);

  CDB.addFile("A.cppm", "export module A;\nexport import B;");
  CDB.addFile("B.cppm", "export module B;\nexport import A;");
  auto Cycle = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_TRUE(Cycle->failed());
  Cycle->adjustHeaderSearchOptions(After);
  EXPECT_TRUE(After.PrebuiltModuleFiles.empty());
  CDB.addFile("B.cppm", "export module B;\nexport int b();");
  auto Repaired = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_FALSE(Repaired->failed());
  Repaired->adjustHeaderSearchOptions(After);
  EXPECT_NE(Before.PrebuiltModuleFiles.at("A"), After.PrebuiltModuleFiles.at("A"));
  EXPECT_EQ(Before.PrebuiltModuleFiles.at("B"), After.PrebuiltModuleFiles.at("B"));
}

TEST_F(PrerequisiteModulesTests, TransitiveImportersSurviveFailure) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.addFile("A.cppm", "export module A; export int foo();");
  CDB.addFile("B.cppm", "export module B; export import A;");
  CDB.addFile("Use.cpp", "import B;");
  ModulesBuilder Builder(CDB);
  auto Use = getFullPath("Use.cpp");
  auto A = getFullPath("A.cppm");
  auto Info = Builder.buildPrerequisiteModulesFor(Use, FS);
  EXPECT_TRUE(Builder.getImporters({A}).contains(Use));
  EXPECT_TRUE(Builder.getBuiltImporters(A).contains(Use));
  CDB.addFile("A.cppm", "export module A; export int foo(;");
  Info = Builder.buildPrerequisiteModulesFor(Use, FS);
  EXPECT_TRUE(Builder.getImporters({A}).contains(Use));
  EXPECT_FALSE(Builder.getBuiltImporters(A).contains(Use));
  CDB.addFile("B.cppm", "export module B; export int bar();");
  Info = Builder.buildPrerequisiteModulesFor(Use, FS);
  EXPECT_FALSE(Builder.getImporters({A}).contains(Use));
  EXPECT_TRUE(Builder.getImporters({getFullPath("B.cppm")}).contains(Use));
  EXPECT_TRUE(Builder.getBuiltImporters(getFullPath("B.cppm")).contains(Use));
}

TEST_F(PrerequisiteModulesTests, BackgroundIndexRepairsUnchangedImporter) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  StringRef Broken = "export module A; export int foo(;";
  StringRef Fixed = "export module A; export int foo();";
  CDB.addFile("A.cppm", Broken);
  CDB.addFile("Use.cpp", "import A;\nint afterRepair() { return foo(); }");
  auto File = getFullPath("Use.cpp");
  auto Provider = getFullPath("A.cppm");
  auto Storage = BackgroundIndexStorage::createDiskBackedStorageFactory(
      [&](PathRef F) { return CDB.getProjectInfo(F); });
  auto Open = [&] {
    BackgroundIndex::Options Opts;
    Opts.EnableModules = true;
    auto Idx = std::make_unique<BackgroundIndex>(
        FS, CDB, [&](PathRef F) { return Storage(F); }, Opts);
    Idx->enqueue({File});
    return Idx;
  };
  auto Idx = Open();
  auto Check = [&](bool Working) {
    ASSERT_TRUE(Idx->blockUntilIdleForTest());
    EXPECT_EQ(Working ? 1u : 0u, runFuzzyFind(*Idx, "afterRepair").size());
    auto Shard = Storage(File)->loadShard(File);
    ASSERT_TRUE(Shard && Shard->Sources && Shard->Symbols);
    EXPECT_EQ(Working, llvm::any_of(*Shard->Symbols, [](const Symbol &S) {
                return S.Name == "afterRepair";
              }));
    ASSERT_EQ(1u, Shard->Sources->size());
    EXPECT_EQ(!Working, bool(Shard->Sources->begin()->second.Flags &
                             IncludeGraphNode::SourceFlag::HadErrors));
  };
  Check(false);
  CDB.addFile("A.cppm", Fixed);
  Idx->filesChanged({Provider});
  Check(true);
  CDB.addFile("Duplicate.cppm", Fixed);
  auto Duplicate = getFullPath("Duplicate.cppm");
  Idx->filesChanged({Duplicate});
  Check(false);
  CDB.addFile("Duplicate.cppm", "export module Other;");
  Idx->filesChanged({Duplicate});
  Check(true);
  CDB.addFile("A.cppm", Broken);
  Idx->filesChanged({Provider});
  Check(false);
  Idx.reset();
  CDB.addFile("A.cppm", Fixed);
  Idx = Open();
  Check(true);
}

TEST_F(PrerequisiteModulesTests, GeneratedProviderRemovedAndRestored) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  StringRef Source = "export module keys;\nexport int generatedKey();";
  CDB.addFile("Keys.cppm", Source);
  CDB.addFile("Use.cpp", "import keys;\nint readKey() { return generatedKey(); }");
  auto Keys = getFullPath("Keys.cppm");
  auto Use = getFullPath("Use.cpp");
  auto Storage = BackgroundIndexStorage::createDiskBackedStorageFactory(
      [&](PathRef F) { return CDB.getProjectInfo(F); });
  BackgroundIndex::Options Opts;
  Opts.EnableModules = true;
  auto Open = [&] {
    auto Idx = std::make_unique<BackgroundIndex>(
        FS, CDB, [&](PathRef F) { return Storage(F); }, Opts);
    Idx->enqueue({Keys, Use});
    return Idx;
  };
  auto Idx = Open();
  auto Check = [&](bool Present) {
    ASSERT_TRUE(Idx->blockUntilIdleForTest());
    for (auto Name : {"generatedKey", "readKey"})
      EXPECT_EQ(Present ? 1u : 0u, runFuzzyFind(*Idx, Name).size()) << Name;
    auto Shard = Storage(Keys)->loadShard(Keys);
    ASSERT_TRUE(Shard && Shard->Symbols && Shard->Sources);
    EXPECT_EQ(Present, !Shard->Symbols->empty());
    ASSERT_EQ(1u, Shard->Sources->size());
    EXPECT_EQ(!Present, bool(Shard->Sources->begin()->second.Flags &
                             IncludeGraphNode::SourceFlag::HadErrors));
  };
  Check(true);
  ASSERT_FALSE(llvm::sys::fs::remove(Keys));
  Idx->filesChanged({Keys});
  Check(false);
  Idx.reset();
  Idx = Open();
  Check(false);
  CDB.addFile("Keys.cppm", Source);
  Idx->filesChanged({Keys});
  Check(true);
}

TEST_F(PrerequisiteModulesTests, RepairWhileReadPublishesMissingImport) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.addFile("Keys.cppm", "export module keys;\nexport int key();");
  CDB.addFile("Use.cpp", "import missing;\nint read() { return key(); }");
  auto Use = getFullPath("Use.cpp");
  ModulesBuilder Builder(CDB);
  struct Results : ParsingCallbacks {
    Notification Ready, Resume;
    std::vector<std::string> Published;
    std::atomic<unsigned> Refreshes{0};
    void onPreamblePublished(PathRef) override { ++Refreshes; }
    void onFailedAST(PathRef, llvm::StringRef Version, std::vector<Diag> Diags,
                     PublishFn Publish) override {
      EXPECT_FALSE(Diags.empty());
      Ready.notify();
      Resume.wait();
      Publish([&] { Published.push_back(Version.str()); });
    }
    void onMainAST(PathRef, ParsedAST &AST, PublishFn Publish) override {
      EXPECT_TRUE(AST.getDiagnostics().empty());
      Publish([&] { Published.push_back(AST.version().str()); });
    }
  };
  auto Callbacks = std::make_unique<Results>();
  auto &Observed = *Callbacks;
  TUScheduler::Options Opts(ClangdServer::optsForTest());
  TUScheduler S(CDB, Opts, std::move(Callbacks));
  auto Inputs = getInputs("Use.cpp", CDB);
  Inputs.ModulesManager = &Builder;
  Inputs.Version = "broken";
  S.update(Use, Inputs, WantDiagnostics::No);
  S.runWithAST("Read", Use, [](llvm::Expected<InputsAndAST> Result) {
    EXPECT_FALSE(bool(Result));
    llvm::consumeError(Result.takeError());
  });
  bool Started = Observed.Ready.wait(timeoutSeconds(10));
  Inputs.Contents = "import keys;\nint read() { return key(); }";
  Inputs.Version = "fixed";
  S.update(Use, Inputs, WantDiagnostics::Auto);
  Observed.Resume.notify();
  ASSERT_TRUE(Started);
  ASSERT_TRUE(S.blockUntilIdle(timeoutSeconds(10)));
  EXPECT_THAT(Observed.Published, testing::ElementsAre("fixed"));
  EXPECT_EQ(2u, Observed.Refreshes.load());
}

TEST_F(PrerequisiteModulesTests, OpenImporterLosesAndRegainsProvider) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  llvm::StringLiteral Provider = "export module keys;\nexport int generatedKey();";
  llvm::StringLiteral Consumer =
      "import keys;\nint readKey() { return generatedKey(); }";
  CDB.addFile("Keys.cppm", Provider);
  CDB.addFile("Use.cpp", Consumer);
  auto Keys = getFullPath("Keys.cppm");
  auto Use = getFullPath("Use.cpp");
  ModulesBuilder Builder(CDB);
  auto Opts = ClangdServer::optsForTest();
  Opts.ModulesManager = &Builder;
  Opts.BuildDynamicSymbolIndex = true;
  ClangdServer Server(CDB, FS, Opts);
  auto Check = [&](bool Present) {
    ASSERT_TRUE(Server.blockUntilIdleForTest());
    Notification Done;
    Server.workspaceSymbols("readKey", 10,
                            [&](llvm::Expected<std::vector<SymbolInformation>> R) {
      if (!R)
        ADD_FAILURE() << llvm::toString(R.takeError());
      else
        EXPECT_EQ(Present ? 1u : 0u, R->size());
      Done.notify();
    });
    Done.wait();
  };
  runAddDocument(Server, Use, Consumer);
  Check(true);
  ASSERT_FALSE(llvm::sys::fs::remove(Keys));
  Server.onFileEvent({{{URIForFile::canonicalize(Keys, TestDir),
                        FileChangeType::Deleted}}});
  Check(false);
  CDB.addFile("Keys.cppm", Provider);
  Server.onFileEvent({{{URIForFile::canonicalize(Keys, TestDir),
                        FileChangeType::Created}}});
  Check(true);
}

TEST_F(PrerequisiteModulesTests, IndexCommitFailureAndRepair) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.addFile("A.cppm", "export module A; export using T = int;");
  CDB.addFile("Use.cpp", "import A;\nvoid choose(T) {}");
  auto File = getFullPath("Use.cpp");
  auto Provider = getFullPath("A.cppm");
  auto Storage = BackgroundIndexStorage::createDiskBackedStorageFactory(
      [&](PathRef) { return ProjectInfo{TestDir.str().str()}; });
  BackgroundIndex::Options Opts;
  Opts.EnableModules = true;
  BackgroundIndex Idx(FS, CDB, [&](PathRef F) { return Storage(F); }, Opts);
  Idx.enqueue({File});
  ASSERT_TRUE(Idx.blockUntilIdleForTest());
  auto Initial = runFuzzyFind(Idx, "choose");
  ASSERT_EQ(1u, Initial.size());

  // Staging in the same directory still works, but the final rename cannot
  // replace a directory. Exercise the real storage commit, not a parse error.
  std::error_code EC;
  llvm::sys::fs::directory_iterator It(TestDir + "/.cache/clangd/index", EC);
  ASSERT_FALSE(EC);
  ASSERT_NE(It, llvm::sys::fs::directory_iterator());
  Path Shard = It->path();
  ASSERT_EQ(".idx", llvm::sys::path::extension(Shard));
  ASSERT_FALSE(llvm::sys::fs::remove(Shard));
  ASSERT_FALSE(llvm::sys::fs::create_directory(Shard));
  CDB.addFile("A.cppm", "export module A; export using T = double;");
  Idx.filesChanged({Provider});
  ASSERT_TRUE(Idx.blockUntilIdleForTest());
  EXPECT_TRUE(runFuzzyFind(Idx, "choose").empty());
  ASSERT_FALSE(llvm::sys::fs::remove(Shard));
  Idx.filesChanged({Provider});
  ASSERT_TRUE(Idx.blockUntilIdleForTest());
  auto Repaired = runFuzzyFind(Idx, "choose");
  ASSERT_EQ(1u, Repaired.size());
  EXPECT_NE(Initial.begin()->ID, Repaired.begin()->ID);
  auto OnDisk = Storage(File)->loadShard(File);
  ASSERT_TRUE(OnDisk && OnDisk->Symbols);
  EXPECT_NE(OnDisk->Symbols->end(), OnDisk->Symbols->find(Repaired.begin()->ID));
}

TEST_F(PrerequisiteModulesTests, LostInputDuringCompilation) {
  // The scanner sees the original graph. Drop the generated header only
  // when the compiler opens the next header, after reading the first.
  struct RemovingFS : RealThreadsafeFS {
    Path Generated;
    struct View : llvm::vfs::ProxyFileSystem {
      Path Generated;
      View(llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem> Base, Path Generated)
          : ProxyFileSystem(std::move(Base)), Generated(std::move(Generated)) {}
      llvm::ErrorOr<std::unique_ptr<llvm::vfs::File>>
      openFileForRead(const Twine &File) override {
        if (llvm::sys::path::filename(File.str()) == "second.h")
          EXPECT_FALSE(llvm::sys::fs::remove(Generated));
        return ProxyFileSystem::openFileForRead(File);
      }
    };
    llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem> viewImpl() const override {
      return llvm::makeIntrusiveRefCnt<View>(
          RealThreadsafeFS().view(std::nullopt), Generated);
    }
  } Removing;
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.addFile("generated.h", "#define VALUE 7\n");
  CDB.addFile("second.h", "static_assert(VALUE == 7);\n");
  CDB.addFile("Keys.cppm", "module;\n#include \"generated.h\"\n"
                           "#include \"second.h\"\nexport module Keys;\n"
                           "export constexpr int key = VALUE;");
  CDB.addFile("Use.cpp", "import Keys;\nstatic_assert(key == 7);");
  auto Use = getFullPath("Use.cpp");
  Removing.Generated = getFullPath("generated.h");
  ModulesBuilder Builder(CDB);
  auto Lost = Builder.buildPrerequisiteModulesFor(Use, Removing);
  EXPECT_FALSE(llvm::sys::fs::exists(Removing.Generated));
  EXPECT_TRUE(Lost->failed());
  EXPECT_TRUE(Builder.buildPrerequisiteModulesFor(Use, FS)->failed());
  CDB.addFile("generated.h", "#define VALUE 7\n");
  auto Repaired = Builder.buildPrerequisiteModulesFor(Use, FS);
  ASSERT_FALSE(Repaired->failed());
  auto CI = buildCompilerInvocation(getInputs("Use.cpp", CDB), DiagConsumer);
  ASSERT_TRUE(CI);
  EXPECT_TRUE(Repaired->canReuse(*CI, FS.view(TestDir)));
}

TEST_F(PrerequisiteModulesTests, SupersededDiscovery) {
  struct Database : MockDirectoryCompilationDatabase {
    using MockDirectoryCompilationDatabase::MockDirectoryCompilationDatabase;
    mutable Notification Started, Resume;
    mutable std::atomic<bool> First{true};
    std::optional<tooling::CompileCommand>
    getCompileCommand(PathRef File) const override {
      auto Cmd = MockDirectoryCompilationDatabase::getCompileCommand(File);
      if (llvm::sys::path::filename(File) == "Base.cppm" && First.exchange(false)) {
        Started.notify();
        Resume.wait();
      }
      return Cmd;
    }
  } CDB(TestDir, FS);
  CDB.addFile("Base.cppm", "export module Base; export int value();");
  CDB.addFile("A.cppm", "export module A; export import Base;");
  CDB.addFile("B.cppm", "export module B; export import Base;");
  CDB.addFile("Use.cpp", "import A;\nimport B;");
  auto Use = getFullPath("Use.cpp");
  ModulesBuilder Builder(CDB);
  auto Old = std::async(std::launch::async, [&] {
    return Builder.buildPrerequisiteModulesFor(Use, FS);
  });
  EXPECT_TRUE(CDB.Started.wait(timeoutSeconds(10)));
  Builder.filesChanged({getFullPath("Base.cppm")});
  auto Current =
      Builder.buildPrerequisiteModulesFor(Use, FS, "import B;\nimport A;");
  CDB.Resume.notify();
  EXPECT_TRUE(Old.get()->failed());
  ASSERT_FALSE(Current->failed());
  auto CI = buildCompilerInvocation(getInputs("Use.cpp", CDB), DiagConsumer);
  ASSERT_TRUE(CI);
  EXPECT_TRUE(Current->canReuse(*CI, FS.view(TestDir)));
}

TEST_F(PrerequisiteModulesTests, EvictedPrerequisiteAcrossImportOrders) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.addFile("Base.cppm", "export module Base; export int value();");
  CDB.addFile("A.cppm", "export module A; export import Base;");
  CDB.addFile("B.cppm", "export module B; export import Base;");
  CDB.addFile("Use.cpp", "import A;\nimport B;");
  auto Use = getFullPath("Use.cpp");
  ModulesBuilder Builder(CDB);
  auto Build = [&](StringRef Text, HeaderSearchOptions &Opts) {
    auto Result = Builder.buildPrerequisiteModulesFor(Use, FS, Text);
    ASSERT_FALSE(Result->failed());
    Result->adjustHeaderSearchOptions(Opts);
  };
  HeaderSearchOptions AB, BA, Repaired;
  auto First = std::async(std::launch::async, [&] {
    Build("import A;\nimport B;", AB);
  });
  Build("import B;\nimport A;", BA);
  First.get();
  ASSERT_EQ(3u, AB.PrebuiltModuleFiles.size());
  EXPECT_EQ(AB.PrebuiltModuleFiles, BA.PrebuiltModuleFiles);
  ASSERT_FALSE(llvm::sys::fs::remove(AB.PrebuiltModuleFiles.at("Base")));
  Build("import A;\nimport B;", Repaired);
  for (auto Name : {"Base", "A", "B"}) {
    EXPECT_NE(AB.PrebuiltModuleFiles.at(Name),
              Repaired.PrebuiltModuleFiles.at(Name));
    EXPECT_TRUE(llvm::sys::fs::exists(Repaired.PrebuiltModuleFiles.at(Name)));
  }
}

TEST_F(PrerequisiteModulesTests, ReadsDuringProviderRebuild) {
  struct Gate {
    Notification Started, Resume;
  };
  struct DelayedCDB : MockDirectoryCompilationDatabase {
    using MockDirectoryCompilationDatabase::MockDirectoryCompilationDatabase;
    mutable std::atomic<Gate *> Delay{nullptr};

    std::unique_ptr<ProjectModules> getProjectModules(PathRef File) const override {
      if (auto *G = Delay.exchange(nullptr)) {
        G->Started.notify();
        G->Resume.wait();
      }
      return MockDirectoryCompilationDatabase::getProjectModules(File);
    }
  } CDB(TestDir, FS);
  llvm::StringLiteral Provider = "export module A;\nexport int probe_name();\n";
  Annotations Source("import A;\nint test() { return probe_^name(); }");
  CDB.addFile("A.cppm", Provider);
  CDB.addFile("Use.cpp", Source.code());
  auto Use = getFullPath("Use.cpp");
  auto A = getFullPath("A.cppm");
  ModulesBuilder Builder(CDB);
  auto Opts = ClangdServer::optsForTest();
  Opts.ModulesManager = &Builder;
  ClangdServer Server(CDB, FS, Opts);
  runAddDocument(Server, Use, Source.code());

  CodeCompleteOptions CompletionOpts;
  CompletionOpts.ForceLoadPreamble = true;
  auto Check = [&](bool Present, Gate *G) {
    Notification Located, Completed;
    Server.locateSymbolAt(Use, Source.point(),
                          [&](llvm::Expected<std::vector<LocatedSymbol>> R) {
      if (!R) {
        ADD_FAILURE() << llvm::toString(R.takeError());
      } else {
        EXPECT_EQ(Present ? 1u : 0u, R->size());
        if (!R->empty()) {
          EXPECT_EQ(A, R->front().PreferredDeclaration.uri.file());
          EXPECT_EQ((Position{1, 11}), R->front().PreferredDeclaration.range.start);
        }
      }
      Located.notify();
    });
    Server.codeComplete(Use, Source.point(), CompletionOpts,
                        [&](llvm::Expected<CodeCompleteResult> R) {
      if (!R) {
        ADD_FAILURE() << llvm::toString(R.takeError());
      } else {
        EXPECT_TRUE(R->RanParser);
        EXPECT_EQ(Present, llvm::any_of(R->Completions, [](const auto &C) {
                    return C.Name == "probe_name";
                  }));
      }
      Completed.notify();
    });
    if (G)
      G->Resume.notify();
    Located.wait();
    Completed.wait();
    ASSERT_TRUE(Server.blockUntilIdleForTest());
  };
  Check(true, nullptr);
  for (bool Present : {false, true}) {
    CDB.addFile("A.cppm", Present ? Provider
                                  : llvm::StringLiteral("export module A;\n"));
    Gate G;
    CDB.Delay = &G;
    Server.onFileSaved(A);
    EXPECT_TRUE(G.Started.wait(timeoutSeconds(10)));
    Check(Present, &G);
  }
}

TEST_F(PrerequisiteModulesTests, ReflectedDefinitionAfterDiskEdit) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.ExtraClangFlags.push_back("-std=c++26");
  CDB.ExtraClangFlags.push_back("-freflection-latest");
  llvm::StringLiteral Provider =
      "export module A;\nexport namespace ns {\nvoid run() {}\n}\n";
  CDB.addFile("A.cppm", Provider);
  llvm::StringLiteral Source = "import A;\nconstexpr auto r = ^^ns::run;\n";
  CDB.addFile("Use.cpp", Source);
  ModulesBuilder Builder(CDB);
  auto Opts = ClangdServer::optsForTest();
  Opts.ModulesManager = &Builder;
  ClangdServer Server(CDB, FS, Opts);
  auto Use = getFullPath("Use.cpp");
  runAddDocument(Server, Use, Source);
  auto Check = [&](int Line) {
    auto Result = runLocateSymbolAt(Server, Use, Position{1, 26});
    ASSERT_TRUE(bool(Result)) << llvm::toString(Result.takeError());
    ASSERT_EQ(1u, Result->size());
    ASSERT_TRUE(Result->front().Definition);
    auto &Def = *Result->front().Definition;
    EXPECT_EQ(getFullPath("A.cppm"), Def.uri.file());
    EXPECT_EQ((Position{Line, 5}), Def.range.start);
  };
  Check(2);
  CDB.addFile("A.cppm", ("\n" + Provider).str());
  Check(3);
  CDB.addFile("A.cppm", Provider);
  Check(2);
}

TEST_F(PrerequisiteModulesTests, SwitchImportsInDraft) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.addFile("A.cppm", "export module A;\nexport int value = 1;\n");
  CDB.addFile("B.cppm", "export module B;\nexport int value = 2;\n");
  llvm::StringLiteral Initial = "import A;\nint use = value;\n";
  CDB.addFile("Use.cpp", Initial);
  ModulesBuilder Builder(CDB);
  auto Opts = ClangdServer::optsForTest();
  Opts.ModulesManager = &Builder;
  ClangdServer Server(CDB, FS, Opts);
  auto Use = getFullPath("Use.cpp");
  auto Check = [&](StringRef Draft, PathRef Provider) {
    runAddDocument(Server, Use, Draft);
    auto Result = runLocateSymbolAt(Server, Use, Position{1, 11});
    ASSERT_TRUE(bool(Result)) << llvm::toString(Result.takeError());
    ASSERT_EQ(1u, Result->size());
    const auto &Decl = Result->front().PreferredDeclaration;
    EXPECT_EQ(getFullPath(Provider), Decl.uri.file());
    EXPECT_EQ((Position{1, 11}), Decl.range.start);
  };
  Check(Initial, "A.cppm");
  Check("import B;\nint use = value;\n", "B.cppm");
  Check(Initial, "A.cppm");
}

TEST_F(PrerequisiteModulesTests, NavigateNamedImport) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);
  CDB.addFile("generated.cppm", "\nexport module demo /* gap */ . keys;\n");
  CDB.addFile("other.cppm", "export module other.keys;\n");
  llvm::StringLiteral Source =
      "export module consumer;\nexport import demo.keys;\nimport other.keys;\n"
      "int keys;\n";
  CDB.addFile("consumer.cppm", Source);
  ModulesBuilder Builder(CDB);
  auto Opts = ClangdServer::optsForTest();
  Opts.ModulesManager = &Builder;
  ClangdServer Server(CDB, FS, Opts);
  auto Use = getFullPath("consumer.cppm");
  runAddDocument(Server, Use, Source);
  auto Check = [&](Position Cursor, PathRef File, Range Expected) {
    auto Result = runLocateSymbolAt(Server, Use, Cursor);
    ASSERT_TRUE(bool(Result)) << llvm::toString(Result.takeError());
    ASSERT_EQ(1u, Result->size());
    ASSERT_TRUE(Result->front().Definition);
    EXPECT_EQ(getFullPath(File), Result->front().Definition->uri.file());
    EXPECT_EQ(Expected, Result->front().Definition->range);
  };
  Check({1, 15}, "generated.cppm", {{1, 14}, {1, 35}});
  Check({1, 21}, "generated.cppm", {{1, 14}, {1, 35}});
  Check({2, 14}, "other.cppm", {{0, 14}, {0, 24}});
  Check({3, 6}, "consumer.cppm", {{3, 4}, {3, 8}});
}

// An End-to-End test for modules.
TEST_F(PrerequisiteModulesTests, ParsedASTTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("A.cppm", R"cpp(
export module A;
export void printA();
  )cpp");

  CDB.addFile("Use.cpp", R"cpp(
import A;
)cpp");

  ModulesBuilder Builder(CDB);

  ParseInputs Use = getInputs("Use.cpp", CDB);
  Use.ModulesManager = &Builder;

  std::unique_ptr<CompilerInvocation> CI =
      buildCompilerInvocation(Use, DiagConsumer);
  EXPECT_TRUE(CI);

  auto Preamble =
      buildPreamble(getFullPath("Use.cpp"), *CI, Use, /*InMemory=*/true,
                    /*Callback=*/nullptr);
  EXPECT_TRUE(Preamble);
  EXPECT_TRUE(Preamble->RequiredModules);

  auto AST = ParsedAST::build(getFullPath("Use.cpp"), Use, std::move(CI), {},
                              Preamble);
  EXPECT_TRUE(AST);

  const NamedDecl &D = findDecl(*AST, "printA");
  EXPECT_TRUE(D.isFromASTFile());
}

// An end to end test for code complete in modules
TEST_F(PrerequisiteModulesTests, CodeCompleteTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("A.cppm", R"cpp(
export module A;
export void printA();
  )cpp");

  llvm::StringLiteral UserContents = R"cpp(
import A;
void func() {
  print^
}
)cpp";

  CDB.addFile("Use.cpp", UserContents);
  Annotations Test(UserContents);

  ModulesBuilder Builder(CDB);

  ParseInputs Use = getInputs("Use.cpp", CDB);
  Use.ModulesManager = &Builder;

  std::unique_ptr<CompilerInvocation> CI =
      buildCompilerInvocation(Use, DiagConsumer);
  EXPECT_TRUE(CI);

  auto Preamble =
      buildPreamble(getFullPath("Use.cpp"), *CI, Use, /*InMemory=*/true,
                    /*Callback=*/nullptr);
  EXPECT_TRUE(Preamble);
  EXPECT_TRUE(Preamble->RequiredModules);

  auto Result = codeComplete(getFullPath("Use.cpp"), Test.point(),
                             Preamble.get(), Use, {});
  EXPECT_FALSE(Result.Completions.empty());
  EXPECT_EQ(Result.Completions[0].Name, "printA");
}

TEST_F(PrerequisiteModulesTests, SignatureHelpTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("A.cppm", R"cpp(
export module A;
export void printA(int a);
  )cpp");

  llvm::StringLiteral UserContents = R"cpp(
import A;
void func() {
  printA(^);
}
)cpp";

  CDB.addFile("Use.cpp", UserContents);
  Annotations Test(UserContents);

  ModulesBuilder Builder(CDB);

  ParseInputs Use = getInputs("Use.cpp", CDB);
  Use.ModulesManager = &Builder;

  std::unique_ptr<CompilerInvocation> CI =
      buildCompilerInvocation(Use, DiagConsumer);
  EXPECT_TRUE(CI);

  auto Preamble =
      buildPreamble(getFullPath("Use.cpp"), *CI, Use, /*InMemory=*/true,
                    /*Callback=*/nullptr);
  EXPECT_TRUE(Preamble);
  EXPECT_TRUE(Preamble->RequiredModules);

  auto Result = signatureHelp(getFullPath("Use.cpp"), Test.point(), *Preamble,
                              Use, MarkupKind::PlainText);
  EXPECT_FALSE(Result.signatures.empty());
  EXPECT_EQ(Result.signatures[0].label, "printA(int a) -> void");
  EXPECT_EQ(Result.signatures[0].parameters[0].labelString, "int a");
}

TEST_F(PrerequisiteModulesTests, ReusablePrerequisiteModulesTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("M.cppm", R"cpp(
export module M;
export int M = 43;
  )cpp");
  CDB.addFile("A.cppm", R"cpp(
export module A;
import M;
export int A = 43 + M;
  )cpp");
  CDB.addFile("B.cppm", R"cpp(
export module B;
import M;
export int B = 44 + M;
  )cpp");

  ModulesBuilder Builder(CDB);

  auto AInfo = Builder.buildPrerequisiteModulesFor(getFullPath("A.cppm"), FS);
  EXPECT_TRUE(AInfo);
  auto BInfo = Builder.buildPrerequisiteModulesFor(getFullPath("B.cppm"), FS);
  EXPECT_TRUE(BInfo);
  HeaderSearchOptions HSOptsA(TestDir);
  HeaderSearchOptions HSOptsB(TestDir);
  AInfo->adjustHeaderSearchOptions(HSOptsA);
  BInfo->adjustHeaderSearchOptions(HSOptsB);

  EXPECT_FALSE(HSOptsA.PrebuiltModuleFiles.empty());
  EXPECT_FALSE(HSOptsB.PrebuiltModuleFiles.empty());

  // Check that we're reusing the module files.
  EXPECT_EQ(HSOptsA.PrebuiltModuleFiles, HSOptsB.PrebuiltModuleFiles);

  // Update M.cppm to check if the modules builder can update correctly.
  CDB.addFile("M.cppm", R"cpp(
export module M;
export constexpr int M = 43;
  )cpp");

  ParseInputs AUse = getInputs("A.cppm", CDB);
  AUse.ModulesManager = &Builder;
  std::unique_ptr<CompilerInvocation> AInvocation =
      buildCompilerInvocation(AUse, DiagConsumer);
  EXPECT_FALSE(AInfo->canReuse(*AInvocation, FS.view(TestDir)));

  ParseInputs BUse = getInputs("B.cppm", CDB);
  AUse.ModulesManager = &Builder;
  std::unique_ptr<CompilerInvocation> BInvocation =
      buildCompilerInvocation(BUse, DiagConsumer);
  EXPECT_FALSE(BInfo->canReuse(*BInvocation, FS.view(TestDir)));

  auto NewAInfo =
      Builder.buildPrerequisiteModulesFor(getFullPath("A.cppm"), FS);
  auto NewBInfo =
      Builder.buildPrerequisiteModulesFor(getFullPath("B.cppm"), FS);
  EXPECT_TRUE(NewAInfo);
  EXPECT_TRUE(NewBInfo);
  HeaderSearchOptions NewHSOptsA(TestDir);
  HeaderSearchOptions NewHSOptsB(TestDir);
  NewAInfo->adjustHeaderSearchOptions(NewHSOptsA);
  NewBInfo->adjustHeaderSearchOptions(NewHSOptsB);

  EXPECT_FALSE(NewHSOptsA.PrebuiltModuleFiles.empty());
  EXPECT_FALSE(NewHSOptsB.PrebuiltModuleFiles.empty());

  EXPECT_EQ(NewHSOptsA.PrebuiltModuleFiles, NewHSOptsB.PrebuiltModuleFiles);
  // Check that we didn't reuse the old and stale module files.
  EXPECT_NE(NewHSOptsA.PrebuiltModuleFiles, HSOptsA.PrebuiltModuleFiles);
}

TEST_F(PrerequisiteModulesTests, ScanningCacheTest) {
  MockDirectoryCompilationDatabase CDB(TestDir, FS);

  CDB.addFile("M.cppm", R"cpp(
export module M;
  )cpp");
  CDB.addFile("A.cppm", R"cpp(
export module A;
import M;
  )cpp");
  CDB.addFile("B.cppm", R"cpp(
export module B;
import M;
  )cpp");

  ModulesBuilder Builder(CDB);

  Builder.buildPrerequisiteModulesFor(getFullPath("A.cppm"), FS);
  Builder.buildPrerequisiteModulesFor(getFullPath("B.cppm"), FS);
  EXPECT_EQ(CDB.getGlobalScanningCount(), 1u);
}

} // namespace
} // namespace clang::clangd

#endif

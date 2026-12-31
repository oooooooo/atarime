// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//     * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//     * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "win32/base/files_in_use.h"

#include <windows.h>

#include <filesystem>
#include <string>

#include "base/win32/wide_char.h"
#include "testing/gunit.h"
#include "testing/mozctest.h"

namespace mozc {
namespace win32 {
namespace {

namespace fs = std::filesystem;

class FilesInUseTest : public ::testing::Test {
 protected:
  void SetUp() override {
    // version.dll stands for the DLL of the IME.
    wchar_t system_dir[MAX_PATH] = {};
    ASSERT_NE(::GetSystemDirectory(system_dir, MAX_PATH), 0);
    fs::copy_file(fs::path(system_dir) / L"version.dll", dir_ / L"loaded.dll");
    fs::copy_file(fs::path(system_dir) / L"version.dll", dir_ / L"idle.dll");
    loaded_ = ::LoadLibrary((dir_ / L"loaded.dll").c_str());
    ASSERT_NE(loaded_, nullptr);
  }

  void TearDown() override { ::FreeLibrary(loaded_); }

  const TempDirectory temp_dir_ = testing::MakeTempDirectoryOrDie();
  const fs::path dir_ = Utf8ToWide(temp_dir_.path());
  HMODULE loaded_ = nullptr;
};

TEST_F(FilesInUseTest, RenamesOnlyLoadedFiles) {
  RenameFilesInUse(dir_, L".1.old");

  EXPECT_FALSE(fs::exists(dir_ / L"loaded.dll"));
  EXPECT_TRUE(fs::exists(dir_ / L"loaded.dll.1.old"));
  EXPECT_TRUE(fs::exists(dir_ / L"idle.dll"));

  // The program that has loaded the file can still use it.
  EXPECT_NE(::GetProcAddress(loaded_, "GetFileVersionInfoW"), nullptr);
}

TEST_F(FilesInUseTest, RestoresFilesWhenInstallationFails) {
  RenameFilesInUse(dir_, L".1.old");
  RestoreRenamedFiles(dir_, L".1.old");

  EXPECT_TRUE(fs::exists(dir_ / L"loaded.dll"));
  EXPECT_FALSE(fs::exists(dir_ / L"loaded.dll.1.old"));
}

TEST_F(FilesInUseTest, RestoreKeepsNewFilesAndFilesOfOtherUpdates) {
  RenameFilesInUse(dir_, L".1.old");
  fs::copy_file(dir_ / L"idle.dll", dir_ / L"loaded.dll");
  fs::copy_file(dir_ / L"idle.dll", dir_ / L"other.dll.2.old");
  RestoreRenamedFiles(dir_, L".1.old");

  EXPECT_TRUE(fs::exists(dir_ / L"loaded.dll.1.old"));
  EXPECT_TRUE(fs::exists(dir_ / L"other.dll.2.old"));
  EXPECT_FALSE(fs::exists(dir_ / L"other.dll"));
}

}  // namespace
}  // namespace win32
}  // namespace mozc

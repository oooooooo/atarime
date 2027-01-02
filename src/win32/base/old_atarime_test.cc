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

#include "win32/base/old_atarime.h"

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "base/win32/wide_char.h"
#include "testing/gunit.h"
#include "testing/mozctest.h"

namespace mozc {
namespace win32 {
namespace {

namespace fs = std::filesystem;

void Write(const fs::path& path, const std::string& content) {
  std::ofstream(path, std::ios::binary) << content;
}

std::string Read(const fs::path& path) {
  std::ifstream stream(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(stream), {});
}

uint64_t Now() {
  ULARGE_INTEGER time = {};
  FILETIME file_time = {};
  ::GetSystemTimePreciseAsFileTime(&file_time);
  time.LowPart = file_time.dwLowDateTime;
  time.HighPart = file_time.dwHighDateTime;
  return time.QuadPart;
}

class CopyOldProfileTest : public ::testing::Test {
 protected:
  void SetUp() override { fs::create_directory(old_); }

  const TempDirectory temp_dir_ = testing::MakeTempDirectoryOrDie();
  const fs::path old_ = fs::path(Utf8ToWide(temp_dir_.path())) / L"Mozc";
  const fs::path new_ = fs::path(Utf8ToWide(temp_dir_.path())) / L"Atarime";
};

TEST_F(CopyOldProfileTest, KeepsSettingsAndLearnedWordsInBothFolders) {
  Write(old_ / L"config1.db", "settings");
  Write(old_ / L".history.db", "learned words");
  ::SetFileAttributes((old_ / L".history.db").c_str(), FILE_ATTRIBUTE_HIDDEN);

  EXPECT_TRUE(CopyOldProfile(old_, new_, Now()));

  EXPECT_EQ(Read(new_ / L"config1.db"), "settings");
  EXPECT_EQ(Read(new_ / L".history.db"), "learned words");
  EXPECT_EQ(Read(old_ / L"config1.db"), "settings");
  EXPECT_EQ(Read(old_ / L".history.db"), "learned words");
}

TEST_F(CopyOldProfileTest, DoesNotReplaceNewerFiles) {
  fs::create_directory(new_);
  Write(old_ / L"config1.db", "old settings");
  Write(new_ / L"config1.db", "new settings");

  EXPECT_TRUE(CopyOldProfile(old_, new_, Now()));

  EXPECT_EQ(Read(new_ / L"config1.db"), "new settings");
}

TEST_F(CopyOldProfileTest, CopiesOnlyOnce) {
  Write(old_ / L"config1.db", "settings");
  EXPECT_TRUE(CopyOldProfile(old_, new_, Now()));
  fs::remove(new_ / L"config1.db");

  // The user has reset the settings of Atarime. Do not bring the old ones back.
  EXPECT_TRUE(CopyOldProfile(old_, new_, Now()));

  EXPECT_FALSE(fs::exists(new_ / L"config1.db"));
}

TEST_F(CopyOldProfileTest, CopiesTheRestNextTimeAfterFailure) {
  Write(old_ / L"config1.db", "settings");
  Write(old_ / L"user_dictionary.db", "words");
  const HANDLE locked =
      ::CreateFile((old_ / L"user_dictionary.db").c_str(), GENERIC_READ, 0,
                   nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  ASSERT_NE(locked, INVALID_HANDLE_VALUE);
  EXPECT_FALSE(CopyOldProfile(old_, new_, Now()));
  ::CloseHandle(locked);
  // The converter has started without the file and made a new one.
  Write(new_ / L"user_dictionary.db", "");

  EXPECT_TRUE(CopyOldProfile(old_, new_, Now()));

  EXPECT_EQ(Read(new_ / L"config1.db"), "settings");
  EXPECT_EQ(Read(new_ / L"user_dictionary.db"), "words");
}

TEST_F(CopyOldProfileTest, LeavesFilesOfRunningProgramsAndLogs) {
  Write(old_ / L".session.ipc", "the pipe of the old server");
  Write(old_ / L".server.lock", "");
  Write(old_ / L"mozc_server.exe.log", "log");

  EXPECT_TRUE(CopyOldProfile(old_, new_, Now()));

  EXPECT_FALSE(fs::exists(new_ / L".session.ipc"));
  EXPECT_FALSE(fs::exists(new_ / L".server.lock"));
  EXPECT_FALSE(fs::exists(new_ / L"mozc_server.exe.log"));
}

TEST_F(CopyOldProfileTest, DoesNotTakeWordsOfMozcUsedLater) {
  fs::remove(old_);
  EXPECT_TRUE(CopyOldProfile(old_, new_, Now()));
  fs::create_directory(old_);
  Write(old_ / L"boundary.db", "words of Mozc");

  EXPECT_TRUE(CopyOldProfile(old_, new_, Now()));

  EXPECT_FALSE(fs::exists(new_ / L"boundary.db"));
}

TEST_F(CopyOldProfileTest, DoesNotTakeWordsOfMozcInstalledAfterTheUpdate) {
  fs::remove(old_);
  const uint64_t updated_at = Now();
  ::Sleep(50);
  fs::create_directory(old_);
  Write(old_ / L"boundary.db", "words of Mozc");

  // The user starts Atarime for the first time after using Mozc.
  EXPECT_TRUE(CopyOldProfile(old_, new_, updated_at));

  EXPECT_FALSE(fs::exists(new_ / L"boundary.db"));
}

}  // namespace
}  // namespace win32
}  // namespace mozc

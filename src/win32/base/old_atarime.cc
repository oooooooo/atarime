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

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "absl/log/log.h"
#include "base/const.h"
#include "base/system_util.h"
#include "base/win32/wide_char.h"

namespace mozc {
namespace win32 {
namespace {

namespace fs = std::filesystem;

constexpr wchar_t kImportRegValue[] = L"ImportOldProfile";
constexpr wchar_t kImportedFile[] = L".imported_old_profile";
constexpr wchar_t kTemporaryExtension[] = L".importing";

// The names of the pipes, the locks and the logs belong to the running
// programs.
bool IsPartOfProfile(const fs::path& path) {
  const fs::path extension = path.extension();
  return extension != L".ipc" && extension != L".lock" && extension != L".log";
}

// Copies through a temporary file so that a failure does not leave a part of
// the file under the final name.
bool CopyFileIfMissing(const fs::path& from, const fs::path& to) {
  std::error_code error;
  if (fs::exists(to, error)) {
    return true;
  }
  const fs::path temporary = to.wstring() + kTemporaryExtension;
  if (!::CopyFile(from.c_str(), temporary.c_str(), FALSE) ||
      !::MoveFileEx(temporary.c_str(), to.c_str(), 0)) {
    LOG(ERROR) << "Cannot copy " << WideToUtf8(from.wstring()) << ": "
               << ::GetLastError();
    ::DeleteFile(temporary.c_str());
    return false;
  }
  return true;
}

}  // namespace

bool CopyOldProfile(const fs::path& old_dir, const fs::path& new_dir) {
  std::error_code error;
  if (fs::exists(new_dir / kImportedFile, error) ||
      !fs::is_directory(old_dir, error)) {
    return true;
  }
  fs::create_directories(new_dir, error);
  bool succeeded = true;
  fs::directory_iterator it(old_dir, error);
  for (const fs::directory_iterator end; !error && it != end;
       it.increment(error)) {
    std::error_code ignored;
    if (it->is_regular_file(ignored) && IsPartOfProfile(it->path()) &&
        !CopyFileIfMissing(it->path(), new_dir / it->path().filename())) {
      succeeded = false;
    }
  }
  if (error || !succeeded) {
    return false;
  }
  return std::ofstream(new_dir / kImportedFile).good();
}

bool RequestImportOfOldProfile() {
  const DWORD value = 1;
  return ::RegSetKeyValueW(HKEY_LOCAL_MACHINE, kMozcRegKey, kImportRegValue,
                           REG_DWORD, &value, sizeof(value)) == ERROR_SUCCESS;
}

bool ImportOldProfileIfRequested() {
  DWORD value = 0;
  DWORD size = sizeof(value);
  if (::RegGetValueW(HKEY_LOCAL_MACHINE, kMozcRegKey, kImportRegValue,
                     RRF_RT_REG_DWORD, nullptr, &value,
                     &size) != ERROR_SUCCESS ||
      value != 1) {
    return false;
  }
  const fs::path new_dir = Utf8ToWide(SystemUtil::GetUserProfileDirectory());
  std::error_code error;
  if (fs::exists(new_dir / kImportedFile, error)) {
    return false;
  }
  if (!CopyOldProfile(new_dir.parent_path() / L"Mozc", new_dir)) {
    LOG(ERROR) << "Cannot copy all the files of the old profile";
  }
  return true;
}

}  // namespace win32
}  // namespace mozc

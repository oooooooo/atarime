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

constexpr wchar_t kUpdatedAtRegValue[] = L"OldVersionReplacedAt";
constexpr wchar_t kImportedFile[] = L".imported_old_profile";
constexpr wchar_t kTemporaryExtension[] = L".importing";

// The names of the pipes, the locks and the logs belong to the running
// programs.
bool IsPartOfProfile(const fs::path& path) {
  const fs::path extension = path.extension();
  return extension != L".ipc" && extension != L".lock" && extension != L".log";
}

uint64_t ToInteger(const FILETIME& time) {
  return ULARGE_INTEGER{{time.dwLowDateTime, time.dwHighDateTime}}.QuadPart;
}

bool IsDirectoryMadeBefore(const fs::path& path, uint64_t time) {
  WIN32_FILE_ATTRIBUTE_DATA data = {};
  return ::GetFileAttributesEx(path.c_str(), GetFileExInfoStandard, &data) &&
         (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
         ToInteger(data.ftCreationTime) <= time;
}

// Copies through a temporary file so that a failure does not leave a part of
// the file under the final name. The temporary file stays after a failure. It
// tells the next call to replace the file, which the converter has made in the
// meantime without the learned words.
bool CopyFileIfMissing(const fs::path& from, const fs::path& to) {
  const fs::path temporary = to.wstring() + kTemporaryExtension;
  std::error_code error;
  if (fs::exists(to, error) && !fs::exists(temporary, error)) {
    return true;
  }
  if (!::CopyFile(from.c_str(), temporary.c_str(), FALSE) ||
      !::MoveFileEx(temporary.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) {
    LOG(ERROR) << "Cannot copy " << WideToUtf8(from.wstring()) << ": "
               << ::GetLastError();
    std::ofstream(temporary, std::ios::app);
    return false;
  }
  return true;
}

}  // namespace

bool CopyOldProfile(const fs::path& old_dir, const fs::path& new_dir,
                    uint64_t updated_at) {
  std::error_code error;
  if (fs::exists(new_dir / kImportedFile, error)) {
    return true;
  }
  fs::create_directories(new_dir, error);
  if (!IsDirectoryMadeBefore(old_dir, updated_at)) {
    return std::ofstream(new_dir / kImportedFile).good();
  }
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
  FILETIME now = {};
  ::GetSystemTimeAsFileTime(&now);
  const uint64_t value = ToInteger(now);
  return ::RegSetKeyValueW(HKEY_LOCAL_MACHINE, kMozcRegKey, kUpdatedAtRegValue,
                           REG_QWORD, &value, sizeof(value)) == ERROR_SUCCESS;
}

bool ImportOldProfileIfRequested() {
  uint64_t updated_at = 0;
  DWORD size = sizeof(updated_at);
  if (::RegGetValueW(HKEY_LOCAL_MACHINE, kMozcRegKey, kUpdatedAtRegValue,
                     RRF_RT_REG_QWORD, nullptr, &updated_at,
                     &size) != ERROR_SUCCESS) {
    return false;
  }
  const fs::path new_dir = Utf8ToWide(SystemUtil::GetUserProfileDirectory());
  std::error_code error;
  if (fs::exists(new_dir / kImportedFile, error)) {
    return false;
  }
  if (!CopyOldProfile(new_dir.parent_path() / L"Mozc", new_dir, updated_at)) {
    LOG(ERROR) << "Cannot copy all the files of the old profile";
  }
  return true;
}

}  // namespace win32
}  // namespace mozc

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

#include <wil/resource.h>
#include <windows.h>

#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace mozc {
namespace win32 {
namespace {

namespace fs = std::filesystem;

// Returns a copy of the list so that callers can rename the files.
std::vector<fs::path> ListFiles(const std::wstring& dir) {
  std::vector<fs::path> files;
  std::error_code error;
  for (fs::directory_iterator it(dir, error), end; !error && it != end;
       it.increment(error)) {
    std::error_code ignored;
    if (it->is_regular_file(ignored)) {
      files.push_back(it->path());
    }
  }
  return files;
}

// Windows does not let anyone open a loaded DLL or a running EXE for writing.
bool IsInUse(const fs::path& path) {
  const wil::unique_hfile file(
      ::CreateFile(path.c_str(), GENERIC_WRITE,
                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                   nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
  return !file && ::GetLastError() == ERROR_SHARING_VIOLATION;
}

}  // namespace

void RenameFilesInUse(const std::wstring& dir, const std::wstring& suffix) {
  for (const fs::path& path : ListFiles(dir)) {
    const std::wstring renamed = path.wstring() + suffix;
    if (IsInUse(path) && ::MoveFileEx(path.c_str(), renamed.c_str(), 0)) {
      ::MoveFileEx(renamed.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    }
  }
}

void RestoreRenamedFiles(const std::wstring& dir, const std::wstring& suffix) {
  for (const fs::path& path : ListFiles(dir)) {
    const std::wstring renamed = path.wstring();
    if (renamed.ends_with(suffix)) {
      // Fails if there is a new file, because replacing is not requested.
      ::MoveFileEx(renamed.c_str(),
                   renamed.substr(0, renamed.size() - suffix.size()).c_str(),
                   0);
    }
  }
}

}  // namespace win32
}  // namespace mozc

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

#include "win32/base/tip_core.h"

#include <windows.h>

#include <algorithm>
#include <string>
#include <string_view>

#include "base/const.h"

namespace mozc {
namespace win32 {

bool IsTipCoreId(std::wstring_view id) {
  return id.size() == 12 && std::all_of(id.begin(), id.end(), [](wchar_t c) {
           return (L'0' <= c && c <= L'9') || (L'a' <= c && c <= L'f');
         });
}

std::wstring GetInstalledTipCoreId() {
  wchar_t id[64] = {};
  DWORD size = sizeof(id);
  if (::RegGetValueW(HKEY_LOCAL_MACHINE, kMozcRegKey, kTipCoreRegValue,
                     RRF_RT_REG_SZ, nullptr, id, &size) != ERROR_SUCCESS ||
      !IsTipCoreId(id)) {
    return L"";
  }
  return id;
}

}  // namespace win32
}  // namespace mozc

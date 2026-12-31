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

#ifndef MOZC_WIN32_BASE_TIP_CORE_H_
#define MOZC_WIN32_BASE_TIP_CORE_H_

#include <string>
#include <string_view>

namespace mozc {
namespace win32 {

// The text service is in a DLL called core, whose file name is one of these
// prefixes, the ID of the core and ".dll". See win32/tip/tip_shim.h.
// installer_oss_64bit.wxs has the same names.
inline constexpr wchar_t kTipCorePrefix32[] = L"mozc_tip32_";
inline constexpr wchar_t kTipCorePrefix64[] = L"mozc_tip64_";

// The value in `mozc::kMozcRegKey` of HKEY_LOCAL_MACHINE that has the ID.
inline constexpr wchar_t kTipCoreRegValue[] = L"TipCore";

// Returns true if `id` can be the ID that build_installer.py gives. Anything
// that could point to another file is rejected.
bool IsTipCoreId(std::wstring_view id);

// Returns the ID of the installed core, or an empty string if there is none.
std::wstring GetInstalledTipCoreId();

}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_BASE_TIP_CORE_H_

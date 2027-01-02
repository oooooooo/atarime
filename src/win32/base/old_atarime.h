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

// Takes over from Atarime v0.1.3 and earlier, which had the identifiers and the
// folders of Mozc on Windows.

#ifndef MOZC_WIN32_BASE_OLD_ATARIME_H_
#define MOZC_WIN32_BASE_OLD_ATARIME_H_

#include <guiddef.h>

#include <cstdint>
#include <filesystem>

namespace mozc {
namespace win32 {

inline constexpr wchar_t kOldUpgradeCode[] =
    L"{DD94B570-B5E2-4100-9D42-61930C611D8A}";

// {10A67BC8-22FA-4A59-90DC-2546652C56BF}
inline constexpr GUID kOldTextService = {
    0x10a67bc8,
    0x22fa,
    0x4a59,
    {0x90, 0xdc, 0x25, 0x46, 0x65, 0x2c, 0x56, 0xbf}};

// {186F700C-71CF-43FE-A00E-AACB1D9E6D3D}
inline constexpr GUID kOldProfile = {
    0x186f700c,
    0x71cf,
    0x43fe,
    {0xa0, 0x0e, 0xaa, 0xcb, 0x1d, 0x9e, 0x6d, 0x3d}};

// Copies the settings and the learned words to |new_dir|, without replacing
// existing files. Does nothing after it has succeeded once. Returns false if a
// file could not be copied, and copies that file next time.
// Ignores |old_dir| if it was made after |updated_at| (in the unit of
// FILETIME), because it then belongs to Mozc.
bool CopyOldProfile(const std::filesystem::path& old_dir,
                    const std::filesystem::path& new_dir, uint64_t updated_at);

// Records for all the users of the computer that the old version was replaced
// now. Needs the administrative privileges.
bool RequestImportOfOldProfile();

// Copies the profile of the current user if the old version was installed.
// Otherwise the old folder belongs to Mozc. Returns true if it has tried to
// copy.
bool ImportOldProfileIfRequested();

}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_BASE_OLD_ATARIME_H_

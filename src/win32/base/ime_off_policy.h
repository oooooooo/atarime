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

#ifndef MOZC_WIN32_BASE_IME_OFF_POLICY_H_
#define MOZC_WIN32_BASE_IME_OFF_POLICY_H_

#include <string>

#include "absl/strings/string_view.h"
#include "absl/types/span.h"

namespace mozc {
namespace win32 {

// What is known about the text field that has just got the focus.
struct FocusedField {
  // Executable name without the directory. e.g. "chrome.exe".
  absl::string_view process_name;
  bool is_search_field = false;
  // True if the field belongs to a web page.
  bool has_page_url = false;
};

// Returns true if the IME should be turned off for `field`.
// `ime_off_apps` are the executable names registered by the user. Only ASCII
// letters are compared case-insensitively.
bool ShouldTurnOffIme(const FocusedField& field,
                      absl::Span<const std::string> ime_off_apps);

// Returns the executable name for what the user typed, which can have a
// directory or lack ".exe". Returns an empty string if there is no name.
std::string ToProcessName(absl::string_view typed);

}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_BASE_IME_OFF_POLICY_H_

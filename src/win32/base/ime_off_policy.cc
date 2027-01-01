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

#include "win32/base/ime_off_policy.h"

#include <cstddef>
#include <string>

#include "absl/algorithm/container.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"

namespace mozc {
namespace win32 {

bool ShouldTurnOffIme(const FocusedField& field,
                      absl::Span<const std::string> ime_off_apps) {
  if (absl::c_any_of(ime_off_apps, [&](const std::string& app) {
        return absl::EqualsIgnoreCase(app, field.process_name);
      })) {
    return true;
  }
  // Chrome reports its address bar as a search field, not as a URL field, when
  // a Japanese IME is active. A search box in a web page looks the same except
  // that it comes with the URL of the page.
  return absl::EqualsIgnoreCase(field.process_name, "chrome.exe") &&
         field.is_search_field && !field.has_page_url;
}

std::string ToProcessName(absl::string_view typed) {
  // "Copy as path" of Windows adds the quotation marks.
  constexpr absl::string_view kIgnored = " \"";
  const size_t begin = typed.find_first_not_of(kIgnored);
  if (begin == absl::string_view::npos) {
    return "";
  }
  typed = typed.substr(begin, typed.find_last_not_of(kIgnored) + 1 - begin);
  if (const size_t separator = typed.find_last_of("/\\");
      separator != absl::string_view::npos) {
    typed.remove_prefix(separator + 1);
  }
  if (typed.empty() || absl::EndsWithIgnoreCase(typed, ".exe")) {
    return std::string(typed);
  }
  return absl::StrCat(typed, ".exe");
}

}  // namespace win32
}  // namespace mozc

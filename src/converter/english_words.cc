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

#include "converter/english_words.h"

#include <algorithm>
#include <optional>
#include <vector>

#include "absl/strings/ascii.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "base/embedded_file.h"

namespace mozc {
namespace {

// Defines kEnglishWords.
#include "data/english_words/english_words.inc"

// Returns the lines of the list, sorted by the lowercase word.
const std::vector<absl::string_view>& GetLines() {
  static const auto* const kLines = new std::vector<absl::string_view>(
      absl::StrSplit(LoadEmbeddedFile(kEnglishWords), '\n', absl::SkipEmpty()));
  return *kLines;
}

absl::string_view GetValue(absl::string_view line) {
  return line.substr(0, line.find('\t'));
}

}  // namespace

std::optional<EnglishWord> LookupEnglishWord(absl::string_view key) {
  const std::vector<absl::string_view>& lines = GetLines();
  const auto it = std::lower_bound(
      lines.begin(), lines.end(), key,
      [](absl::string_view line, absl::string_view key) {
        const absl::string_view value = GetValue(line);
        return std::lexicographical_compare(
            value.begin(), value.end(), key.begin(), key.end(),
            [](char a, char b) {
              return absl::ascii_tolower(a) < absl::ascii_tolower(b);
            });
      });
  if (it == lines.end() || absl::AsciiStrToLower(GetValue(*it)) != key) {
    return std::nullopt;
  }
  EnglishWord word = {.value = GetValue(*it)};
  if (!absl::SimpleAtoi(it->substr(word.value.size() + 1), &word.level)) {
    return std::nullopt;
  }
  return word;
}

}  // namespace mozc

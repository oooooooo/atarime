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

#include "session/word_spacing.h"

#include <cstddef>
#include <string>

#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "base/strings/unicode.h"
#include "base/util.h"
#include "protocol/commands.pb.h"

namespace mozc {
namespace session {
namespace {

// Words like "Node.js", "C++" and "e-mail" are not divided.
bool IsWordChar(char c) {
  return absl::ascii_isalnum(c) || absl::StrContains("+#-._'/", c);
}

bool IsLatinWord(absl::string_view text) {
  if (text.size() < 2) {
    return false;
  }
  for (const char c : text) {
    if (absl::ascii_isalpha(c)) {
      return true;
    }
  }
  return false;
}

bool StartsWithLatinWordOrNumber(absl::string_view text) {
  if (!text.empty() && absl::ascii_isdigit(text.front())) {
    return true;
  }
  size_t size = 0;
  while (size < text.size() && IsWordChar(text[size])) {
    ++size;
  }
  return IsLatinWord(text.substr(0, size));
}

bool EndsWithLatinWordOrNumber(absl::string_view text) {
  if (!text.empty() && absl::ascii_isdigit(text.back())) {
    return true;
  }
  size_t begin = text.size();
  while (begin > 0 && IsWordChar(text[begin - 1])) {
    --begin;
  }
  return IsLatinWord(text.substr(begin));
}

bool IsJapanese(char32_t c) {
  // Half-width kana are not used in usual sentences. "・" is a symbol.
  if ((U'\uFF61' <= c && c <= U'\uFF9F') || c == U'・') {
    return false;
  }
  const Util::ScriptType type = Util::GetScriptType(c);
  return type == Util::HIRAGANA || type == Util::KATAKANA ||
         type == Util::KANJI;
}

bool StartsWithJapanese(absl::string_view text) {
  return !text.empty() && IsJapanese(Utf8AsUnicodeChar(text).front().char32());
}

bool EndsWithJapanese(absl::string_view text) {
  return !text.empty() && IsJapanese(Utf8AsUnicodeChar(text).back().char32());
}

}  // namespace

std::string AddSpacesBetweenLanguages(absl::string_view preceding_text,
                                      absl::string_view text) {
  const std::string whole_text = absl::StrCat(preceding_text, text);
  std::string result;
  for (size_t begin = preceding_text.size(); begin < whole_text.size();) {
    const absl::string_view before =
        absl::string_view(whole_text).substr(0, begin);
    const absl::string_view rest = absl::string_view(whole_text).substr(begin);
    if ((EndsWithJapanese(before) && StartsWithLatinWordOrNumber(rest)) ||
        (EndsWithLatinWordOrNumber(before) && StartsWithJapanese(rest))) {
      result += ' ';
    }
    const size_t size = strings::OneCharLen(rest.front());
    absl::StrAppend(&result, rest.substr(0, size));
    begin += size;
  }
  return result;
}

void AddSpacesBetweenLanguages(absl::string_view preceding_text,
                               commands::Output* output) {
  std::string text(preceding_text);
  size_t cursor = 0;
  commands::Preedit* preedit = output->mutable_preedit();
  size_t old_cursor = 0;
  const size_t old_highlighted_position = preedit->highlighted_position();
  for (commands::Preedit::Segment& segment : *preedit->mutable_segment()) {
    if (preedit->has_highlighted_position() &&
        old_cursor == old_highlighted_position) {
      preedit->set_highlighted_position(cursor);
      if (output->has_candidate_window()) {
        output->mutable_candidate_window()->set_position(cursor);
      }
    }
    old_cursor += segment.value_length();
    segment.set_value(AddSpacesBetweenLanguages(text, segment.value()));
    segment.set_value_length(Util::CharsLen(segment.value()));
    text += segment.value();
    cursor += segment.value_length();
  }
  // The cursor is at the end while converting.
  preedit->set_cursor(cursor);
}

}  // namespace session
}  // namespace mozc

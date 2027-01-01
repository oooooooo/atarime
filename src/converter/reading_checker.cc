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

#include "converter/reading_checker.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/functional/function_ref.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "base/japanese_util.h"
#include "base/strings/unicode.h"

namespace mozc {
namespace {

// The longest common readings of one kanji, like "うけたまわ" of "承".
constexpr size_t kMaxReadingSize = 5;

// Katakana and hiragana, and both widths of symbols are the same.
std::u32string Normalize(absl::string_view text) {
  return strings::Utf8ToUtf32(japanese_util::KatakanaToHiragana(
      japanese_util::FullWidthAsciiToHalfWidthAscii(text)));
}

bool IsKana(char32_t c) { return (U'ぁ' <= c && c <= U'ゖ') || c == U'ー'; }

bool IsKanji(char32_t c) {
  // "ヶ" is read as "か" in "一ヶ月".
  return (U'\u3400' <= c && c <= U'\u9FFF') || c == U'々' || c == U'〆' ||
         c == U'ヶ';
}

bool IsNumberOrLatinLetter(char32_t c) {
  return (U'0' <= c && c <= U'9') || (U'A' <= c && c <= U'Z') ||
         (U'a' <= c && c <= U'z');
}

}  // namespace

bool CanBeReadAs(absl::string_view value, absl::string_view reading) {
  const std::u32string kana = Normalize(reading);
  // `ends[i]` is true if the characters of `value` so far can be read as the
  // first `i` characters of `kana`.
  std::vector<bool> ends(kana.size() + 1, false);
  ends[0] = true;
  for (const char32_t c : Normalize(value)) {
    std::vector<bool> next_ends(kana.size() + 1, false);
    // Some characters are not read, like the zeros of "1000".
    const bool can_be_silent = IsNumberOrLatinLetter(c);
    const size_t max_size =
        IsKanji(c) || can_be_silent ? kMaxReadingSize : 0;
    for (size_t begin = 0; begin <= kana.size(); ++begin) {
      if (!ends[begin]) {
        continue;
      }
      if (can_be_silent) {
        next_ends[begin] = true;
      }
      if (begin < kana.size() && kana[begin] == c) {
        next_ends[begin + 1] = true;
      }
      const size_t max_end = std::min(begin + max_size, kana.size());
      for (size_t end = begin; end < max_end && IsKana(kana[end]); ++end) {
        next_ends[end + 1] = true;
      }
    }
    ends = std::move(next_ends);
  }
  return !value.empty() && ends.back();
}

std::optional<std::vector<std::string>> SplitByReadings(
    absl::string_view value, absl::Span<const std::string> readings,
    absl::FunctionRef<bool(size_t index, absl::string_view part)> is_known) {
  // The best way to split `value` before a position.
  struct Way {
    std::vector<std::string> parts;
    int known_parts = 0;
    bool is_single = true;
  };
  // The ends of the characters of `value`.
  std::vector<size_t> positions;
  for (const absl::string_view c : Utf8AsChars(value)) {
    positions.push_back(c.data() + c.size() - value.data());
  }

  std::map<size_t, Way> ways = {{0, Way()}};
  for (size_t i = 0; i < readings.size(); ++i) {
    std::map<size_t, Way> next_ways;
    for (const auto& [begin, way] : ways) {
      for (const size_t end : positions) {
        if (end <= begin) {
          continue;
        }
        const absl::string_view part = value.substr(begin, end - begin);
        if (!CanBeReadAs(part, readings[i])) {
          continue;
        }
        Way next = way;
        next.parts.emplace_back(part);
        next.known_parts += is_known(i, part) ? 1 : 0;
        const auto [it, inserted] = next_ways.try_emplace(end, next);
        if (inserted) {
          continue;
        }
        if (next.known_parts > it->second.known_parts) {
          it->second = std::move(next);
        } else if (next.known_parts == it->second.known_parts) {
          it->second.is_single = false;
        }
      }
    }
    ways = std::move(next_ways);
  }
  const auto it = ways.find(value.size());
  if (it == ways.end() || !it->second.is_single) {
    return std::nullopt;
  }
  return std::move(it->second.parts);
}

}  // namespace mozc

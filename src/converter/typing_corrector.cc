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

#include "converter/typing_corrector.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "base/japanese_util.h"
#include "base/strings/unicode.h"
#include "converter/connector.h"
#include "converter/segmenter.h"
#include "dictionary/dictionary_interface.h"
#include "dictionary/dictionary_token.h"
#include "dictionary/pos_matcher.h"
#include "engine/modules.h"
#include "request/options.h"

namespace mozc {
namespace {

using ::mozc::dictionary::DictionaryInterface;
using ::mozc::dictionary::PosMatcher;
using ::mozc::dictionary::Token;

constexpr size_t kMinRomajiSize = 4;
// Keeps the wait after the Space key short.
constexpr size_t kMaxRomajiSize = 60;
// Shorter readings give too few clues to tell a mistake from a rare word.
constexpr size_t kMinReadingChars = 4;
// Costs are -500 * log(probability). The values were chosen by converting
// correctly typed and mistyped sentences.
constexpr int kMinGain = 3000;
// Swapped keys are the most common mistake.
constexpr int kNonSwapPenalty = 1500;

// The costs that ImmutableConverter gives to characters without a word.
constexpr int kUnknownCharCost = 32767;
constexpr int kNumberCost = 3000;

// The part-of-speech id of the beginning and the end of a sentence.
constexpr uint16_t kBosEosId = 0;

constexpr int kUnreachable = std::numeric_limits<int>::max() / 4;

constexpr absl::string_view kInsertedKeys = "abdefghijkmnoprstuwyz-";

// Returns the keys next to `key` on the QWERTY layout.
absl::string_view GetNeighborKeys(char key) {
  static constexpr absl::string_view kNeighbors[] = {
      "qwsz",    // a
      "vghn",    // b
      "xdfv",    // c
      "serfcx",  // d
      "wsdr",    // e
      "drtgvc",  // f
      "ftyhbv",  // g
      "gyujnb",  // h
      "ujko",    // i
      "huikmn",  // j
      "jiolm",   // k
      "kop",     // l
      "njk",     // m
      "bhjm",    // n
      "iklp",    // o
      "ol-",     // p
      "wa",      // q
      "edft",    // r
      "awedxz",  // s
      "rfgy",    // t
      "yhji",    // u
      "cfgb",    // v
      "qase",    // w
      "zsdc",    // x
      "tghu",    // y
      "asx",     // z
  };
  if (key == '-') {
    return "p";
  }
  return absl::ascii_islower(key) ? kNeighbors[key - 'a'] : "";
}

// Digits and punctuation marks are never corrected.
bool IsCorrectableKey(char key) {
  return absl::ascii_islower(key) || key == '-';
}

bool HasLatinLetter(absl::string_view text) {
  return std::any_of(text.begin(), text.end(), absl::ascii_isalpha);
}

bool IsTrailByte(char c) { return (c & 0xC0) == 0x80; }

std::string ToReading(absl::string_view romaji) {
  return japanese_util::FullWidthAsciiToHalfWidthAscii(
      japanese_util::RomanjiToHiragana(romaji));
}

// Returns the readings made by changing one key, with their penalties.
std::map<std::string, int> GetCorrectedReadings(absl::string_view romaji,
                                                absl::string_view typed) {
  std::map<std::string, int> readings;
  auto add = [&](absl::string_view head, absl::string_view changed,
                 absl::string_view tail, int penalty) {
    std::string reading = ToReading(absl::StrCat(head, changed, tail));
    if (reading.empty() || reading == typed || HasLatinLetter(reading)) {
      return;
    }
    const auto [it, inserted] =
        readings.try_emplace(std::move(reading), penalty);
    it->second = std::min(it->second, penalty);
  };

  for (size_t i = 0; i <= romaji.size(); ++i) {
    const absl::string_view head = romaji.substr(0, i);
    const absl::string_view tail = romaji.substr(i);
    for (const char& key : kInsertedKeys) {
      add(head, absl::string_view(&key, 1), tail, kNonSwapPenalty);
    }
    if (tail.empty() || !IsCorrectableKey(tail[0])) {
      continue;
    }
    add(head, "", tail.substr(1), kNonSwapPenalty);
    const absl::string_view neighbors = GetNeighborKeys(tail[0]);
    for (const char& key : neighbors) {
      add(head, absl::string_view(&key, 1), tail.substr(1), kNonSwapPenalty);
    }
    if (tail.size() >= 2 && IsCorrectableKey(tail[1])) {
      const char swapped[] = {tail[1], tail[0]};
      add(head, absl::string_view(swapped, 2), tail.substr(2), 0);
    }
  }
  return readings;
}

struct Word {
  size_t key_size = 0;
  uint16_t lid = 0;
  uint16_t rid = 0;
  int cost = 0;
};

// Collects the words whose keys have `min_key_size` bytes or more. Words that
// differ only in their surfaces are merged into the cheapest one.
class WordCollector : public DictionaryInterface::Callback {
 public:
  explicit WordCollector(size_t min_key_size) : min_key_size_(min_key_size) {}

  ResultType OnKey(absl::string_view key) override {
    return key.size() < min_key_size_ ? TRAVERSE_NEXT_KEY : TRAVERSE_CONTINUE;
  }

  ResultType OnToken(absl::string_view key, absl::string_view expanded_key,
                     Token token) override {
    for (Word& word : words_) {
      if (word.key_size == key.size() && word.lid == token.lid &&
          word.rid == token.rid) {
        word.cost = std::min(word.cost, token.cost);
        return TRAVERSE_CONTINUE;
      }
    }
    words_.push_back({key.size(), token.lid, token.rid, token.cost});
    return TRAVERSE_CONTINUE;
  }

  std::vector<Word>& words() { return words_; }

 private:
  const size_t min_key_size_;
  std::vector<Word> words_;
};

// The cheapest cost for each part-of-speech id at one position.
using BestCosts = std::vector<std::pair<uint16_t, int>>;

void UpdateBestCost(uint16_t id, int cost, BestCosts& costs) {
  for (auto& [existing_id, existing_cost] : costs) {
    if (existing_id == id) {
      existing_cost = std::min(existing_cost, cost);
      return;
    }
  }
  costs.emplace_back(id, cost);
}

// Calculates the cost of the best conversion of a reading, and of the readings
// that differ from it in a few characters.
//
// ImmutableConverter gives the same kind of cost, but it needs about 1 msec for
// each reading, and there are hundreds of them. This class keeps the best costs
// of the typed reading from both ends, and looks up only the words that touch
// the changed characters.
class ReadingScorer {
 public:
  ReadingScorer(const engine::Modules& modules,
                const ConversionOptions& options, absl::string_view typed)
      : options_(options),
        dictionary_(modules.GetDictionary()),
        connector_(modules.GetConnector()),
        segmenter_(modules.GetSegmenter()),
        pos_matcher_(modules.GetPosMatcher()),
        typed_(typed),
        costs_from_begin_(typed.size() + 1),
        costs_to_end_(typed.size() + 1) {
    std::vector<std::vector<Word>> words(typed_.size());
    costs_from_begin_[0] = {{kBosEosId, 0}};
    for (size_t pos = 0; pos < typed_.size();
         pos += strings::OneCharLen(typed_[pos])) {
      words[pos] = Lookup(typed_, pos, 1);
      AddWords(pos, words[pos], costs_from_begin_[pos], costs_from_begin_);
    }
    costs_to_end_[typed_.size()] = {{kBosEosId, 0}};
    for (size_t pos = typed_.size(); pos-- > 0;) {
      for (const Word& word : words[pos]) {
        const int cost = GetCostToEnd(word.rid, pos + word.key_size);
        if (cost < kUnreachable) {
          UpdateBestCost(word.lid, cost + word.cost, costs_to_end_[pos]);
        }
      }
    }
  }

  int GetTypedCost() const {
    return Connect(costs_from_begin_[typed_.size()], typed_.size());
  }

  int GetCost(absl::string_view reading) const {
    // The sizes of the same characters at both ends of `typed_` and `reading`.
    // For ありgたおう and ありがとう, `head` is that of あり and `tail` is that
    // of う.
    size_t head = 0;
    const size_t min_size = std::min(typed_.size(), reading.size());
    while (head < min_size && typed_[head] == reading[head]) {
      ++head;
    }
    while (head > 0 && (IsInsideChar(typed_, head) ||
                        IsInsideChar(reading, head))) {
      --head;
    }
    size_t tail = 0;
    while (tail < min_size - head && typed_[typed_.size() - 1 - tail] ==
                                         reading[reading.size() - 1 - tail]) {
      ++tail;
    }
    while (IsInsideChar(reading, reading.size() - tail)) {
      --tail;
    }
    const size_t tail_begin = reading.size() - tail;

    // Add only the words that end after `head` and begin before `tail_begin`.
    // The others are already in the costs of `typed_`.
    std::vector<BestCosts> costs(reading.size() + 1);
    for (size_t pos = 0; pos < tail_begin;
         pos += strings::OneCharLen(reading[pos])) {
      const BestCosts& from = pos <= head ? costs_from_begin_[pos] : costs[pos];
      const size_t min_key_size = pos <= head ? head - pos + 1 : 1;
      AddWords(pos, Lookup(reading, pos, min_key_size), from, costs);
    }
    int best = head == tail_begin
                   ? Connect(costs_from_begin_[head], typed_.size() - tail)
                   : kUnreachable;
    for (size_t pos = tail_begin; pos <= reading.size(); ++pos) {
      best = std::min(
          best, Connect(costs[pos], typed_.size() - (reading.size() - pos)));
    }
    return best;
  }

 private:
  static bool IsInsideChar(absl::string_view text, size_t pos) {
    return pos < text.size() && IsTrailByte(text[pos]);
  }

  std::vector<Word> Lookup(absl::string_view reading, size_t pos,
                           size_t min_key_size) const {
    WordCollector collector(min_key_size);
    dictionary_.LookupPrefix(reading.substr(pos), options_, &collector);
    // Like ImmutableConverter, always make a path with a one-character word.
    const size_t char_size = strings::OneCharLen(reading[pos]);
    if (char_size >= min_key_size) {
      const bool is_number = absl::ascii_isdigit(reading[pos]);
      const uint16_t id = is_number ? pos_matcher_.GetNumberId()
                                    : pos_matcher_.GetUnknownId();
      collector.words().push_back(
          {char_size, id, id, is_number ? kNumberCost : kUnknownCharCost});
    }
    return std::move(collector.words());
  }

  // Adds `words`, which begin at `pos`, after the paths in `from`.
  void AddWords(size_t pos, const std::vector<Word>& words,
                const BestCosts& from, std::vector<BestCosts>& costs) const {
    BestCosts best_costs_before_word;  // Many words have the same lid.
    for (const Word& word : words) {
      auto it = std::find_if(
          best_costs_before_word.begin(), best_costs_before_word.end(),
          [&](const auto& entry) { return entry.first == word.lid; });
      if (it == best_costs_before_word.end()) {
        int best = kUnreachable;
        for (const auto& [rid, cost] : from) {
          best = std::min(best, cost + GetTransitionCost(rid, word.lid));
        }
        it = best_costs_before_word.emplace(it, word.lid, best);
      }
      if (it->second < kUnreachable) {
        UpdateBestCost(word.rid, it->second + word.cost,
                       costs[pos + word.key_size]);
      }
    }
  }

  int GetTransitionCost(uint16_t rid, uint16_t lid) const {
    int cost = connector_.GetTransitionCost(rid, lid);
    if (rid == kBosEosId) {
      cost += segmenter_.GetPrefixPenalty(lid);
    }
    if (lid == kBosEosId) {
      cost += segmenter_.GetSuffixPenalty(rid);
    }
    return cost;
  }

  int GetCostToEnd(uint16_t rid, size_t typed_pos) const {
    int best = kUnreachable;
    for (const auto& [lid, cost] : costs_to_end_[typed_pos]) {
      best = std::min(best, cost + GetTransitionCost(rid, lid));
    }
    return best;
  }

  // Connects the paths in `from` to the best path from `typed_pos` to the end.
  int Connect(const BestCosts& from, size_t typed_pos) const {
    int best = kUnreachable;
    for (const auto& [rid, cost] : from) {
      best = std::min(best, cost + GetCostToEnd(rid, typed_pos));
    }
    return best;
  }

  const ConversionOptions& options_;
  const DictionaryInterface& dictionary_;
  const Connector& connector_;
  const Segmenter& segmenter_;
  const PosMatcher& pos_matcher_;
  const absl::string_view typed_;
  // Indexed by the position in `typed_` in bytes. The ids are the rids of the
  // words that end there, and the lids of the words that begin there.
  std::vector<BestCosts> costs_from_begin_;
  std::vector<BestCosts> costs_to_end_;
};

bool IsCorrectable(absl::string_view romaji, absl::string_view key) {
  if (romaji.size() < kMinRomajiSize || romaji.size() > kMaxRomajiSize) {
    return false;
  }
  // Kana input has kana here. Uppercase letters are typed for Latin words.
  if (!std::all_of(romaji.begin(), romaji.end(), [](char c) {
        return absl::ascii_isprint(c) && !absl::ascii_isupper(c);
      })) {
    return false;
  }
  if (!HasLatinLetter(key) && strings::CharsLen(key) < kMinReadingChars) {
    return false;
  }
  return ToReading(romaji) == key;
}

}  // namespace

TypingCorrector::TypingCorrector(const engine::Modules& modules)
    : modules_(modules) {}

std::optional<std::string> TypingCorrector::Correct(
    absl::string_view romaji, absl::string_view key,
    const ConversionOptions& options) const {
  if (!IsCorrectable(romaji, key)) {
    return std::nullopt;
  }

  const ReadingScorer scorer(modules_, options, key);
  // Latin letters left in the reading are a sure sign of a mistake.
  int cost_to_beat =
      scorer.GetTypedCost() - (HasLatinLetter(key) ? 0 : kMinGain);
  std::optional<std::string> best_reading;
  for (const auto& [reading, penalty] : GetCorrectedReadings(romaji, key)) {
    const int cost = scorer.GetCost(reading) + penalty;
    if (cost < cost_to_beat) {
      cost_to_beat = cost;
      best_reading = reading;
    }
  }
  return best_reading;
}

}  // namespace mozc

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
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/base/no_destructor.h"
#include "absl/container/flat_hash_map.h"
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "absl/strings/strip.h"
#include "base/japanese_util.h"
#include "base/strings/unicode.h"
#include "composer/composer.h"
#include "composer/table.h"
#include "converter/connector.h"
#include "converter/english_words.h"
#include "converter/segmenter.h"
#include "dictionary/dictionary_interface.h"
#include "dictionary/dictionary_token.h"
#include "dictionary/pos_matcher.h"
#include "engine/modules.h"
#include "prediction/user_history_storage.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "request/options.h"

namespace mozc {
namespace {

using ::mozc::dictionary::DictionaryInterface;
using ::mozc::dictionary::PosMatcher;
using ::mozc::dictionary::Token;

constexpr size_t kMinRomajiSize = 4;
constexpr size_t kMinEnglishSize = 2;
constexpr size_t kMaxEnglishSize = 24;
// Keeps the wait after the Space key short.
constexpr size_t kMaxRomajiSize = 60;
constexpr size_t kMaxSpacedRomajiSize = 120;
// Shorter readings give too few clues to tell a mistake from a rare word.
constexpr size_t kMinReadingChars = 4;
// Costs are -500 * log(probability). The values were chosen by converting
// correctly typed and mistyped sentences.
constexpr int kMinGain = 3000;
// A rare word in a short reading, like "いりゅうを" (慰留を), costs much more
// than a common one, like "りゆうを" (理由を).
constexpr size_t kMaxShortReadingChars = 6;
constexpr int kMinGainOfShortReading = 3500;
constexpr int kMinGainOfFirstChar = 5500;
// For English words that can be read as Japanese, like "issue" (いっすえ).
// "some" (染め) and "more" (漏れ) stay Japanese.
constexpr int kMinGainOfReadableWord = 2500;
// Swapped keys are the most common mistake.
constexpr int kNonSwapPenalty = 1500;
constexpr int kEnglishCost = 3000;
constexpr int kEnglishCostPerLevel = 60;
constexpr int kShortEnglishPenalty = 1000;
// For a word that is not in the list but begins with an uppercase letter.
constexpr int kUnknownEnglishCostPerKey = 1000;
// For the keys of the word that the composer made into kana, because they are
// after two uppercase letters. Without it, "DNSoutou" (DNS応答) would be a
// name.
constexpr int kUnknownEnglishCostPerKanaKey = 1000;
constexpr size_t kMinUnknownWordSize = 3;
// Shorter endings are often parts of names, like "no" of "Pomerano".
constexpr size_t kMinSizeAfterUnknownWord = 4;
// As common as the most common words in the list.
constexpr int kLearnedWordLevel = 10;
// Long ones can be whole sentences, like "gitwotukau".
constexpr int kMaxUsualLearnedSize = 8;
constexpr int kLearnedWordLevelPerExtraLetter = 20;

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

bool HasJapanese(absl::string_view text) {
  return !absl::c_all_of(text, absl::ascii_isascii);
}

bool HasUppercase(absl::string_view text) {
  return std::any_of(text.begin(), text.end(), absl::ascii_isupper);
}

bool IsTrailByte(char c) { return (c & 0xC0) == 0x80; }

// Returns true for the symbols in "3.14", "1,000" and "20-30".
bool IsSymbolInNumber(absl::string_view text, size_t pos) {
  return 0 < pos && pos + 1 < text.size() &&
         absl::StrContains(".,-", text[pos]) &&
         absl::ascii_isdigit(text[pos - 1]) &&
         absl::ascii_isdigit(text[pos + 1]);
}

std::string ToReading(absl::string_view romaji) {
  std::string reading;
  size_t begin = 0;
  auto append_until = [&](size_t end) {
    absl::StrAppend(&reading, japanese_util::RomanjiToHiragana(
                                  romaji.substr(begin, end - begin)));
    begin = end;
  };
  // Like the composer, keep the symbols between digits.
  for (size_t i = 0; i < romaji.size(); ++i) {
    if (IsSymbolInNumber(romaji, i)) {
      append_until(i);
      reading += romaji[i];
      begin = i + 1;
    }
  }
  append_until(romaji.size());
  return japanese_util::FullWidthAsciiToHalfWidthAscii(reading);
}

// Returns true if `pos` is between two digits.
bool IsInsideNumber(absl::string_view text, size_t pos) {
  return 0 < pos && pos < text.size() && absl::ascii_isdigit(text[pos - 1]) &&
         absl::ascii_isdigit(text[pos]);
}

// Returns true for readings like "mp3", which are not mistyped kana.
bool HasLatinLetterBeforeDigit(absl::string_view text) {
  for (size_t i = 1; i < text.size(); ++i) {
    if (absl::ascii_isalpha(text[i - 1]) && absl::ascii_isdigit(text[i])) {
      return true;
    }
  }
  return false;
}

// Returns what the composition shows after typing `romaji`. It differs from
// ToReading() after unfinished keys: "urlwo" is "うrlwお", not "うrlを".
std::string ToTypedReading(absl::string_view romaji) {
  // Table::GetSharedDefaultTable() has no romaji rules.
  static const absl::NoDestructor<std::shared_ptr<const composer::Table>>
      kRomajiTable([] {
        auto table = std::make_shared<composer::Table>();
        table->InitializeWithRequestAndConfig(
            commands::Request::default_instance(),
            config::Config::default_instance());
        return table;
      }());
  composer::Composer composer(*kRomajiTable,
                              commands::Request::default_instance(),
                              config::Config::default_instance());
  for (const char key : romaji) {
    commands::KeyEvent event;
    event.set_key_code(key);
    composer.InsertCharacterKeyEvent(event);
  }
  return composer.GetQueryForConversion();
}

// Returns how much cheaper than `typed` the reading `corrected` has to be.
// Neither has Latin letters.
int GetMinGain(absl::string_view typed, absl::string_view corrected) {
  if (strings::CharsLen(typed) > kMaxShortReadingChars) {
    return kMinGain;
  }
  const absl::string_view first_char =
      typed.substr(0, strings::OneCharLen(typed[0]));
  return corrected.starts_with(first_char) ? kMinGainOfShortReading
                                           : kMinGainOfFirstChar;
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

  const auto is_correctable = [&](size_t pos) {
    return IsCorrectableKey(romaji[pos]) && !IsSymbolInNumber(romaji, pos);
  };

  for (size_t i = 0; i <= romaji.size(); ++i) {
    const absl::string_view head = romaji.substr(0, i);
    const absl::string_view tail = romaji.substr(i);
    // Numbers like "100", "10:30" and "20-30" stay as they were typed.
    const bool is_between_fixed_keys = !head.empty() && !tail.empty() &&
                                       !is_correctable(i - 1) &&
                                       !is_correctable(i);
    if (!is_between_fixed_keys) {
      for (const char& key : kInsertedKeys) {
        add(head, absl::string_view(&key, 1), tail, kNonSwapPenalty);
      }
    }
    if (tail.empty() || !is_correctable(i)) {
      continue;
    }
    add(head, "", tail.substr(1), kNonSwapPenalty);
    const absl::string_view neighbors = GetNeighborKeys(tail[0]);
    for (const char& key : neighbors) {
      add(head, absl::string_view(&key, 1), tail.substr(1), kNonSwapPenalty);
    }
    if (tail.size() >= 2 && is_correctable(i + 1)) {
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

// Looks up and connects words with the same kind of cost as ImmutableConverter.
class WordConnector {
 protected:
  WordConnector(const engine::Modules& modules,
                const ConversionOptions& options)
      : options_(options),
        dictionary_(modules.GetDictionary()),
        connector_(modules.GetConnector()),
        segmenter_(modules.GetSegmenter()),
        pos_matcher_(modules.GetPosMatcher()) {}

  std::vector<Word> Lookup(absl::string_view reading, size_t pos,
                           size_t min_key_size) const {
    WordCollector collector(min_key_size);
    dictionary_.LookupPrefix(reading.substr(pos), options_, &collector);
    std::vector<Word>& words = collector.words();
    // The cost of connecting digits is so high that words with a part of a
    // number, like "こう2" (高2), would be preferred before "20".
    std::erase_if(words, [&](const Word& word) {
      return IsInsideNumber(reading, pos + word.key_size);
    });
    // Like ImmutableConverter, always make a path with a one-character word,
    // but with a single word for all the digits of a number.
    const bool is_number = absl::ascii_isdigit(reading[pos]);
    size_t size = strings::OneCharLen(reading[pos]);
    while (is_number && IsInsideNumber(reading, pos + size)) {
      ++size;
    }
    if (size >= min_key_size) {
      const uint16_t id =
          is_number ? pos_matcher_.GetNumberId() : pos_matcher_.GetUnknownId();
      words.push_back(
          {size, id, id, is_number ? kNumberCost : kUnknownCharCost});
    }
    return std::move(words);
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

  uint16_t GetUnknownId() const { return pos_matcher_.GetUnknownId(); }

 private:
  const ConversionOptions& options_;
  const DictionaryInterface& dictionary_;
  const Connector& connector_;
  const Segmenter& segmenter_;
  const PosMatcher& pos_matcher_;
};

// Calculates the cost of the best conversion of a reading, and of the readings
// that differ from it in a few characters.
//
// ImmutableConverter gives the same kind of cost, but it needs about 1 msec for
// each reading, and there are hundreds of them. This class keeps the best costs
// of the typed reading from both ends, and looks up only the words that touch
// the changed characters.
class ReadingScorer : private WordConnector {
 public:
  ReadingScorer(const engine::Modules& modules,
                const ConversionOptions& options, absl::string_view typed)
      : WordConnector(modules, options),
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
    while (head > 0 &&
           (IsInsideChar(typed_, head) || IsInsideChar(reading, head))) {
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

  const absl::string_view typed_;
  // Indexed by the position in `typed_` in bytes. The ids are the rids of the
  // words that end there, and the lids of the words that begin there.
  std::vector<BestCosts> costs_from_begin_;
  std::vector<BestCosts> costs_to_end_;
};

struct ScoredReading {
  std::string reading;
  int cost = kUnreachable;
};

// Returns true for words like "make" (まけ). "l" and "x" make only small kana,
// which nobody means in words like "hello" (へっぉ) and "taxi" (たぃ).
bool IsReadableAsJapanese(absl::string_view word) {
  return !absl::StrContains(word, 'l') && !absl::StrContains(word, 'x') &&
         !HasLatinLetter(ToReading(word));
}

bool StartsWithParticle(absl::string_view romaji) {
  return absl::c_any_of(
      std::initializer_list<absl::string_view>{
          "wo", "no", "ni", "ha", "ga", "de", "to", "mo", "kara", "made"},
      [&](absl::string_view particle) { return romaji.starts_with(particle); });
}

// Returns true if the composer makes kana again at `pos`, because two or more
// uppercase letters are before it.
bool IsBeforeKanaAfterUppercase(absl::string_view romaji, size_t pos) {
  return pos >= 2 && pos < romaji.size() &&
         absl::ascii_isupper(romaji[pos - 2]) &&
         absl::ascii_isupper(romaji[pos - 1]) &&
         absl::ascii_islower(romaji[pos]);
}

// Returns the cost of a word that is not in the list, like "Herdr".
int GetUnknownEnglishCost(absl::string_view word) {
  const int cost = static_cast<int>(word.size()) * kUnknownEnglishCostPerKey;
  for (size_t pos = 0; pos < word.size(); ++pos) {
    if (IsBeforeKanaAfterUppercase(word, pos)) {
      // Many names have one such key, like "PCIe" and "NVMe".
      const int kana_keys_after_first = static_cast<int>(word.size() - pos) - 1;
      return cost + kana_keys_after_first * kUnknownEnglishCostPerKanaKey;
    }
  }
  return cost;
}

// Words in Latin letters that the user committed, by their lowercase spellings.
using LearnedWords = absl::flat_hash_map<std::string, std::string>;

LearnedWords GetLearnedWords(const engine::Modules& modules,
                             const ConversionOptions& options) {
  LearnedWords words;
  const prediction::UserHistoryStorage& storage =
      modules.GetUserHistoryStorage();
  // Does not wait while the history is loaded or saved.
  if (!options.enable_user_history_for_conversion ||
      storage.IsSyncerInCriticalSection()) {
    return words;
  }
  storage.ForEach([&](uint64_t, const auto& entry) {
    const absl::string_view value = entry.value();
    if (!entry.removed() &&
        !modules.GetUserDictionary().IsSuppressedEntry(entry.key(), value) &&
        std::all_of(value.begin(), value.end(), absl::ascii_isalpha)) {
      // The latest one comes first.
      words.try_emplace(absl::AsciiStrToLower(value), value);
    }
    return true;
  });
  return words;
}

// Finds the English words typed in romaji. The other parts must be readable as
// Japanese.
class EnglishFinder : private WordConnector {
 public:
  EnglishFinder(const engine::Modules& modules,
                const ConversionOptions& options, absl::string_view romaji)
      : WordConnector(modules, options),
        typed_(romaji),
        lowercase_(absl::AsciiStrToLower(romaji)),
        romaji_(lowercase_),
        learned_words_(GetLearnedWords(modules, options)),
        paths_(romaji.size() + 1) {}

  // Returns the best reading, like "readmeをかく".
  std::optional<ScoredReading> Find() {
    paths_[0].cost = 0;
    ScoredReading best;
    for (size_t begin = 0; begin <= romaji_.size(); ++begin) {
      if (paths_[begin].cost < kUnreachable) {
        ExtendPath(begin, best);
      }
    }
    if (best.cost == kUnreachable) {
      return std::nullopt;
    }
    return best;
  }

 private:
  // Extends the path that ends at `begin`, which is the beginning of the input
  // or the end of an English word, with Japanese and one more English word.
  void ExtendPath(size_t begin, ScoredReading& best) {
    const uint16_t begin_id = begin == 0 ? kBosEosId : GetUnknownId();
    const std::string longest = ToReading(romaji_.substr(begin));
    const std::vector<BestCosts> longest_costs =
        GetCosts(longest, begin_id, paths_[begin].cost);
    for (size_t end = begin; end <= romaji_.size(); ++end) {
      if (HasUppercase(typed_.substr(begin, end - begin))) {
        break;
      }
      const std::string japanese =
          ToReading(romaji_.substr(begin, end - begin));
      if (HasLatinLetter(japanese)) {
        continue;
      }
      // They differ if the last key makes another character with the next key.
      const BestCosts costs =
          longest.starts_with(japanese)
              ? longest_costs[japanese.size()]
              : GetCosts(japanese, begin_id, paths_[begin].cost).back();
      if (end == romaji_.size() && begin > 0) {
        const int cost = ConnectTo(costs, kBosEosId);
        if (cost < best.cost) {
          best = {absl::StrCat(paths_[begin].reading, japanese), cost};
        }
      }
      // "github.com" is a domain name, not two words.
      if (begin > 0 && japanese == "。") {
        continue;
      }
      const int cost = ConnectTo(costs, GetUnknownId());
      const std::string reading = absl::StrCat(paths_[begin].reading, japanese);
      AddEnglishWords(end, cost, reading);
      if (end < typed_.size() && absl::ascii_isupper(typed_[end])) {
        AddUnknownWords(end, cost, reading);
        const absl::string_view rest = typed_.substr(end);
        const int rest_cost = cost + rest.size() * kUnknownEnglishCostPerKey +
                              GetTransitionCost(GetUnknownId(), kBosEosId);
        if (rest_cost < best.cost) {
          best = {absl::StrCat(reading, ToTypedReading(rest)), rest_cost};
        }
      }
    }
  }

  // A name that is not in the list, like "Herdr", can only be found by its
  // uppercase letter and the particle after it, or by the kana that the
  // composer makes after uppercase letters, as in "DNSおうとう".
  void AddUnknownWords(size_t begin, int cost, absl::string_view reading) {
    const absl::string_view typed = typed_.substr(begin);
    for (size_t size = 1; size + kMinSizeAfterUnknownWord <= typed.size() &&
                          absl::ascii_isalnum(typed[size - 1]);
         ++size) {
      const bool is_before_particle =
          size >= kMinUnknownWordSize &&
          StartsWithParticle(romaji_.substr(begin + size));
      if (!is_before_particle && !IsBeforeKanaAfterUppercase(typed, size)) {
        continue;
      }
      const absl::string_view word = romaji_.substr(begin, size);
      if (is_before_particle && !IsReadableAsJapanese(word) &&
          FindWord(word).has_value()) {
        // "GitHubnonamae" is not a name but "GitHub" and "のなまえ".
        return;
      }
      ScoredReading& path = paths_[begin + size];
      const int new_cost = cost + GetUnknownEnglishCost(typed.substr(0, size));
      if (new_cost < path.cost) {
        path = {absl::StrCat(reading, typed.substr(0, size)), new_cost};
      }
    }
  }

  void AddEnglishWords(size_t begin, int cost, absl::string_view reading) {
    // From the longest word, to find "authorization" before "author".
    for (size_t size = std::min(kMaxEnglishSize, romaji_.size() - begin);
         size >= kMinEnglishSize; --size) {
      const absl::string_view key = romaji_.substr(begin, size);
      const std::optional<EnglishWord> word = FindWord(key);
      if (!word.has_value()) {
        continue;
      }
      const bool is_readable = IsReadableAsJapanese(key);
      if (is_readable && size < romaji_.size()) {
        // The shorter words are only parts of a word to be left as Japanese.
        return;
      }
      ScoredReading& path = paths_[begin + size];
      const absl::string_view typed = typed_.substr(begin, size);
      const bool has_uppercase = HasUppercase(typed);
      const int new_cost = cost + GetEnglishCost(*word, has_uppercase);
      if (new_cost < path.cost) {
        path = {absl::StrCat(reading, has_uppercase ? typed : word->value),
                new_cost};
      }
      if (is_readable) {
        return;
      }
    }
  }

  std::optional<EnglishWord> FindWord(absl::string_view key) const {
    if (const auto it = learned_words_.find(key); it != learned_words_.end()) {
      const int extra_size = std::max<int>(key.size(), kMaxUsualLearnedSize) -
                             kMaxUsualLearnedSize;
      return EnglishWord{.value = it->second,
                         .level = kLearnedWordLevel +
                                  extra_size * kLearnedWordLevelPerExtraLetter};
    }
    return LookupEnglishWord(key);
  }

  static int GetEnglishCost(const EnglishWord& word, bool has_uppercase) {
    // Many mistyped keys look like short words, but not with uppercase letters.
    const int short_penalty =
        word.value.size() <= 3 && !has_uppercase ? kShortEnglishPenalty : 0;
    return kEnglishCost + word.level * kEnglishCostPerLevel + short_penalty;
  }

  // Returns the best costs at each position of `reading`.
  std::vector<BestCosts> GetCosts(absl::string_view reading, uint16_t begin_id,
                                  int begin_cost) const {
    std::vector<BestCosts> costs(reading.size() + 1);
    costs[0] = {{begin_id, begin_cost}};
    for (size_t pos = 0; pos < reading.size();
         pos += strings::OneCharLen(reading[pos])) {
      AddWords(pos, Lookup(reading, pos, 1), costs[pos], costs);
    }
    return costs;
  }

  int ConnectTo(const BestCosts& from, uint16_t lid) const {
    int best = kUnreachable;
    for (const auto& [rid, cost] : from) {
      best = std::min(best, cost + GetTransitionCost(rid, lid));
    }
    return best;
  }

  const absl::string_view typed_;
  const std::string lowercase_;
  const absl::string_view romaji_;  // Refers to `lowercase_`.
  const LearnedWords learned_words_;
  // The best paths that end with an English word, by the position in `romaji_`.
  std::vector<ScoredReading> paths_;
};

// Returns true if `key` was made from `romaji` typed with the default table.
bool IsTypedInRomaji(absl::string_view romaji, absl::string_view key) {
  if (romaji.size() > kMaxRomajiSize) {
    return false;
  }
  // Kana input has kana here. Spaces are typed only between Latin words.
  if (!std::all_of(romaji.begin(), romaji.end(), absl::ascii_isgraph)) {
    return false;
  }
  // The composer stops making kana after the beginning of a URL. It also does
  // after an uppercase letter, but then these symbols can be in Japanese.
  const absl::string_view symbols =
      HasUppercase(romaji) ? "-,.?!0123456789" : "";
  if (romaji == key && !std::all_of(key.begin(), key.end(), [&](char c) {
        return absl::ascii_isalpha(c) || absl::StrContains(symbols, c);
      })) {
    return false;
  }
  return ToTypedReading(romaji) == key;
}

// The composer keeps the keys in Latin letters after a single uppercase letter,
// as in "Meetingdesu". Returns the reading, like "Meetingです", if some of them
// are Japanese.
std::optional<std::string> FindJapaneseAfterUppercase(
    const engine::Modules& modules, const ConversionOptions& options,
    absl::string_view romaji, absl::string_view key) {
  // No word in the dictionary has these symbols.
  const size_t size = romaji.find_last_not_of("?!") + 1;
  const absl::string_view symbols = romaji.substr(size);
  romaji = romaji.substr(0, size);
  key = absl::StripSuffix(key, symbols);

  std::optional<ScoredReading> english =
      EnglishFinder(modules, options, romaji).Find();
  if (!english.has_value() || english->reading == key) {
    return std::nullopt;
  }
  // "Hello," is English, although "," is read as "、".
  const std::string without_symbols = absl::StrReplaceAll(
      english->reading, {{"、", ""}, {"。", ""}, {"ー", ""}});
  if (!HasJapanese(without_symbols)) {
    return std::nullopt;
  }
  // Japanese names like "Toyota" are not "Toy" and "おた". Names do not have
  // "を".
  const std::string japanese = ToReading(absl::AsciiStrToLower(romaji));
  if (!HasLatinLetter(japanese) && !absl::StrContains(japanese, "を") &&
      ReadingScorer(modules, options, japanese).GetTypedCost() <=
          english->cost) {
    return std::nullopt;
  }
  return absl::StrCat(english->reading, symbols);
}

// Returns true if `word` can be both Japanese and English. The list of English
// words does not have words with two letters.
bool IsAmbiguousBetweenSpaces(absl::string_view word) {
  return word.size() <= 2 || word == "hon" || word == "made" || word == "sore";
}

bool IsEnglishBetweenSpaces(absl::string_view word) {
  // "kara" is in the list, but nobody means it.
  return word.empty() || absl::StrContains(word, '\'') ||
         (word != "kara" && LookupEnglishWord(word).has_value());
}

// After a word with an uppercase letter, the Space key does not convert but
// inserts a space, and the composer makes kana of the next word. Returns the
// reading, like "GitHub のほん" for "GitHub no honn", or the typed letters if
// all the words are English, like "Hello world" for "Hello をrld".
std::optional<std::string> FindJapaneseBetweenSpaces(
    const engine::Modules& modules, const ConversionOptions& options,
    absl::string_view romaji, absl::string_view key) {
  // The composer keeps the letters if the cursor has moved after the space.
  const bool has_only_typed_letters = romaji == key;
  if (romaji.size() > kMaxSpacedRomajiSize || !HasUppercase(romaji) ||
      (!has_only_typed_letters && ToTypedReading(romaji) != key)) {
    return std::nullopt;
  }
  std::vector<std::string> words;
  bool has_sure_japanese = false;
  for (const absl::string_view typed :
       absl::StrSplit(romaji, ' ', absl::SkipEmpty())) {
    absl::string_view core = typed;
    while (!core.empty() && absl::ascii_ispunct(core.front())) {
      core.remove_prefix(1);
    }
    while (!core.empty() && absl::ascii_ispunct(core.back())) {
      core.remove_suffix(1);
    }
    const bool is_ambiguous = !core.empty() && IsAmbiguousBetweenSpaces(core);
    std::string word(typed);
    if (is_ambiguous || !IsEnglishBetweenSpaces(core)) {
      const std::string reading = ToTypedReading(typed);
      if (HasUppercase(typed)) {
        const bool is_english =
            LookupEnglishWord(absl::AsciiStrToLower(core)).has_value();
        word = FindJapaneseAfterUppercase(modules, options, typed, reading)
                   .value_or(is_english ? word : reading);
      } else if (!HasLatinLetter(reading)) {
        word = reading;
      } else if (std::optional<ScoredReading> english =
                     EnglishFinder(modules, options, typed).Find();
                 english.has_value()) {
        word = std::move(english->reading);
      }
    }
    has_sure_japanese |=
        HasJapanese(word) && !(is_ambiguous && has_only_typed_letters);
    words.push_back(std::move(word));
  }
  if (!has_sure_japanese) {
    return has_only_typed_letters ? std::nullopt
                                  : std::make_optional(std::string(romaji));
  }

  std::string result;
  for (const std::string& word : words) {
    // Japanese words are not divided.
    if (!result.empty() && (absl::ascii_isascii(result.back()) ||
                            absl::ascii_isascii(word.front()))) {
      result += ' ';
    }
    result += word;
  }
  absl::StrAppend(&result, romaji.substr(romaji.find_last_not_of(' ') + 1));
  return result;
}

}  // namespace

TypingCorrector::TypingCorrector(const engine::Modules& modules)
    : modules_(modules) {}

std::optional<std::string> TypingCorrector::Correct(
    absl::string_view romaji, absl::string_view key,
    const ConversionOptions& options) const {
  if (absl::StrContains(romaji, ' ')) {
    return FindJapaneseBetweenSpaces(modules_, options, romaji, key);
  }
  if (!IsTypedInRomaji(romaji, key)) {
    return std::nullopt;
  }

  if (HasUppercase(romaji)) {
    return FindJapaneseAfterUppercase(modules_, options, romaji, key);
  }

  const bool has_latin_letter = HasLatinLetter(key);
  const ReadingScorer scorer(modules_, options, key);
  std::optional<std::string> best_reading;
  // Latin letters left in the reading are a sure sign of English or a mistake.
  int cost_to_beat =
      has_latin_letter ? kUnreachable : scorer.GetTypedCost() - kMinGain;
  if (std::optional<ScoredReading> english =
          EnglishFinder(modules_, options, romaji).Find();
      english.has_value()) {
    if (!has_latin_letter && !HasJapanese(english->reading)) {
      cost_to_beat = scorer.GetTypedCost() - kMinGainOfReadableWord;
    }
    if (english->cost < cost_to_beat) {
      cost_to_beat = english->cost;
      best_reading = std::move(english->reading);
    }
  }

  if (romaji.size() < kMinRomajiSize || HasLatinLetterBeforeDigit(key) ||
      (!has_latin_letter && strings::CharsLen(key) < kMinReadingChars)) {
    return best_reading;
  }
  // A mistyped key must also be more natural than the Latin letters.
  const int typed_cost = scorer.GetTypedCost();
  cost_to_beat = std::min(cost_to_beat, typed_cost);
  const std::map<std::string, int> corrected_readings =
      GetCorrectedReadings(romaji, key);
  for (const auto& [reading, penalty] : corrected_readings) {
    // "なりまし" costs as little as "なりました", but the user meant the latter
    // if both are possible.
    if ((reading.ends_with("まし") || reading.ends_with("でし")) &&
        corrected_readings.contains(absl::StrCat(reading, "た"))) {
      continue;
    }
    const int cost = scorer.GetCost(reading) + penalty;
    if (!has_latin_letter && typed_cost - cost <= GetMinGain(key, reading)) {
      continue;
    }
    if (cost < cost_to_beat) {
      cost_to_beat = cost;
      best_reading = reading;
    }
  }
  return best_reading;
}

}  // namespace mozc

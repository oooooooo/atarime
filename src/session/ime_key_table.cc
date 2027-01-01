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

#include "session/ime_key_table.h"

#include <optional>
#include <string>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "composer/key_event_util.h"
#include "composer/key_parser.h"
#include "protocol/commands.pb.h"

namespace mozc {
namespace keymap {
namespace {

using ::mozc::commands::KeyEvent;

// The first line is skipped when a table is loaded.
constexpr absl::string_view kHeader = "status\tkey\tcommand\n";
constexpr absl::string_view kImeOn = "IMEOn";
constexpr absl::string_view kImeOff = "IMEOff";
constexpr absl::string_view kCancelAndImeOff = "CancelAndIMEOff";

struct Rule {
  absl::string_view state;
  absl::string_view key;
  absl::string_view command;

  bool IsDirectInput() const {
    return state == "DirectInput" || state == "Direct";
  }
  bool TurnsOn() const { return IsDirectInput() && command == kImeOn; }
  bool TurnsOff() const {
    return command == kImeOff || command == kCancelAndImeOff;
  }
  bool IsImeCommand() const { return command == kImeOn || TurnsOff(); }
};

std::optional<Rule> ParseRule(absl::string_view line) {
  const std::vector<absl::string_view> fields = absl::StrSplit(
      absl::StripTrailingAsciiWhitespace(line), '\t', absl::SkipEmpty());
  if (fields.size() != 3 || fields[0].starts_with('#')) {
    return std::nullopt;
  }
  return Rule{fields[0], fields[1], fields[2]};
}

bool IsSameKey(absl::string_view key1, absl::string_view key2) {
  KeyEvent event1, event2;
  KeyInformation info1, info2;
  return KeyParser::ParseKey(key1, &event1) &&
         KeyParser::ParseKey(key2, &event2) &&
         KeyEventUtil::GetKeyInformation(event1, &info1) &&
         KeyEventUtil::GetKeyInformation(event2, &info2) && info1 == info2;
}

// Returns `table` without the rules of `key` that satisfy `should_remove`.
template <typename Predicate>
std::string RemoveRules(absl::string_view table, absl::string_view key,
                        Predicate should_remove) {
  std::string result;
  for (const absl::string_view line : absl::StrSplit(table, '\n')) {
    const std::optional<Rule> rule = ParseRule(line);
    if (line.empty() ||
        (rule && IsSameKey(rule->key, key) && should_remove(*rule))) {
      continue;
    }
    absl::StrAppend(&result, line, "\n");
  }
  return result;
}

// Keymaps differ in whether turning off the IME commits or discards the input.
absl::string_view GetImeOffCommand(absl::string_view table) {
  for (const absl::string_view line : absl::StrSplit(table, '\n')) {
    if (const std::optional<Rule> rule = ParseRule(line);
        rule && rule->TurnsOff()) {
      return rule->command;
    }
  }
  return kImeOff;
}

}  // namespace

std::vector<ImeKey> GetImeKeys(absl::string_view table) {
  std::vector<ImeKey> keys;
  for (const absl::string_view line : absl::StrSplit(table, '\n')) {
    const std::optional<Rule> rule = ParseRule(line);
    if (!rule || !(rule->TurnsOn() || rule->TurnsOff()) ||
        !IsConfigurableImeKey(rule->key)) {
      continue;
    }
    const ImeKeyAction action =
        rule->TurnsOn() ? ImeKeyAction::kTurnOn : ImeKeyAction::kTurnOff;
    const auto it = absl::c_find_if(keys, [&](const ImeKey& ime_key) {
      return IsSameKey(ime_key.key, rule->key);
    });
    if (it == keys.end()) {
      keys.push_back({std::string(rule->key), action});
    } else if (it->action != action) {
      it->action = ImeKeyAction::kToggle;
    }
  }
  absl::c_sort(keys,
               [](const ImeKey& a, const ImeKey& b) { return a.key < b.key; });
  return keys;
}

std::string SetImeKey(absl::string_view table, absl::string_view key,
                      ImeKeyAction action) {
  std::string result =
      RemoveRules(table, key, [](const Rule&) { return true; });
  if (result.empty()) {
    result = kHeader;
  }
  if (action != ImeKeyAction::kTurnOff) {
    absl::StrAppend(&result, "DirectInput\t", key, "\t", kImeOn, "\n");
  }
  // The key must not reach the application while the IME is on, so a key that
  // only turns the IME on needs a command there, too.
  const absl::string_view command =
      action == ImeKeyAction::kTurnOn ? kImeOn : GetImeOffCommand(table);
  for (const absl::string_view state :
       {"Precomposition", "Composition", "Conversion"}) {
    absl::StrAppend(&result, state, "\t", key, "\t", command, "\n");
  }
  return result;
}

std::string RemoveImeKey(absl::string_view table, absl::string_view key) {
  return RemoveRules(table, key,
                     [](const Rule& rule) { return rule.IsImeCommand(); });
}

bool HasOtherCommand(absl::string_view table, absl::string_view key) {
  return absl::c_any_of(
      absl::StrSplit(table, '\n'), [&](absl::string_view line) {
        const std::optional<Rule> rule = ParseRule(line);
        return rule && !rule->IsImeCommand() && IsSameKey(rule->key, key);
      });
}

bool IsConfigurableImeKey(absl::string_view key) {
  KeyEvent event;
  if (!KeyParser::ParseKey(key, &event)) {
    return false;
  }
  // Atarime itself sends ON and OFF, and Windows sends Kanji as
  // Hankaku/Zenkaku.
  return event.special_key() != KeyEvent::ON &&
         event.special_key() != KeyEvent::OFF &&
         event.special_key() != KeyEvent::KANJI;
}

}  // namespace keymap
}  // namespace mozc

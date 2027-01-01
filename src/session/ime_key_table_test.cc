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

#include <memory>
#include <sstream>
#include <string>

#include "base/config_file_stream.h"
#include "protocol/config.pb.h"
#include "session/keymap.h"
#include "testing/gmock.h"
#include "testing/gunit.h"

namespace mozc {
namespace keymap {
namespace {

using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::IsEmpty;

constexpr char kHeader[] = "status\tkey\tcommand\n";

std::string LoadKeyMap(config::Config::SessionKeymap keymap) {
  std::unique_ptr<std::istream> stream(
      ConfigFileStream::LegacyOpen(KeyMapManager::GetKeyMapFileName(keymap)));
  std::stringstream buffer;
  buffer << stream->rdbuf();
  return buffer.str();
}

TEST(ImeKeyTableTest, ListsKeysThatTurnImeOnOrOff) {
  const std::string table = std::string(kHeader) +
                            "DirectInput\tCtrl Space\tIMEOn\n"
                            "Precomposition\tCtrl Space\tIMEOff\n"
                            "DirectInput\tHiragana\tIMEOn\n"
                            "Composition\tHiragana\tCompositionModeHiragana\n"
                            "DirectInput\tCtrl j\tIMEOn\n"
                            "Precomposition\tCtrl j\tIMEOn\n"
                            "Precomposition\tCtrl k\tCancelAndIMEOff\n"
                            "Conversion\tEnter\tCommit\n";
  EXPECT_THAT(GetImeKeys(table),
              ElementsAre(ImeKey{"Ctrl Space", ImeKeyAction::kToggle},
                          ImeKey{"Ctrl j", ImeKeyAction::kTurnOn},
                          ImeKey{"Ctrl k", ImeKeyAction::kTurnOff},
                          ImeKey{"Hiragana", ImeKeyAction::kTurnOn}));
  EXPECT_THAT(GetImeKeys(""), IsEmpty());
}

TEST(ImeKeyTableTest, PredefinedKeyMapsHaveCtrlWin) {
  for (const auto keymap : {config::Config::MSIME, config::Config::ATOK,
                            config::Config::KOTOERI}) {
    const auto keys = GetImeKeys(LoadKeyMap(keymap));
    EXPECT_THAT(keys,
                Contains(ImeKey{"Ctrl RightWin", ImeKeyAction::kTurnOn}));
    EXPECT_THAT(keys,
                Contains(ImeKey{"Ctrl LeftWin", ImeKeyAction::kTurnOff}));
  }
  EXPECT_THAT(GetImeKeys(LoadKeyMap(config::Config::MSIME)),
              Contains(ImeKey{"Ctrl Space", ImeKeyAction::kToggle}));
}

TEST(ImeKeyTableTest, InternalKeysAreNotListed) {
  for (const std::string key : {"ON", "OFF", "Kanji"}) {
    EXPECT_FALSE(IsConfigurableImeKey(key));
    EXPECT_THAT(GetImeKeys(kHeader + ("DirectInput\t" + key + "\tIMEOn\n")),
                IsEmpty());
  }
  EXPECT_TRUE(IsConfigurableImeKey("Ctrl Space"));
}

TEST(ImeKeyTableTest, SetsActionOfKey) {
  const std::string other = "Conversion\tEnter\tCommit\n";
  std::string table = kHeader + other;

  table = SetImeKey(table, "Ctrl j", ImeKeyAction::kToggle);
  EXPECT_THAT(GetImeKeys(table),
              ElementsAre(ImeKey{"Ctrl j", ImeKeyAction::kToggle}));
  table = SetImeKey(table, "Ctrl j", ImeKeyAction::kTurnOn);
  EXPECT_THAT(GetImeKeys(table),
              ElementsAre(ImeKey{"Ctrl j", ImeKeyAction::kTurnOn}));
  table = SetImeKey(table, "Ctrl j", ImeKeyAction::kTurnOff);
  EXPECT_THAT(GetImeKeys(table),
              ElementsAre(ImeKey{"Ctrl j", ImeKeyAction::kTurnOff}));

  EXPECT_EQ(RemoveImeKey(table, "Ctrl j"), kHeader + other);
}

// ATOK discards the input when the IME is turned off. Others commit it.
TEST(ImeKeyTableTest, KeyTurnsOffImeInTheSameWayAsOtherKeys) {
  EXPECT_THAT(SetImeKey(LoadKeyMap(config::Config::ATOK), "Ctrl j",
                        ImeKeyAction::kToggle),
              HasSubstr("Composition\tCtrl j\tCancelAndIMEOff\n"));
  EXPECT_THAT(SetImeKey(LoadKeyMap(config::Config::MSIME), "Ctrl j",
                        ImeKeyAction::kToggle),
              HasSubstr("Composition\tCtrl j\tIMEOff\n"));
}

TEST(ImeKeyTableTest, SetsKeyInEmptyTable) {
  // The first line of a table is skipped when the table is loaded.
  const std::string table = SetImeKey("", "Ctrl j", ImeKeyAction::kTurnOn);
  EXPECT_TRUE(table.starts_with(kHeader)) << table;
}

TEST(ImeKeyTableTest, SetReplacesEverythingTheKeyDid) {
  const std::string table =
      std::string(kHeader) + "Composition\tCtrl j\tCommit\n";
  EXPECT_TRUE(HasOtherCommand(table, "Ctrl j"));
  EXPECT_FALSE(HasOtherCommand(table, "Ctrl k"));

  const std::string replaced =
      SetImeKey(table, "Ctrl j", ImeKeyAction::kToggle);
  EXPECT_FALSE(HasOtherCommand(replaced, "Ctrl j"));
}

TEST(ImeKeyTableTest, RemoveKeepsOtherCommandsOfTheKey) {
  const std::string other = "Composition\tHiragana\tCompositionModeHiragana\n";
  EXPECT_EQ(RemoveImeKey(
                kHeader + other + "DirectInput\tHiragana\tIMEOn\n", "Hiragana"),
            kHeader + other);
}

TEST(ImeKeyTableTest, SameKeyCanBeWrittenInAnotherWay) {
  const std::string table =
      std::string(kHeader) + "DirectInput\tctrl SPACE\tIMEOn\r\n";
  EXPECT_EQ(RemoveImeKey(table, "Ctrl Space"), kHeader);
}

}  // namespace
}  // namespace keymap
}  // namespace mozc

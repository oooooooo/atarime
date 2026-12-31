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

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/log/check.h"
#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "data_manager/testing/test_data_manager.h"
#include "dictionary/dictionary_interface.h"
#include "dictionary/dictionary_mock.h"
#include "dictionary/dictionary_token.h"
#include "engine/modules.h"
#include "request/options.h"
#include "testing/gmock.h"
#include "testing/gunit.h"

namespace mozc {
namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::StrEq;

class TypingCorrectorTest : public ::testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<engine::Modules>> modules =
        engine::Modules::Create(std::make_unique<testing::TestDataManager>());
    CHECK_OK(modules);
    modules_ = *std::move(modules);
    corrector_ = std::make_unique<TypingCorrector>(*modules_);
  }

  std::optional<std::string> Correct(absl::string_view romaji,
                                     absl::string_view key) const {
    return corrector_->Correct(romaji, key, ConversionOptions());
  }

 private:
  std::unique_ptr<engine::Modules> modules_;
  std::unique_ptr<TypingCorrector> corrector_;
};

TEST_F(TypingCorrectorTest, FixesOneMistypedKey) {
  // Latin letters are left in the reading.
  EXPECT_EQ(Correct("arigtaou", "ありgたおう"), "ありがとう");   // swapped
  EXPECT_EQ(Correct("arigstou", "ありgsとう"), "ありがとう");    // next key
  EXPECT_EQ(Correct("arigtou", "ありgとう"), "ありがとう");      // missing
  EXPECT_EQ(Correct("arigfatou", "ありgふぁとう"), "ありがとう");  // extra
  // Every key became kana.
  EXPECT_EQ(Correct("arigaotu", "ありがおつ"), "ありがとう");
}

TEST_F(TypingCorrectorTest, FixesOneWordInSentence) {
  EXPECT_EQ(Correct("watashinonamaehaarigtaoudesu",
                    "わたしのなまえはありgたおうです"),
            "わたしのなまえはありがとうです");
}

TEST_F(TypingCorrectorTest, KeepsCorrectInput) {
  EXPECT_EQ(Correct("arigatou", "ありがとう"), std::nullopt);
  EXPECT_EQ(Correct("watashinonamae", "わたしのなまえ"), std::nullopt);
}

TEST_F(TypingCorrectorTest, KeepsShortInput) {
  EXPECT_EQ(Correct("", ""), std::nullopt);
  EXPECT_EQ(Correct("k", "k"), std::nullopt);
  EXPECT_EQ(Correct("pc", "pc"), std::nullopt);
  // "きょり" is 3 characters, too short to tell a mistake from a rare word.
  EXPECT_EQ(Correct("kyori", "きょり"), std::nullopt);
}

TEST_F(TypingCorrectorTest, KeepsUppercaseInput) {
  EXPECT_EQ(Correct("ARIGTAOU", "ARIGTAOU"), std::nullopt);
  EXPECT_EQ(Correct("Arigtaou", "Aりgたおう"), std::nullopt);
}

TEST_F(TypingCorrectorTest, KeepsReadingNotMadeFromRomaji) {
  // The composition was edited, or typed with another table.
  EXPECT_EQ(Correct("arigtaou", "ありがおう"), std::nullopt);
  EXPECT_EQ(Correct("しんだいしゃ", "しんだいしゃ"), std::nullopt);
}

TEST_F(TypingCorrectorTest, KeepsTooLongInput) {
  std::string romaji = "arigtaou";
  std::string key = "ありgたおう";
  for (int i = 0; i < 20; ++i) {
    romaji += "desu";
    key += "です";
  }
  EXPECT_EQ(Correct(romaji, key), std::nullopt);
}

TEST(TypingCorrectorUserDictionaryTest, UsesWordsAllowedByOptions) {
  // The typed reading is a word in the user dictionary.
  constexpr absl::string_view kKey = "ありがおつ";
  auto user_dictionary = std::make_unique<dictionary::MockUserDictionary>();
  EXPECT_CALL(*user_dictionary, LookupPrefix(_, _)).Times(AnyNumber());
  EXPECT_CALL(*user_dictionary, LookupPrefix(StrEq(kKey), _))
      .WillRepeatedly([&](absl::string_view key,
                          dictionary::DictionaryInterface::Callback* callback) {
        callback->OnToken(
            kKey, kKey,
            dictionary::Token(std::string(kKey), "蟻顔津",
                              dictionary::MockUserDictionary::kDefaultCost,
                              dictionary::MockUserDictionary::kDefaultPosId,
                              dictionary::MockUserDictionary::kDefaultPosId,
                              dictionary::Token::USER_DICTIONARY));
      });
  absl::StatusOr<std::unique_ptr<engine::Modules>> modules =
      engine::ModulesPresetBuilder()
          .PresetUserDictionary(std::move(user_dictionary))
          .Build(std::make_unique<testing::TestDataManager>());
  CHECK_OK(modules);
  const TypingCorrector corrector(**modules);

  EXPECT_EQ(corrector.Correct("arigaotu", kKey, {}), std::nullopt);
  // The user dictionary is not used in incognito mode.
  EXPECT_EQ(corrector.Correct("arigaotu", kKey, {.incognito_mode = true}),
            "ありがとう");
}

}  // namespace
}  // namespace mozc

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
#include "data_manager/data_manager.h"
#include "data_manager/oss/oss_data_manager.h"
#include "data_manager/testing/test_data_manager.h"
#include "dictionary/dictionary_interface.h"
#include "dictionary/dictionary_mock.h"
#include "dictionary/dictionary_token.h"
#include "engine/modules.h"
#include "prediction/user_history_storage.h"
#include "request/options.h"
#include "testing/gmock.h"
#include "testing/gunit.h"
#include "testing/mozctest.h"

namespace mozc {
namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::HasSubstr;
using ::testing::Not;
using ::testing::Optional;
using ::testing::Return;
using ::testing::StrEq;

// Learned words are saved when a test ends. With the same user profile, the
// next test could load them.
class TypingCorrectorTest : public testing::TestWithTempUserProfile {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<engine::Modules>> modules =
        engine::Modules::Create(CreateDataManager());
    CHECK_OK(modules);
    modules_ = *std::move(modules);
    corrector_ = std::make_unique<TypingCorrector>(*modules_);
  }

  virtual std::unique_ptr<const DataManager> CreateDataManager() const {
    return std::make_unique<testing::TestDataManager>();
  }

  std::optional<std::string> Correct(absl::string_view romaji,
                                     absl::string_view key) const {
    return corrector_->Correct(romaji, key, ConversionOptions());
  }

  // Commits `value` for `key`, like F10 and Enter.
  void Learn(absl::string_view key, absl::string_view value,
             bool removed = false) {
    prediction::UserHistoryStorage::Entry entry;
    entry.set_key(key);
    entry.set_value(value);
    entry.set_suggestion_freq(1);
    entry.set_removed(removed);
    // The end of loading would clear the entry.
    modules_->GetUserHistoryStorage().Wait();
    modules_->GetUserHistoryStorage().Insert(std::move(entry));
  }

 protected:
  std::unique_ptr<engine::Modules> modules_;
  std::unique_ptr<TypingCorrector> corrector_;
};

TEST_F(TypingCorrectorTest, FixesOneMistypedKey) {
  // Latin letters are left in the reading.
  EXPECT_EQ(Correct("arigtaou", "ありgたおう"), "ありがとう");     // swapped
  EXPECT_EQ(Correct("arigstou", "ありgsとう"), "ありがとう");      // next key
  EXPECT_EQ(Correct("arigtou", "ありgとう"), "ありがとう");        // missing
  EXPECT_EQ(Correct("arigfatou", "ありgふぁとう"), "ありがとう");  // extra
  // Every key became kana.
  EXPECT_EQ(Correct("arigaotu", "ありがおつ"), "ありがとう");
}

// "まし" without the last key is as natural as "ました", but nobody ends a
// sentence with it.
TEST_F(TypingCorrectorTest, DoesNotLeaveUnfinishedEnding) {
  EXPECT_EQ(Correct("narimasia", "なりましあ"), "なりました");
  EXPECT_EQ(Correct("dekimasia", "できましあ"), "できました");
  // A word that ends with the same kana.
  EXPECT_EQ(Correct("yokohamsai", "よこはmさい"), "よこはまし");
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
  // "きょり" is 3 characters, too short to tell a mistake from a rare word.
  EXPECT_EQ(Correct("kyori", "きょり"), std::nullopt);
}

TEST_F(TypingCorrectorTest, FindsEnglishWords) {
  EXPECT_EQ(Correct("readmewokaku", "れあdめをかく"), "readmeをかく");
  EXPECT_EQ(Correct("kyouhameetingdesu", "きょうはめえちんgです"),
            "きょうはmeetingです");
  // Two words, written with uppercase letters.
  EXPECT_EQ(Correct("githubnipushsuru", "ぎてゅbにぷshする"),
            "GitHubにpushする");
  // Without Japanese.
  EXPECT_EQ(Correct("github", "ぎてゅb"), "GitHub");
  EXPECT_EQ(Correct("pc", "pc"), "PC");
  // "ん" before the word is typed with one "n".
  EXPECT_EQ(Correct("nihonchromewo", "にほんchろめを"), "にほんChromeを");
}

TEST_F(TypingCorrectorTest, FindsEnglishWordsBeforeKeysOfOneKana) {
  // "lw" waits for "lwa", so "o" after it is not read as "を" while typing.
  EXPECT_EQ(Correct("urlwokaku", "うrlwおかく"), "URLをかく");
  EXPECT_EQ(Correct("branchwokaku", "bらんchをかく"), "branchをかく");
}

TEST_F(TypingCorrectorTest, FindsEnglishWordsKeptWhileTyping) {
  // The composer keeps "chrome" at the beginning in Latin letters.
  EXPECT_EQ(Correct("chrome", "chrome"), "Chrome");
  EXPECT_EQ(Correct("chromewokaku", "chromeをかく"), "Chromeをかく");
}

TEST_F(TypingCorrectorTest, KeepsSymbolsBetweenDigits) {
  EXPECT_EQ(Correct("3.14arigtaou", "3.14ありgたおう"), "3.14ありがとう");
  EXPECT_EQ(Correct("1,000-2,000nomeeting", "1,000-2,000のめえちんg"),
            "1,000-2,000のmeeting");
}

TEST_F(TypingCorrectorTest, KeepsRangesOfNumbers) {
  EXPECT_EQ(Correct("20-30ninn", "20-30にん"), std::nullopt);
}

TEST_F(TypingCorrectorTest, KeepsLettersBeforeDigits) {
  EXPECT_EQ(Correct("mp3wokaku", "mp3をかく"), std::nullopt);
  EXPECT_EQ(Correct("v1.2.3wokaku", "v1.2.3をかく"), std::nullopt);
}

TEST_F(TypingCorrectorTest, DoesNotSplitLongerEnglishWords) {
  // "tax" and "author" are words, too.
  EXPECT_EQ(Correct("taxidekaku", "たぃでかく"), "taxiでかく");
  EXPECT_THAT(Correct("authorizationwokaku", "あうてょりざちおんをかく"),
              Not(Optional(HasSubstr("author"))));
}

TEST_F(TypingCorrectorTest, KeepsDomainNames) {
  EXPECT_EQ(Correct("github.com", "ぎてゅb.こm"), std::nullopt);
  EXPECT_EQ(Correct("arigatou@gmail.com", "ありがとう@gまいl.こm"),
            std::nullopt);
}

TEST_F(TypingCorrectorTest, KeepsUrls) {
  EXPECT_EQ(Correct("http://github.com", "http://github.com"), std::nullopt);
  EXPECT_EQ(Correct("www.google.com", "www.google.com"), std::nullopt);
}

TEST_F(TypingCorrectorTest, FindsEnglishWordsReadAsSmallKana) {
  EXPECT_EQ(Correct("hello", "へっぉ"), "hello");
  EXPECT_EQ(Correct("linuxnokoma-ndo", "ぃぬんおこまーんど"),
            "Linuxのこまーんど");
  // Latin letters are left in "commit" alone, but not in the sentence.
  EXPECT_EQ(Correct("commitsitekudasai", "こっみつぃてください"),
            "commitしてください");
}

TEST_F(TypingCorrectorTest, PrefersMistypedJapaneseToUnnaturalEnglish) {
  // "rig" and "rem" are English words.
  EXPECT_EQ(Correct("arigtaou", "ありgたおう"), "ありがとう");
  EXPECT_EQ(Correct("wasuremsita", "わすれmした"), "わすれました");
}

TEST_F(TypingCorrectorTest, KeepsEnglishWordsReadableAsRomaji) {
  // "make" and "home" can be "まけ" and "ほめ", so only F10 makes them English.
  EXPECT_EQ(Correct("homeru", "ほめる"), std::nullopt);
  EXPECT_EQ(Correct("makewogithubni", "まけをぎてゅbに"), "まけをGitHubに");
}

TEST_F(TypingCorrectorTest, FindsWholeEnglishWordUnnaturalAsJapanese) {
  EXPECT_EQ(Correct("issue", "いっすえ"), "issue");
  EXPECT_EQ(Correct("page", "ぱげ"), "page");
  EXPECT_EQ(Correct("data", "だた"), "data");
  EXPECT_EQ(Correct("menu", "めぬ"), "menu");
  EXPECT_EQ(Correct("message", "めっさげ"), "message");
  for (const auto& [romaji, key] :
       std::vector<std::pair<std::string, std::string>>{{"sake", "さけ"},
                                                        {"sore", "それ"},
                                                        {"made", "まで"},
                                                        {"node", "ので"},
                                                        {"some", "そめ"}}) {
    EXPECT_EQ(Correct(romaji, key), std::nullopt) << romaji;
  }
}

TEST_F(TypingCorrectorTest, FindsWordsInHistory) {
  EXPECT_NE(Correct("herdrwotukau", "へrdrをつかう"), "herdrをつかう");
  Learn("へrdr", "herdr");
  EXPECT_EQ(Correct("herdrwotukau", "へrdrをつかう"), "herdrをつかう");
  // Also in a sentence that was once committed in Latin letters.
  Learn("へrdrをひらく", "herdrwohiraku");
  EXPECT_EQ(Correct("herdrwohiraku", "へrdrをひらく"), "herdrをひらく");
  // The learned letter case is preferred to the one in the list.
  Learn("ぎてゅb", "GITHUB");
  EXPECT_EQ(Correct("githubwotukau", "ぎてゅbをつかう"), "GITHUBをつかう");
}

TEST_F(TypingCorrectorTest, DoesNotUseUnavailableHistory) {
  Learn("へrdr", "herdr", /*removed=*/true);
  EXPECT_NE(Correct("herdrwotukau", "へrdrをつかう"), "herdrをつかう");

  Learn("へrdr", "herdr");
  EXPECT_NE(corrector_->Correct("herdrwotukau", "へrdrをつかう",
                                {.enable_user_history_for_conversion = false}),
            "herdrをつかう");
}

TEST_F(TypingCorrectorTest, FindsWordsBeginningWithUppercase) {
  // The composer keeps the keys after an uppercase letter in Latin letters.
  EXPECT_EQ(Correct("kyouhaMeetingdesu", "きょうはMeetingdesu"),
            "きょうはMeetingです");
  EXPECT_EQ(Correct("Githubwokaku", "Githubwokaku"), "Githubをかく");
  EXPECT_EQ(Correct("iPhonewokaku", "いPhonewokaku"), "iPhoneをかく");
  EXPECT_EQ(Correct("Macdesu", "Macdesu"), "Macです");
  // Unnatural as Japanese, although all keys can be kana.
  EXPECT_EQ(Correct("Commitwokaku", "Commitwokaku"), "Commitをかく");
  EXPECT_EQ(Correct("Githubwohiraku,hiraku.", "Githubwohiraku,hiraku."),
            "Githubをひらく、ひらく。");
}

TEST_F(TypingCorrectorTest, FindsJapaneseWithNumbersAfterUppercase) {
  EXPECT_EQ(Correct("Github1wokaku", "Github1wokaku"), "Github1をかく");
  EXPECT_EQ(Correct("Githubdesu?", "Githubdesu?"), "Githubです?");
  EXPECT_EQ(Correct("Github2027", "Github2027"), std::nullopt);
  EXPECT_EQ(Correct("Hello!", "Hello!"), std::nullopt);
  EXPECT_EQ(Correct("Github.com/a?b=1", "Github.com/a?b=1"), std::nullopt);
}

TEST_F(TypingCorrectorTest, FindsJapaneseAfterUnknownUppercaseWords) {
  EXPECT_EQ(Correct("Herdrwokaku", "Herdrwokaku"), "Herdrをかく");
  EXPECT_EQ(Correct("Atarimewokaku", "Atarimewokaku"), "Atarimeをかく");
  EXPECT_EQ(Correct("Herdr11wokaku", "Herdr11wokaku"), "Herdr11をかく");
  EXPECT_EQ(Correct("kyouhaHerdrwokaku", "きょうはHerdrwokaku"),
            "きょうはHerdrをかく");
  // "Toyota" is in the list but is also readable as Japanese.
  EXPECT_EQ(Correct("Toyotawokaku", "Toyotawokaku"), "Toyotaをかく");
  EXPECT_EQ(Correct("Rustdekaku", "Rustdekaku"), "Rustでかく");
  // "no" and "de" are parts of the names.
  EXPECT_EQ(Correct("Pomerano", "Pomerano"), std::nullopt);
  EXPECT_EQ(Correct("Verdenobit", "Verdenobit"), std::nullopt);
}

TEST_F(TypingCorrectorTest, KeepsJapaneseAfterUppercaseWords) {
  // The composer makes kana again after two or more uppercase letters.
  EXPECT_EQ(Correct("kyouhaPDFdesu", "きょうはPDFです"), std::nullopt);
  EXPECT_EQ(Correct("kyouhaKSDwokaku", "きょうはKSDをかく"), std::nullopt);
  EXPECT_EQ(Correct("githubnoKSDwokaku", "ぎてゅbのKSDをかく"),
            "GitHubのKSDをかく");
}

TEST_F(TypingCorrectorTest, KeepsWordsBeginningWithUppercase) {
  // Without Japanese.
  EXPECT_EQ(Correct("Meeting", "Meeting"), std::nullopt);
  EXPECT_EQ(Correct("Hellogithub", "Hellogithub"), std::nullopt);
  EXPECT_EQ(Correct("Hello,", "Hello,"), std::nullopt);
  EXPECT_EQ(Correct("Hello,Github.", "Hello,Github."), std::nullopt);
  EXPECT_EQ(Correct("Hello World", "Hello World"), std::nullopt);
  // "Toy", "Tan" and "Graf" are words, too.
  EXPECT_EQ(Correct("Toyota", "Toyota"), std::nullopt);
  EXPECT_EQ(Correct("Tanaka", "Tanaka"), std::nullopt);
  EXPECT_EQ(Correct("Grafana", "Grafana"), std::nullopt);
  EXPECT_EQ(Correct("Github.com", "Github.com"), std::nullopt);
  EXPECT_EQ(Correct("Http://github.com", "Http://github.com"), std::nullopt);
}

TEST_F(TypingCorrectorTest, FindsJapaneseBetweenSpaces) {
  const auto correct = [&](absl::string_view romaji) {
    return Correct(romaji, romaji);
  };
  EXPECT_EQ(correct("GitHub noso-suko-dodesu."), "GitHub のそーすこーどです。");
  EXPECT_EQ(correct("PDF wo hiraku"), "PDF をひらく");
  EXPECT_EQ(correct("Google docs ni kaku"), "Google docs にかく");
  EXPECT_EQ(correct("GitHub to PDF wokaku"), "GitHub と PDF をかく");
  EXPECT_EQ(correct("GitHub kara PDF made"), "GitHub から PDF まで");
  EXPECT_EQ(correct("GitHub no hon to sore wo hiraku"),
            "GitHub のほんとそれをひらく");
  EXPECT_EQ(correct("GitHub - PDF wokaku?"), "GitHub - PDF をかく?");
  EXPECT_EQ(correct("GitHub nobranchwohiraku"), "GitHub のbranchをひらく");
}

TEST_F(TypingCorrectorTest, UsesKanaAfterSpace) {
  // The composer makes kana after the space that follows an uppercase word.
  EXPECT_EQ(Correct("GitHub nosettei", "GitHub のせってい"),
            "GitHub のせってい");
  EXPECT_EQ(Correct("GitHub nobranch", "GitHub のbらんch"), "GitHub のbranch");
  EXPECT_EQ(Correct("GitHub no", "GitHub の"), "GitHub の");
  EXPECT_EQ(Correct("GitHub branch", "GitHub bらんch"), "GitHub branch");
  EXPECT_EQ(Correct("Hello world", "Hello をrld"), "Hello world");
  EXPECT_EQ(Correct("iPhone wokaku", "いPhone をかく"), "iPhone をかく");
}

TEST_F(TypingCorrectorTest, KeepsEnglishSentences) {
  for (const absl::string_view text :
       {"Hello, World", "Go to the page", "I have a pen", "GitHub no",
        "I made it", "What is your name?", "Go (see page)",
        "I think they're here", "Wait ... what", "Toyota Corolla",
        "Thank you so much"}) {
    EXPECT_EQ(Correct(text, text), std::nullopt) << text;
  }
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

// The small dictionary for tests does not have the words that were preferred to
// the typed ones.
class TypingCorrectorOssDictionaryTest : public TypingCorrectorTest {
 protected:
  std::unique_ptr<const DataManager> CreateDataManager() const override {
    return std::make_unique<oss::OssDataManager>();
  }
};

TEST_F(TypingCorrectorOssDictionaryTest, KeepsWordsBeforeNumbers) {
  EXPECT_EQ(Correct("yaku20ninn", "やく20にん"), std::nullopt);
  EXPECT_EQ(Correct("kakaku100enn", "かかく100えん"), std::nullopt);
  EXPECT_EQ(Correct("gaikeigayaku20senntime-toruni",
                    "がいけいがやく20せんちめーとるに"),
            std::nullopt);
}

TEST_F(TypingCorrectorOssDictionaryTest, KeepsRangesOfNumbers) {
  // Not "2030にん", which is more natural.
  EXPECT_EQ(Correct("20-30ninn", "20-30にん"), std::nullopt);
}

TEST_F(TypingCorrectorOssDictionaryTest, KeepsShortInputOfRareWords) {
  EXPECT_EQ(Correct("iryuuwo", "いりゅうを"), std::nullopt);  // not 理由
  EXPECT_EQ(Correct("kasitagimuni", "かしたぎむに"),
            std::nullopt);  // not ました
  EXPECT_EQ(Correct("otunikasita", "おつにかした"),
            std::nullopt);  // not とうに
}

TEST_F(TypingCorrectorOssDictionaryTest, KeepsJapaneseAfterUppercaseWords) {
  // The composer makes kana again after two or more uppercase letters.
  EXPECT_EQ(
      Correct("DNSoutounokaihennniyori,", "DNSおうとうのかいへんにより、"),
      std::nullopt);
  EXPECT_EQ(Correct("AIeigonohonnyaku", "AIえいごのほんやく"), std::nullopt);
  // "QZ" is not in the list of English words.
  EXPECT_EQ(Correct("QZoutounokaihennniyori,", "QZおうとうのかいへんにより、"),
            std::nullopt);
}

TEST_F(TypingCorrectorOssDictionaryTest, FindsNamesWithManyUppercaseLetters) {
  EXPECT_EQ(Correct("DNSewokaku", "DNSえをかく"), "DNSeをかく");
  EXPECT_EQ(Correct("PCIewokaku", "PCIえをかく"), "PCIeをかく");
  EXPECT_EQ(Correct("NVMewokau", "NVMえをかう"), "NVMeをかう");
  EXPECT_EQ(Correct("VSCodewokaku", "VSCおでをかく"), "VSCodeをかく");
}

class TypingCorrectorUserDictionaryTest
    : public testing::TestWithTempUserProfile {};

TEST_F(TypingCorrectorUserDictionaryTest, DoesNotUseSuppressedHistory) {
  auto user_dictionary = std::make_unique<dictionary::MockUserDictionary>();
  EXPECT_CALL(*user_dictionary, LookupPrefix(_, _)).Times(AnyNumber());
  EXPECT_CALL(*user_dictionary, IsSuppressedEntry(_, _))
      .WillRepeatedly(Return(false));
  EXPECT_CALL(*user_dictionary,
              IsSuppressedEntry(StrEq("へrdr"), StrEq("herdr")))
      .WillRepeatedly(Return(true));
  absl::StatusOr<std::unique_ptr<engine::Modules>> modules =
      engine::ModulesPresetBuilder()
          .PresetUserDictionary(std::move(user_dictionary))
          .Build(std::make_unique<testing::TestDataManager>());
  CHECK_OK(modules);
  prediction::UserHistoryStorage::Entry entry;
  entry.set_key("へrdr");
  entry.set_value("herdr");
  (*modules)->GetUserHistoryStorage().Wait();
  (*modules)->GetUserHistoryStorage().Insert(std::move(entry));
  const TypingCorrector corrector(**modules);

  EXPECT_NE(corrector.Correct("herdrwotukau", "へrdrをつかう", {}),
            "herdrをつかう");
}

TEST_F(TypingCorrectorUserDictionaryTest, UsesWordsAllowedByOptions) {
  // The typed reading is a word in the user dictionary.
  constexpr absl::string_view kKey = "ありがおつ";
  auto user_dictionary = std::make_unique<dictionary::MockUserDictionary>();
  EXPECT_CALL(*user_dictionary, LookupPrefix(_, _)).Times(AnyNumber());
  EXPECT_CALL(*user_dictionary, LookupPrefix(StrEq(kKey), _))
      .WillRepeatedly([&](absl::string_view key,
                          dictionary::DictionaryInterface::Callback* callback) {
        callback->OnToken(
            kKey, kKey,
            dictionary::Token(kKey, "蟻顔津",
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

TEST_F(TypingCorrectorUserDictionaryTest, DoesNotInsertKeysInNumbers) {
  // Makes "10い0にん" more natural than "100にん", like "10位0人".
  constexpr absl::string_view kKey = "10い0にん";
  auto user_dictionary = std::make_unique<dictionary::MockUserDictionary>();
  EXPECT_CALL(*user_dictionary, LookupPrefix(_, _)).Times(AnyNumber());
  EXPECT_CALL(*user_dictionary, LookupPrefix(StrEq(kKey), _))
      .WillRepeatedly([&](absl::string_view key,
                          dictionary::DictionaryInterface::Callback* callback) {
        callback->OnToken(
            kKey, kKey,
            dictionary::Token(kKey, "10位0人",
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

  EXPECT_NE(corrector.Correct("100nin", "100にん", {}), kKey);
}

}  // namespace
}  // namespace mozc

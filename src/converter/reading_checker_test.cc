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

#include <cstddef>
#include <optional>

#include "absl/strings/string_view.h"
#include "testing/gmock.h"
#include "testing/gunit.h"

namespace mozc {
namespace {

using ::testing::ElementsAre;
using ::testing::Optional;

TEST(ReadingCheckerTest, AcceptsConversionsOfTheReading) {
  EXPECT_TRUE(CanBeReadAs("領主の家に奉公し", "りょうしゅのいえにほうこうし"));
  EXPECT_TRUE(CanBeReadAs("承る", "うけたまわる"));
  EXPECT_TRUE(CanBeReadAs("コーヒーを飲む", "こーひーをのむ"));
  EXPECT_TRUE(CanBeReadAs("人々、時々", "ひとびと、ときどき"));
  EXPECT_TRUE(CanBeReadAs("一ヶ月", "いっかげつ"));
}

TEST(ReadingCheckerTest, AcceptsNumbersAndLatinLetters) {
  EXPECT_TRUE(CanBeReadAs("３００点", "さんびゃくてん"));
  EXPECT_TRUE(CanBeReadAs("1000円", "せんえん"));
  EXPECT_TRUE(CanBeReadAs("2回", "２かい"));
  EXPECT_TRUE(CanBeReadAs("WOWOWが", "わうわうが"));
}

TEST(ReadingCheckerTest, IgnoresWidthOfSymbols) {
  EXPECT_TRUE(CanBeReadAs("（制作局)", "(せいさくきょく）"));
}

TEST(ReadingCheckerTest, RejectsMissingText) {
  EXPECT_FALSE(CanBeReadAs("増幅しており",
                           "ぞうふくしてかつようできるようにきょうかしており"));
  EXPECT_FALSE(CanBeReadAs("領主の家に", "りょうしゅのいえにほうこうし"));
  EXPECT_FALSE(CanBeReadAs("", "りょうしゅ"));
}

TEST(ReadingCheckerTest, RejectsAddedText) {
  EXPECT_FALSE(CanBeReadAs("（）））））", "（せいさくきょく"));
  EXPECT_FALSE(CanBeReadAs("迎えして迎え", "むかえ"));
  EXPECT_FALSE(CanBeReadAs("領主です", "りょうしゅ"));
}

TEST(ReadingCheckerTest, RejectsOtherKana) {
  EXPECT_FALSE(CanBeReadAs("家は", "いえに"));
}

bool IsKnownWord(size_t index, absl::string_view part) {
  return (index == 0 && part == "東京都") || (index == 1 && part == "知事");
}

bool IsNeverKnown(size_t index, absl::string_view part) { return false; }

TEST(SplitByReadingsTest, SplitsAtKana) {
  EXPECT_THAT(
      SplitByReadings("領主の家に奉公し",
                      {"りょうしゅの", "いえに", "ほうこうし"}, IsNeverKnown),
      Optional(ElementsAre("領主の", "家に", "奉公し")));
}

TEST(SplitByReadingsTest, PrefersKnownWords) {
  EXPECT_THAT(
      SplitByReadings("東京都知事", {"とうきょうと", "ちじ"}, IsKnownWord),
      Optional(ElementsAre("東京都", "知事")));
}

TEST(SplitByReadingsTest, DoesNotGuess) {
  EXPECT_EQ(SplitByReadings("東京都知事", {"とうきょうと", "ちじ"},
                            IsNeverKnown),
            std::nullopt);
}

TEST(SplitByReadingsTest, DoesNotSplitKanji) {
  EXPECT_EQ(SplitByReadings("侍", {"さむ", "らい"}, IsNeverKnown),
            std::nullopt);
}

}  // namespace
}  // namespace mozc

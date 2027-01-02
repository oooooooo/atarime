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

#include "converter/neural_converter.h"

#include <optional>
#include <string>

#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "base/file_util.h"
#include "testing/gunit.h"
#include "testing/mozctest.h"

namespace mozc {
namespace {

// Long enough for busy computers.
constexpr absl::Duration kTimeout = absl::Seconds(20);

std::string GetDirectory() {
  return std::string(FileUtil::Dirname(testing::GetSourceFileOrDie(
      {"data", "neural_conversion", "zenz-v3.2-small.gguf"})));
}

// This has to be the first test, because llama.cpp prepares itself only once in
// a process.
TEST(NeuralConverterTest, LoadsInShortTime) {
  const absl::Time start = absl::Now();
  const NeuralConverter converter(GetDirectory(), kTimeout);
  converter.Wait();
  EXPECT_LT(absl::Now() - start, absl::Seconds(5));
}

TEST(NeuralConverterTest, ConvertsSentence) {
  const NeuralConverter converter(GetDirectory(), kTimeout);
  converter.Wait();
  EXPECT_EQ(converter.Convert("りょうしゅのいえにほうこうし", "", ""),
            "領主の家に奉公し");
  // The conversion before does not matter.
  EXPECT_EQ(converter.Convert("じしんがなかったためきょひしていた", "", ""),
            "自信がなかったため拒否していた");
}

TEST(NeuralConverterTest, UsesPrecedingText) {
  const NeuralConverter converter(GetDirectory(), kTimeout);
  converter.Wait();
  EXPECT_EQ(converter.Convert("たいけいのはいゆうがえんじる", "大柄な", ""),
            "体型の俳優が演じる");
}

TEST(NeuralConverterTest, UsesFollowingText) {
  const NeuralConverter converter(GetDirectory(), kTimeout);
  converter.Wait();
  EXPECT_EQ(converter.Convert("こうか", "", "な腕時計を買った"), "高価");
  // Only the line of the cursor matters.
  EXPECT_EQ(converter.Convert("こうか", "", "\r\nな腕時計を買った"),
            converter.Convert("こうか", "", ""));
}

TEST(NeuralConverterTest, IgnoresTagsOfPromptInText) {
  // Some fonts have icons at the code points of the tags.
  const NeuralConverter converter(GetDirectory(), kTimeout);
  converter.Wait();
  EXPECT_EQ(converter.Convert("たいけいのはいゆうがえんじる",
                              "\uEE01\uEE00大柄な", ""),
            "体型の俳優が演じる");
}

TEST(NeuralConverterTest, GivesUpAfterTimeout) {
  const NeuralConverter converter(GetDirectory(), absl::ZeroDuration());
  converter.Wait();
  EXPECT_EQ(converter.Convert("りょうしゅのいえ", "", ""), std::nullopt);
}

TEST(NeuralConverterTest, DoesNotConvertTooLongReading) {
  const NeuralConverter converter(GetDirectory(), kTimeout);
  converter.Wait();
  std::string reading;
  for (int i = 0; i < 1000; ++i) {
    reading += "あい";
  }
  EXPECT_EQ(converter.Convert(reading, "", ""), std::nullopt);
}

TEST(NeuralConverterTest, DoesNotConvertWithoutFiles) {
  const NeuralConverter converter("/not/found", kTimeout);
  converter.Wait();
  EXPECT_EQ(converter.Convert("りょうしゅのいえ", "", ""), std::nullopt);
}

}  // namespace
}  // namespace mozc

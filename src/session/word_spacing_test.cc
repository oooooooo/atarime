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

#include "protocol/commands.pb.h"
#include "testing/gunit.h"

namespace mozc {
namespace session {
namespace {

TEST(WordSpacingTest, AddsSpacesAroundLatinWords) {
  EXPECT_EQ(AddSpacesBetweenLanguages("", "これはGitHubのソースコードです"),
            "これは GitHub のソースコードです");
  EXPECT_EQ(AddSpacesBetweenLanguages("", "GitHubにpushする"),
            "GitHub に push する");
  EXPECT_EQ(AddSpacesBetweenLanguages("", "MP3とC++とNode.jsとe-mail"),
            "MP3 と C++ と Node.js と e-mail");
  EXPECT_EQ(AddSpacesBetweenLanguages("", "これはI/Oとdon'tです"),
            "これは I/O と don't です");
}

TEST(WordSpacingTest, AddsSpacesAroundNumbers) {
  EXPECT_EQ(AddSpacesBetweenLanguages("", "1回目"), "1 回目");
  EXPECT_EQ(AddSpacesBetweenLanguages("", "次の4つと第3回"),
            "次の 4 つと第 3 回");
  EXPECT_EQ(AddSpacesBetweenLanguages("", "2027年1月は1,000円の3.5倍"),
            "2027 年 1 月は 1,000 円の 3.5 倍");
  EXPECT_EQ(AddSpacesBetweenLanguages("これは1", "回目"), " 回目");
}

TEST(WordSpacingTest, DoesNotAddUnneededSpaces) {
  for (const char* text :
       {"これは DB です", "「DB」、DB。", "Tシャツ", "1 回目", "「1」、2。",
        "1 日/2 日", "資料/1/画像", "１回目", "GitHub・DB", "Hello, World",
        "日本語", "DB　です"}) {
    EXPECT_EQ(AddSpacesBetweenLanguages("", text), text);
  }
}

TEST(WordSpacingTest, UsesPrecedingText) {
  EXPECT_EQ(AddSpacesBetweenLanguages("これは", "DB"), " DB");
  EXPECT_EQ(AddSpacesBetweenLanguages("これはDB", "に接続"), " に接続");
  EXPECT_EQ(AddSpacesBetweenLanguages("これは ", "DB"), "DB");
  EXPECT_EQ(AddSpacesBetweenLanguages("これは MP", "3の"), "3 の");
  EXPECT_EQ(AddSpacesBetweenLanguages("Hello", "World"), "World");
  EXPECT_EQ(AddSpacesBetweenLanguages("これは", ""), "");
}

TEST(WordSpacingTest, AddsSpacesBetweenSegments) {
  commands::Output output;
  commands::Preedit* preedit = output.mutable_preedit();
  for (const char* value : {"今日は", "DBに", "接続"}) {
    commands::Preedit::Segment* segment = preedit->add_segment();
    segment->set_annotation(commands::Preedit::Segment::UNDERLINE);
    segment->set_value(value);
    segment->set_value_length(3);
  }
  preedit->set_cursor(8);
  preedit->set_highlighted_position(6);
  output.mutable_candidate_window()->set_position(6);

  AddSpacesBetweenLanguages("GitHub", &output);

  EXPECT_EQ(preedit->segment(0).value(), " 今日は");
  EXPECT_EQ(preedit->segment(0).value_length(), 4);
  EXPECT_EQ(preedit->segment(1).value(), " DB に");
  EXPECT_EQ(preedit->segment(1).value_length(), 5);
  EXPECT_EQ(preedit->segment(2).value(), "接続");
  EXPECT_EQ(preedit->cursor(), 11);
  EXPECT_EQ(preedit->highlighted_position(), 9);
  EXPECT_EQ(output.candidate_window().position(), 9);
}

}  // namespace
}  // namespace session
}  // namespace mozc

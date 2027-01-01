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

#include "win32/tip/tip_lang_bar_menu.h"

#include <windows.h>

#include <iterator>
#include <regex>
#include <string>

#include "testing/gunit.h"
#include "win32/tip/tip_resource.h"

namespace mozc {
namespace win32 {
namespace tsf {
namespace {

TEST(TipLangBarMenuTest, AboutItemShowsBuildLabel) {
  constexpr TipLangBarMenuItem kMenu[] = {
      {kTipLangBarItemTypeDefault, 1, IDS_ABOUT, 0},
      {kTipLangBarItemTypeDefault, 2, IDS_HELP, 0},
  };
  TipLangBarMenuDataArray menu;
  ASSERT_EQ(menu.Init(::GetModuleHandle(nullptr), kMenu, std::size(kMenu)),
            S_OK);

  // The language of the text depends on the user's settings.
  const std::wstring about = menu.data(0)->text_;
  EXPECT_NE(about.find(L"Atarime"), std::wstring::npos);
  EXPECT_TRUE(
      std::regex_search(about, std::wregex(LR"( \(\d{4}\.\d{4}\.\d{4}\)$)")));

  const std::wstring help = menu.data(1)->text_;
  EXPECT_FALSE(help.empty());
  EXPECT_EQ(help.find(L'('), std::wstring::npos);
}

}  // namespace
}  // namespace tsf
}  // namespace win32
}  // namespace mozc

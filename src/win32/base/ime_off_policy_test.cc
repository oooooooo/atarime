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

#include "win32/base/ime_off_policy.h"

#include <string>
#include <vector>

#include "testing/gunit.h"

namespace mozc {
namespace win32 {
namespace {

TEST(ImeOffPolicyTest, RegisteredAppTurnsOffImeInEveryField) {
  const std::vector<std::string> apps = {"WindowsTerminal.exe", "Code.exe"};
  EXPECT_TRUE(ShouldTurnOffIme({.process_name = "WindowsTerminal.exe"}, apps));
  EXPECT_TRUE(ShouldTurnOffIme({.process_name = "Code.exe"}, apps));
  EXPECT_FALSE(ShouldTurnOffIme({.process_name = "notepad.exe"}, apps));
  EXPECT_FALSE(ShouldTurnOffIme({.process_name = "WindowsTerminal.exe"}, {}));
}

TEST(ImeOffPolicyTest, AppNameIsCaseInsensitive) {
  EXPECT_TRUE(ShouldTurnOffIme({.process_name = "WindowsTerminal.exe"},
                               {"windowsterminal.EXE"}));
}

TEST(ImeOffPolicyTest, AppCanBeTypedInShorterOrLongerForm) {
  EXPECT_EQ(ToProcessName("Code.exe"), "Code.exe");
  EXPECT_EQ(ToProcessName(" Code "), "Code.exe");
  EXPECT_EQ(ToProcessName("Code.EXE"), "Code.EXE");
  EXPECT_EQ(ToProcessName("\"C:\\Program Files\\App\\Code.exe\""),
            "Code.exe");
  EXPECT_EQ(ToProcessName("C:/App/Code.exe"), "Code.exe");
  EXPECT_EQ(ToProcessName("  "), "");
  EXPECT_EQ(ToProcessName("C:\\App\\"), "");
}

TEST(ImeOffPolicyTest, ChromeAddressBarTurnsOffIme) {
  EXPECT_TRUE(ShouldTurnOffIme(
      {.process_name = "chrome.exe", .is_search_field = true}, {}));
}

TEST(ImeOffPolicyTest, OtherChromeFieldsKeepIme) {
  // A search box in a web page.
  EXPECT_FALSE(ShouldTurnOffIme({.process_name = "chrome.exe",
                                 .is_search_field = true,
                                 .has_page_url = true},
                                {}));
  // A plain text field in a web page.
  EXPECT_FALSE(ShouldTurnOffIme(
      {.process_name = "chrome.exe", .has_page_url = true}, {}));
  // Chrome's own UI other than the address bar.
  EXPECT_FALSE(ShouldTurnOffIme({.process_name = "chrome.exe"}, {}));
}

TEST(ImeOffPolicyTest, SearchFieldOfOtherAppsKeepsIme) {
  EXPECT_FALSE(ShouldTurnOffIme(
      {.process_name = "explorer.exe", .is_search_field = true}, {}));
}

}  // namespace
}  // namespace win32
}  // namespace mozc

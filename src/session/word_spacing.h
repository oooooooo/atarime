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

#ifndef MOZC_SESSION_WORD_SPACING_H_
#define MOZC_SESSION_WORD_SPACING_H_

#include <string>

#include "absl/strings/string_view.h"
#include "protocol/commands.pb.h"

namespace mozc {
namespace session {

// Returns `text` with a space between Japanese and each word in Latin letters
// or half-width number, like "これは DB です" for "これはDBです" and "1 回目"
// for "1回目". `preceding_text` is the text before `text`. Single letters are
// left, because they are often parts of Japanese words, like "Tシャツ".
std::string AddSpacesBetweenLanguages(absl::string_view preceding_text,
                                      absl::string_view text);

// Does the same for what is shown while converting.
void AddSpacesBetweenLanguages(absl::string_view preceding_text,
                               commands::Output* output);

}  // namespace session
}  // namespace mozc

#endif  // MOZC_SESSION_WORD_SPACING_H_

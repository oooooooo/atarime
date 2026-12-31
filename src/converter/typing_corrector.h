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

#ifndef MOZC_CONVERTER_TYPING_CORRECTOR_H_
#define MOZC_CONVERTER_TYPING_CORRECTOR_H_

#include <optional>
#include <string>

#include "absl/strings/string_view.h"
#include "engine/modules.h"
#include "request/options.h"

namespace mozc {

// Finds the reading the user meant when one romaji key was mistyped, or when
// English words were typed without switching the input mode.
class TypingCorrector {
 public:
  // `modules` must outlive this object.
  explicit TypingCorrector(const engine::Modules& modules);

  // Returns the reading of `romaji` with one key swapped, replaced, removed or
  // added, or with English words, like "readmeをかく", if it is more natural
  // than `key`, the reading of `romaji` as typed. English words are always more
  // natural than a `key` with Latin letters. If `romaji` has uppercase letters,
  // only the Japanese after English words is found. Returns std::nullopt if no
  // correction is needed or if `key` is not made from `romaji` with the default
  // romaji table. `options` selects the dictionary words to use and
  // whether the words in the user history are English words.
  std::optional<std::string> Correct(absl::string_view romaji,
                                     absl::string_view key,
                                     const ConversionOptions& options) const;

 private:
  const engine::Modules& modules_;
};

}  // namespace mozc

#endif  // MOZC_CONVERTER_TYPING_CORRECTOR_H_

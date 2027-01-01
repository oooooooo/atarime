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

// Lists and changes the keys that turn the IME on or off in a keymap table.

#ifndef MOZC_SESSION_IME_KEY_TABLE_H_
#define MOZC_SESSION_IME_KEY_TABLE_H_

#include <string>
#include <vector>

#include "absl/strings/string_view.h"

namespace mozc {
namespace keymap {

enum class ImeKeyAction { kToggle, kTurnOn, kTurnOff };

struct ImeKey {
  // The name in the keymap table, such as "Ctrl Space".
  std::string key;
  ImeKeyAction action;

  bool operator==(const ImeKey&) const = default;
};

// Returns the keys sorted by their names.
std::vector<ImeKey> GetImeKeys(absl::string_view table);

// Returns `table` in which `key` does only `action`.
std::string SetImeKey(absl::string_view table, absl::string_view key,
                      ImeKeyAction action);

// Returns `table` in which `key` no longer turns the IME on or off.
std::string RemoveImeKey(absl::string_view table, absl::string_view key);

// Returns true if `key` does something other than turning the IME on or off.
bool HasOtherCommand(absl::string_view table, absl::string_view key);

// Returns false for the keys that must keep what they do. `GetImeKeys` leaves
// them out.
bool IsConfigurableImeKey(absl::string_view key);

}  // namespace keymap
}  // namespace mozc

#endif  // MOZC_SESSION_IME_KEY_TABLE_H_

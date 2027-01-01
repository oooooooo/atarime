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

#ifndef MOZC_WIN32_TIP_TIP_SHIM_H_
#define MOZC_WIN32_TIP_TIP_SHIM_H_

#include <msctf.h>
#include <unknwn.h>
#include <wil/com.h>
#include <windows.h>

#include <string>

#include "base/win32/com_implements.h"

namespace mozc {
namespace win32 {

// Without this declaration, a class of this interface in another file defines
// the function again.
template <>
bool IsIIDOf<ITfTextInputProcessorEx>(REFIID riid);

namespace tsf {

// Finds and loads the cores. A core is a DLL that has the text service.
class TipCoreLoader {
 public:
  virtual ~TipCoreLoader() = default;

  // Returns the file name of the core to be used now, or an empty string if it
  // is unknown.
  virtual std::wstring GetLatestCoreName() = 0;

  // Returns a new text service of the core, or nullptr on failure.
  virtual wil::com_ptr_nothrow<ITfTextInputProcessorEx> CreateTextService(
      const std::wstring& core_name) = 0;
};

// Creates the text service that Windows sees. It forwards the calls to the text
// service of the latest core. When an application gets the focus after an
// update of the IME, it switches to the new core, so that the application does
// not have to be restarted. `loader` must outlive the returned object.
//
// The design follows the shims of the following IMEs (MIT License).
// https://github.com/frost-1256/sweet-ime/tree/main/crates/tsf-shim
// https://github.com/esehehelp/setsuna-ime/tree/main/crates/tsf-shim
wil::com_ptr_nothrow<ITfTextInputProcessorEx> CreateTipShim(
    TipCoreLoader* loader);

}  // namespace tsf
}  // namespace win32
}  // namespace mozc

#endif  // MOZC_WIN32_TIP_TIP_SHIM_H_

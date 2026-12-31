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

// Entry point of the DLL that is registered as the text service. The text
// service itself is in another DLL, the core. See tip_shim.h.

#include <msctf.h>
#include <unknwn.h>
#include <wil/com.h>
#include <windows.h>

#include <filesystem>
#include <iterator>
#include <string>

#include "base/win32/com.h"
#include "base/win32/com_implements.h"
#include "win32/base/tip_core.h"
#include "win32/base/tsf_profile.h"
#include "win32/tip/tip_shim.h"

namespace {

using ::mozc::win32::ComImplements;
using ::mozc::win32::ComImplementsTraits;
using ::mozc::win32::MakeComPtr;
using ::mozc::win32::TsfProfile;
using ::mozc::win32::tsf::CreateTipShim;
using ::mozc::win32::tsf::TipCoreLoader;

HMODULE g_module = nullptr;

// Loads the core that the installer put next to this DLL.
class InstalledCoreLoader final : public TipCoreLoader {
 public:
  std::wstring GetLatestCoreName() override {
    const std::wstring id = mozc::win32::GetInstalledTipCoreId();
    if (id.empty()) {
      return L"";
    }
#ifdef _WIN64
    return mozc::win32::kTipCorePrefix64 + id + L".dll";
#else   // _WIN64
    return mozc::win32::kTipCorePrefix32 + id + L".dll";
#endif  // _WIN64
  }

  // The core stays loaded, because its code may still be running.
  wil::com_ptr_nothrow<ITfTextInputProcessorEx> CreateTextService(
      const std::wstring& core_name) override {
    wchar_t path[MAX_PATH] = {};
    const DWORD length =
        ::GetModuleFileNameW(g_module, path, std::size(path));
    if (length == 0 || length == std::size(path)) {
      return nullptr;
    }
    const HMODULE core = ::LoadLibraryExW(
        std::filesystem::path(path).replace_filename(core_name).c_str(),
        nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (core == nullptr) {
      return nullptr;
    }
    const auto get_class_object = reinterpret_cast<LPFNGETCLASSOBJECT>(
        ::GetProcAddress(core, "DllGetClassObject"));
    wil::com_ptr_nothrow<IClassFactory> factory;
    wil::com_ptr_nothrow<ITfTextInputProcessorEx> text_service;
    if (get_class_object == nullptr ||
        FAILED(get_class_object(TsfProfile::GetTextServiceGuid(),
                                IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateInstance(nullptr, IID_PPV_ARGS(&text_service)))) {
      return nullptr;
    }
    return text_service;
  }
};

class ShimFactory final
    : public ComImplements<ComImplementsTraits, IClassFactory> {
 public:
  STDMETHODIMP CreateInstance(IUnknown* outer, REFIID interface_id,
                              void** object) override {
    if (object == nullptr) {
      return E_POINTER;
    }
    *object = nullptr;
    if (outer != nullptr) {
      return CLASS_E_NOAGGREGATION;
    }
    static InstalledCoreLoader loader;
    const auto shim = CreateTipShim(&loader);
    return shim ? shim->QueryInterface(interface_id, object) : E_OUTOFMEMORY;
  }
  STDMETHODIMP LockServer(BOOL lock) override { return S_OK; }
};

}  // namespace

STDAPI DllGetClassObject(REFCLSID class_id, REFIID interface_id,
                         void** object) {
  if (object == nullptr) {
    return E_POINTER;
  }
  *object = nullptr;
  if (!::IsEqualGUID(class_id, TsfProfile::GetTextServiceGuid())) {
    return CLASS_E_CLASSNOTAVAILABLE;
  }
  const auto factory = MakeComPtr<ShimFactory>();
  return factory ? factory->QueryInterface(interface_id, object)
                 : E_OUTOFMEMORY;
}

// The cores stay loaded, so unloading only this DLL has no benefit.
STDAPI DllCanUnloadNow() { return S_FALSE; }

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
  if (reason == DLL_PROCESS_ATTACH) {
    g_module = instance;
  }
  return TRUE;
}

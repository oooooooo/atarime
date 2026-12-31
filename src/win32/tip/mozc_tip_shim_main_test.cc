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

// Updates the IME while an application is using it, with the real DLLs.

#include <msctf.h>
#include <objbase.h>
#include <textstor.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <windows.h>

#include <filesystem>
#include <functional>
#include <string>
#include <utility>

#include "base/const.h"
#include "base/win32/com.h"
#include "base/win32/com_implements.h"
#include "testing/gunit.h"
#include "testing/mozctest.h"
#include "win32/base/tip_core.h"
#include "win32/base/tsf_profile.h"

namespace mozc {
namespace win32 {
namespace tsf {
namespace {

namespace fs = std::filesystem;

constexpr wchar_t kTestKey[] = L"Software\\Mozc Project\\MozcTipShimTest";
constexpr wchar_t kOldId[] = L"0123456789ab";
constexpr wchar_t kNewId[] = L"ba9876543210";

fs::path CoreName(const std::wstring& id) {
  return kTipCorePrefix64 + id + L".dll";
}

// Returns the file name of the DLL that has the code of the object.
std::wstring GetDllName(IUnknown* object) {
  HMODULE module = nullptr;
  if (!::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            *reinterpret_cast<const wchar_t**>(object),
                            &module)) {
    return L"";
  }
  wchar_t path[MAX_PATH] = {};
  ::GetModuleFileNameW(module, path, MAX_PATH);
  return fs::path(path).filename().wstring();
}

// A text field of an application that is too busy to let the IME read it at
// once.
class BusyTextStore final
    : public ComImplements<ComImplementsTraits, ITextStoreACP> {
 public:
  // The application is not busy any more. Returns the number of the requests.
  int GrantLock() {
    int count = 0;
    while (requested_flags_ != 0) {
      const DWORD flags = std::exchange(requested_flags_, 0);
      sink_->OnLockGranted(flags);
      ++count;
    }
    return count;
  }

  STDMETHODIMP AdviseSink(REFIID interface_id, IUnknown* sink,
                          DWORD mask) override {
    sink_ = ComQuery<ITextStoreACPSink>(sink);
    return S_OK;
  }
  STDMETHODIMP UnadviseSink(IUnknown* sink) override {
    sink_.reset();
    return S_OK;
  }
  STDMETHODIMP RequestLock(DWORD flags, HRESULT* result) override {
    if (flags & TS_LF_SYNC) {
      *result = TS_E_SYNCHRONOUS;
    } else {
      requested_flags_ |= flags;
      *result = TS_S_ASYNC;
    }
    return S_OK;
  }
  STDMETHODIMP GetStatus(TS_STATUS* status) override {
    *status = {};
    return S_OK;
  }

  // The IME does not need the results of the others in this test.
  STDMETHODIMP QueryInsert(LONG, LONG, ULONG, LONG*, LONG*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetSelection(ULONG, ULONG, TS_SELECTION_ACP*, ULONG*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP SetSelection(ULONG, const TS_SELECTION_ACP*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetText(LONG, LONG, WCHAR*, ULONG, ULONG*, TS_RUNINFO*, ULONG,
                       ULONG*, LONG*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP SetText(DWORD, LONG, LONG, const WCHAR*, ULONG,
                       TS_TEXTCHANGE*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetFormattedText(LONG, LONG, IDataObject**) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetEmbedded(LONG, REFGUID, REFIID, IUnknown**) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP QueryInsertEmbedded(const GUID*, const FORMATETC*,
                                   BOOL*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP InsertEmbedded(DWORD, LONG, LONG, IDataObject*,
                              TS_TEXTCHANGE*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP InsertTextAtSelection(DWORD, const WCHAR*, ULONG, LONG*, LONG*,
                                     TS_TEXTCHANGE*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP InsertEmbeddedAtSelection(DWORD, IDataObject*, LONG*, LONG*,
                                         TS_TEXTCHANGE*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP RequestSupportedAttrs(DWORD, ULONG, const TS_ATTRID*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP RequestAttrsAtPosition(LONG, ULONG, const TS_ATTRID*,
                                      DWORD) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP RequestAttrsTransitioningAtPosition(LONG, ULONG,
                                                   const TS_ATTRID*,
                                                   DWORD) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP FindNextAttrTransition(LONG, LONG, ULONG, const TS_ATTRID*,
                                      DWORD, LONG*, BOOL*, LONG*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP RetrieveRequestedAttrs(ULONG, TS_ATTRVAL*, ULONG*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetEndACP(LONG*) override { return E_NOTIMPL; }
  STDMETHODIMP GetActiveView(TsViewCookie*) override { return E_NOTIMPL; }
  STDMETHODIMP GetACPFromPoint(TsViewCookie, const POINT*, DWORD,
                               LONG*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetTextExt(TsViewCookie, LONG, LONG, RECT*, BOOL*) override {
    return E_NOTIMPL;
  }
  STDMETHODIMP GetScreenExt(TsViewCookie, RECT*) override { return E_NOTIMPL; }
  STDMETHODIMP GetWnd(TsViewCookie, HWND*) override { return E_NOTIMPL; }

 private:
  wil::com_ptr_nothrow<ITextStoreACPSink> sink_;
  DWORD requested_flags_ = 0;
};

// Remembers the text service that Windows creates.
class RecordingFactory final
    : public ComImplements<ComImplementsTraits, IClassFactory> {
 public:
  RecordingFactory(wil::com_ptr_nothrow<IClassFactory> factory,
                   wil::com_ptr_nothrow<ITfTextInputProcessorEx>& text_service)
      : factory_(std::move(factory)), text_service_(text_service) {}
  STDMETHODIMP CreateInstance(IUnknown* outer, REFIID interface_id,
                              void** object) override {
    RETURN_IF_FAILED(
        factory_->CreateInstance(outer, IID_PPV_ARGS(&text_service_)));
    return text_service_->QueryInterface(interface_id, object);
  }
  STDMETHODIMP LockServer(BOOL lock) override { return S_OK; }

 private:
  const wil::com_ptr_nothrow<IClassFactory> factory_;
  wil::com_ptr_nothrow<ITfTextInputProcessorEx>& text_service_;
};

class MozcTipShimTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ASSERT_HRESULT_SUCCEEDED(
        ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    thread_mgr_ = ComCreateInstance<ITfThreadMgrEx>(CLSID_TF_ThreadMgr);
    ASSERT_NE(thread_mgr_, nullptr);

    fs::copy_file(testing::GetSourceFileOrDie(
                      {"win32", "tip", "mozc_tip64_shim.dll"}),
                  dir_ / "mozc_tip64.dll");
    InstallCore(kOldId);
    ASSERT_EQ(::RegCreateKeyExW(HKEY_CURRENT_USER, kTestKey, 0, nullptr, 0,
                                KEY_ALL_ACCESS, nullptr, &key_, nullptr),
              ERROR_SUCCESS);
    SetCoreId(kOldId);
  }

  void TearDown() override {
    thread_mgr_->Deactivate();
    if (class_cookie_ != 0) {
      ::CoRevokeClassObject(class_cookie_);
    }
    text_service_.reset();
    thread_mgr_.reset();
    ::RegDeleteTreeW(HKEY_CURRENT_USER, kTestKey);
    ::CoUninitialize();
  }

  void InstallCore(const std::wstring& id) {
    fs::copy_file(
        testing::GetSourceFileOrDie({"win32", "tip", "mozc_tip64.dll"}),
        dir_ / CoreName(id));
  }

  void SetCoreId(const std::wstring& id) {
    ASSERT_EQ(::RegSetKeyValueW(key_.get(), kMozcRegKey, kTipCoreRegValue,
                                REG_SZ, id.c_str(),
                                (id.size() + 1) * sizeof(wchar_t)),
              ERROR_SUCCESS);
  }

  // Lets the DLLs see the test key instead of HKEY_LOCAL_MACHINE, which only
  // administrators can change. Windows itself needs the original one.
  void WithTestRegistry(const std::function<void()>& function) {
    ASSERT_EQ(::RegOverridePredefKey(HKEY_LOCAL_MACHINE, key_.get()),
              ERROR_SUCCESS);
    function();
    ::RegOverridePredefKey(HKEY_LOCAL_MACHINE, nullptr);
  }

  wil::com_ptr_nothrow<IClassFactory> LoadFactory(const fs::path& dll_name) {
    const HMODULE dll = ::LoadLibraryW((dir_ / dll_name).c_str());
    const auto get_class_object = reinterpret_cast<LPFNGETCLASSOBJECT>(
        ::GetProcAddress(dll, "DllGetClassObject"));
    wil::com_ptr_nothrow<IClassFactory> factory;
    EXPECT_HRESULT_SUCCEEDED(get_class_object(TsfProfile::GetTextServiceGuid(),
                                              IID_PPV_ARGS(&factory)));
    return factory;
  }

  // Lets Windows activate the DLL as the IME of this process. Returns false if
  // the IME is not registered in this computer.
  bool ActivateIme(const fs::path& dll_name) {
    const auto factory =
        MakeComPtr<RecordingFactory>(LoadFactory(dll_name), text_service_);
    EXPECT_HRESULT_SUCCEEDED(::CoRegisterClassObject(
        TsfProfile::GetTextServiceGuid(), factory.get(), CLSCTX_INPROC_SERVER,
        REGCLS_MULTIPLEUSE, &class_cookie_));
    EXPECT_HRESULT_SUCCEEDED(thread_mgr_->Activate(&client_id_));
    const auto profiles = ComCreateInstance<ITfInputProcessorProfileMgr>(
        CLSID_TF_InputProcessorProfiles);
    return SUCCEEDED(profiles->ActivateProfile(
               TF_PROFILETYPE_INPUTPROCESSOR, TsfProfile::GetLangId(),
               TsfProfile::GetTextServiceGuid(), TsfProfile::GetProfileGuid(),
               nullptr,
               TF_IPPMF_FORPROCESS | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE)) &&
           text_service_ != nullptr;
  }

  void Focus() {
    WithTestRegistry([this] {
      ComQuery<ITfThreadFocusSink>(text_service_)->OnSetThreadFocus();
      HandleMessages(1000);
    });
  }

  void HandleMessages(DWORD msec) {
    const ULONGLONG end = ::GetTickCount64() + msec;
    while (::GetTickCount64() < end) {
      MSG message;
      while (::PeekMessage(&message, nullptr, 0, 0, PM_REMOVE)) {
        ::DispatchMessage(&message);
      }
      ::Sleep(5);
    }
  }

  // Returns true if Windows sends the keys the user types to the IME.
  bool ReceivesKeys() {
    CLSID clsid = {};
    return ComQuery<ITfKeystrokeMgr>(thread_mgr_)->GetForeground(&clsid) ==
               S_OK &&
           ::IsEqualGUID(clsid, TsfProfile::GetTextServiceGuid());
  }

  // Returns the DLL that decides how the text being typed looks.
  std::wstring GetCoreInUse() {
    wil::com_ptr_nothrow<IEnumTfDisplayAttributeInfo> attributes;
    if (FAILED(ComQuery<ITfDisplayAttributeProvider>(text_service_)
                   ->EnumDisplayAttributeInfo(&attributes))) {
      return L"no attributes";
    }
    return GetDllName(attributes.get());
  }

  // Declared first, so that it is deleted last.
  TempDirectory temp_dir_ = testing::MakeTempDirectoryOrDie();
  const fs::path dir_ = temp_dir_.path();
  wil::unique_hkey key_;
  wil::com_ptr_nothrow<ITfThreadMgrEx> thread_mgr_;
  TfClientId client_id_ = TF_CLIENTID_NULL;
  DWORD class_cookie_ = 0;
  wil::com_ptr_nothrow<ITfTextInputProcessorEx> text_service_;
};

TEST_F(MozcTipShimTest, RunningApplicationUsesUpdatedIme) {
  if (!ActivateIme(L"mozc_tip64.dll")) {
    GTEST_SKIP() << "The IME is not registered.";
  }
  Focus();
  EXPECT_EQ(GetCoreInUse(), CoreName(kOldId));
  EXPECT_TRUE(ReceivesKeys());

  // The file comes after the registry value, which must not break the switch.
  SetCoreId(kNewId);
  Focus();
  EXPECT_EQ(GetCoreInUse(), CoreName(kOldId));
  EXPECT_TRUE(ReceivesKeys());
  InstallCore(kNewId);
  Focus();
  EXPECT_EQ(GetCoreInUse(), CoreName(kNewId));
  EXPECT_TRUE(ReceivesKeys());
}

// Otherwise, the shim does not know that it has to go back to the old core.
TEST_F(MozcTipShimTest, CoreReportsFailureAndCanBeActivatedAgain) {
  ASSERT_HRESULT_SUCCEEDED(
      thread_mgr_->ActivateEx(&client_id_, TF_TMAE_NOACTIVATETIP));
  ASSERT_HRESULT_SUCCEEDED(
      LoadFactory(CoreName(kOldId))
          ->CreateInstance(nullptr, IID_PPV_ARGS(&text_service_)));
  // Windows does not let applications handle keys as an IME.
  EXPECT_EQ(text_service_->ActivateEx(thread_mgr_.get(), client_id_, 0),
            E_INVALIDARG);
  EXPECT_EQ(text_service_->ActivateEx(thread_mgr_.get(), client_id_, 0),
            E_INVALIDARG);
}

TEST_F(MozcTipShimTest, CoreIgnoresRequestsGrantedAfterDeactivation) {
  if (!ActivateIme(CoreName(kOldId))) {
    GTEST_SKIP() << "The IME is not registered.";
  }
  wil::com_ptr_nothrow<ITfDocumentMgr> document;
  ASSERT_HRESULT_SUCCEEDED(thread_mgr_->CreateDocumentMgr(&document));
  const auto text_store = MakeComPtr<BusyTextStore>();
  wil::com_ptr_nothrow<ITfContext> context;
  TfEditCookie cookie = 0;
  ASSERT_HRESULT_SUCCEEDED(document->CreateContext(
      client_id_, 0, static_cast<ITextStoreACP*>(text_store.get()), &context,
      &cookie));
  ASSERT_HRESULT_SUCCEEDED(document->Push(context.get()));
  ASSERT_HRESULT_SUCCEEDED(thread_mgr_->SetFocus(document.get()));
  ASSERT_TRUE(ReceivesKeys());

  // The core requests to update its UI, the position of its windows and the
  // mode.
  ComQuery<ITfThreadFocusSink>(text_service_)->OnSetThreadFocus();
  ComQuery<ITfTextLayoutSink>(text_service_)
      ->OnLayoutChange(context.get(), TF_LC_CHANGE, nullptr);
  ComQuery<ITfThreadMgrEventSink>(text_service_)
      ->OnSetFocus(document.get(), nullptr);
  text_service_->Deactivate();
  EXPECT_GT(text_store->GrantLock(), 0);
  HandleMessages(500);
  document->Pop(TF_POPF_ALL);
}

}  // namespace
}  // namespace tsf
}  // namespace win32
}  // namespace mozc

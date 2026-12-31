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

#include "win32/tip/tip_shim.h"

#include <ctffunc.h>
#include <msctf.h>
#include <wil/com.h>
#include <windows.h>

#include <map>
#include <string>
#include <utility>

#include "base/win32/com.h"
#include "base/win32/com_implements.h"

namespace mozc {
namespace win32 {

template <>
bool IsIIDOf<ITfTextInputProcessorEx>(REFIID riid) {
  return IsIIDOf<ITfTextInputProcessorEx, ITfTextInputProcessor>(riid);
}

template <>
bool IsIIDOf<ITfFnConfigure>(REFIID riid) {
  return IsIIDOf<ITfFnConfigure, ITfFunction>(riid);
}

namespace tsf {
namespace {

// Lets the change of the focus finish before switching.
constexpr UINT kSwitchDelayMsec = 50;
constexpr UINT kRetryIntervalMsec = 1000;

// Returns true if there is a text being composed in the focused document.
bool IsComposing(ITfThreadMgr* thread_mgr) {
  wil::com_ptr_nothrow<ITfDocumentMgr> document;
  if (FAILED(thread_mgr->GetFocus(&document)) || !document) {
    return false;
  }
  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(document->GetTop(&context)) || !context) {
    return false;
  }
  const auto compositions = ComQuery<ITfContextComposition>(context);
  if (!compositions) {
    return false;
  }
  wil::com_ptr_nothrow<IEnumITfCompositionView> views;
  if (FAILED(compositions->EnumCompositions(&views)) || !views) {
    return false;
  }
  wil::com_ptr_nothrow<ITfCompositionView> view;
  ULONG fetched = 0;
  return views->Next(1, &view, &fetched) == S_OK && fetched == 1;
}

class TipShim final
    : public ComImplements<ComImplementsTraits, ITfTextInputProcessorEx,
                           ITfDisplayAttributeProvider, ITfFnConfigure,
                           ITfThreadFocusSink> {
 public:
  explicit TipShim(TipCoreLoader* loader) : loader_(loader) {}
  ~TipShim() override { StopTimer(); }

  // ITfTextInputProcessorEx
  STDMETHODIMP Activate(ITfThreadMgr* thread_mgr,
                        TfClientId client_id) override {
    return ActivateEx(thread_mgr, client_id, 0);
  }

  STDMETHODIMP ActivateEx(ITfThreadMgr* thread_mgr, TfClientId client_id,
                          DWORD flags) override {
    if (thread_mgr == nullptr) {
      return E_INVALIDARG;
    }
    if (thread_mgr_) {
      return E_UNEXPECTED;
    }
    thread_mgr_ = thread_mgr;
    client_id_ = client_id;
    flags_ = flags;
    // Without the sink, the new core is used after the next activation.
    if (const auto source = ComQuery<ITfSource>(thread_mgr_)) {
      if (FAILED(source->AdviseSink(IID_ITfThreadFocusSink,
                                    static_cast<ITfThreadFocusSink*>(this),
                                    &focus_cookie_))) {
        focus_cookie_ = TF_INVALID_COOKIE;
      }
    }
    // SwitchCore() activates the core. If there is no core, which happens while
    // the installer is replacing the files, OnSetThreadFocus() looks for it.
    if (switching_ || !EnsureCore(/*latest=*/true)) {
      return S_OK;
    }
    const int deactivation_count = deactivation_count_;
    const HRESULT result = ActivateCore(core_);
    if (deactivation_count != deactivation_count_) {
      // Windows deactivated this object while the core was running.
      return S_OK;
    }
    if (FAILED(result)) {
      ForgetThread();
    }
    return result;
  }

  STDMETHODIMP Deactivate() override {
    ++deactivation_count_;
    // Released at the end, because the core may use them.
    const wil::com_ptr_nothrow<ITfThreadMgr> thread_mgr = thread_mgr_;
    const wil::com_ptr_nothrow<ITfTextInputProcessorEx> core = core_;
    ForgetThread();
    if (!core || switching_) {
      // SwitchCore() deactivates the core.
      return S_OK;
    }
    return core->Deactivate();
  }

  // ITfDisplayAttributeProvider
  // Windows may call these without activating the text service.
  STDMETHODIMP EnumDisplayAttributeInfo(
      IEnumTfDisplayAttributeInfo** attributes) override {
    const auto core = QueryCore<ITfDisplayAttributeProvider>();
    return core ? core->EnumDisplayAttributeInfo(attributes) : E_FAIL;
  }
  STDMETHODIMP GetDisplayAttributeInfo(
      REFGUID guid, ITfDisplayAttributeInfo** attribute) override {
    const auto core = QueryCore<ITfDisplayAttributeProvider>();
    return core ? core->GetDisplayAttributeInfo(guid, attribute) : E_FAIL;
  }

  // ITfFnConfigure
  STDMETHODIMP GetDisplayName(BSTR* name) override {
    const auto core = QueryCore<ITfFnConfigure>();
    return core ? core->GetDisplayName(name) : E_FAIL;
  }
  STDMETHODIMP Show(HWND parent, LANGID langid, REFGUID profile) override {
    const auto core = QueryCore<ITfFnConfigure>();
    return core ? core->Show(parent, langid, profile) : E_FAIL;
  }

  // ITfThreadFocusSink
  STDMETHODIMP OnSetThreadFocus() override {
    if (HasNewCore()) {
      // Windows is still calling the core about the focus.
      StartTimer(kSwitchDelayMsec);
    }
    return S_OK;
  }
  STDMETHODIMP OnKillThreadFocus() override { return S_OK; }

 private:
  using CorePtr = wil::com_ptr_nothrow<ITfTextInputProcessorEx>;

  // Stops the calls from Windows.
  void ForgetThread() {
    StopTimer();
    if (thread_mgr_ && focus_cookie_ != TF_INVALID_COOKIE) {
      if (const auto source = ComQuery<ITfSource>(thread_mgr_)) {
        source->UnadviseSink(focus_cookie_);
      }
    }
    focus_cookie_ = TF_INVALID_COOKIE;
    thread_mgr_.reset();
  }

  template <typename T>
  wil::com_ptr_nothrow<T> QueryCore() {
    if (thread_mgr_ && !core_) {
      // SwitchCore() has to create the core, because it also activates it.
      return nullptr;
    }
    return EnsureCore(/*latest=*/false) ? ComQuery<T>(core_) : nullptr;
  }

  // Makes `core_` available. Replaces it with the latest one if `latest` is
  // true, but keeps the current one when the latest one cannot be loaded.
  bool EnsureCore(bool latest) {
    if (core_ && !latest) {
      return true;
    }
    std::wstring name = loader_->GetLatestCoreName();
    if (name.empty() ||
        (core_ && (name == core_name_ || name == failed_core_name_))) {
      return core_ != nullptr;
    }
    if (auto core = loader_->CreateTextService(name)) {
      core_ = std::move(core);
      core_name_ = std::move(name);
    }
    return core_ != nullptr;
  }

  bool HasNewCore() {
    if (!thread_mgr_ || switching_) {
      return false;
    }
    const std::wstring name = loader_->GetLatestCoreName();
    return !name.empty() && name != core_name_ && name != failed_core_name_;
  }

  void SwitchCore() {
    if (!HasNewCore()) {
      return;
    }
    if (IsComposing(thread_mgr_.get())) {
      StartTimer(kRetryIntervalMsec);
      return;
    }
    std::wstring name = loader_->GetLatestCoreName();
    auto new_core = loader_->CreateTextService(name);
    if (!new_core) {
      // The installer may not have put the file yet. Try again on next focus.
      return;
    }

    // The cores may dispatch window messages, which may let Windows deactivate
    // and even reactivate this object. They only change the members in that
    // case, and the core follows them here.
    switching_ = true;
    if (core_) {
      core_->Deactivate();
    }
    if (thread_mgr_) {
      const int deactivation_count = deactivation_count_;
      if (SUCCEEDED(ActivateCore(new_core))) {
        core_ = std::move(new_core);
        core_name_ = std::move(name);
      } else {
        failed_core_name_ = std::move(name);
        if (core_ && thread_mgr_) {
          ActivateCore(core_);
        }
      }
      if (core_ && deactivation_count != deactivation_count_) {
        core_->Deactivate();
        if (thread_mgr_) {
          ActivateCore(core_);
        }
      }
    }
    switching_ = false;
  }

  // `core` is not a reference, because the core and the thread manager have to
  // be kept until the core returns.
  HRESULT ActivateCore(CorePtr core) {
    const wil::com_ptr_nothrow<ITfThreadMgr> thread_mgr = thread_mgr_;
    return core->ActivateEx(thread_mgr.get(), client_id_, flags_);
  }

  void StartTimer(UINT msec) {
    StopTimer();
    timer_id_ = ::SetTimer(nullptr, 0, msec, &TipShim::OnTimer);
    if (timer_id_ != 0) {
      timers_[timer_id_] = this;
    }
  }

  void StopTimer() {
    if (timer_id_ == 0) {
      return;
    }
    ::KillTimer(nullptr, timer_id_);
    timers_.erase(timer_id_);
    timer_id_ = 0;
  }

  static void CALLBACK OnTimer(HWND, UINT, UINT_PTR timer_id, DWORD) {
    // Keeps the object while switching, because Windows may release it.
    const auto it = timers_.find(timer_id);
    if (it == timers_.end()) {
      return;
    }
    const wil::com_ptr_nothrow<TipShim> self = it->second;
    self->StopTimer();
    self->SwitchCore();
  }

  // Windows calls OnTimer() in the thread that started the timer.
  static thread_local std::map<UINT_PTR, TipShim*> timers_;

  TipCoreLoader* const loader_;
  CorePtr core_;
  std::wstring core_name_;
  // Failed to be activated while the current core works. Not tried again.
  std::wstring failed_core_name_;

  // Not null while this object is active.
  wil::com_ptr_nothrow<ITfThreadMgr> thread_mgr_;
  TfClientId client_id_ = TF_CLIENTID_NULL;
  DWORD flags_ = 0;
  DWORD focus_cookie_ = TF_INVALID_COOKIE;
  bool switching_ = false;
  int deactivation_count_ = 0;
  UINT_PTR timer_id_ = 0;
};

thread_local std::map<UINT_PTR, TipShim*> TipShim::timers_;

}  // namespace

wil::com_ptr_nothrow<ITfTextInputProcessorEx> CreateTipShim(
    TipCoreLoader* loader) {
  return MakeComPtr<TipShim>(loader);
}

}  // namespace tsf
}  // namespace win32
}  // namespace mozc

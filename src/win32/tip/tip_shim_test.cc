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

#include <msctf.h>
#include <objbase.h>
#include <wil/com.h>
#include <windows.h>

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "base/win32/com.h"
#include "base/win32/com_implements.h"
#include "testing/gmock.h"
#include "testing/gunit.h"

namespace mozc {
namespace win32 {
namespace tsf {
namespace {

using ::testing::ElementsAre;
using ::testing::IsEmpty;

// What the fake cores have in common.
struct CoreEvents {
  std::vector<std::wstring> log;
  std::function<void()> on_activate;
  std::function<void()> on_deactivate;
  int live_cores = 0;
  bool released_while_running = false;
};

// A text service that records the calls from Windows.
class FakeCore final
    : public ComImplements<ComImplementsTraits, ITfTextInputProcessorEx> {
 public:
  FakeCore(std::wstring name, CoreEvents* events, HRESULT activate_result)
      : name_(std::move(name)),
        events_(events),
        activate_result_(activate_result) {
    ++events_->live_cores;
  }
  ~FakeCore() override {
    --events_->live_cores;
    events_->released_while_running |= running_;
  }

  STDMETHODIMP Activate(ITfThreadMgr* thread_mgr,
                        TfClientId client_id) override {
    return ActivateEx(thread_mgr, client_id, 0);
  }
  STDMETHODIMP ActivateEx(ITfThreadMgr* thread_mgr, TfClientId client_id,
                          DWORD flags) override {
    const HRESULT result = activate_result_;
    Run(L"activate " + name_ + L" " + std::to_wstring(client_id) + L" " +
            std::to_wstring(flags),
        events_->on_activate);
    return result;
  }
  STDMETHODIMP Deactivate() override {
    Run(L"deactivate " + name_, events_->on_deactivate);
    return S_OK;
  }

 private:
  void Run(std::wstring event, std::function<void()> callback) {
    CoreEvents* const events = events_;
    events->log.push_back(std::move(event));
    if (callback) {
      running_ = true;
      callback();
      if (!events->released_while_running) {
        running_ = false;
      }
    }
  }

  const std::wstring name_;
  CoreEvents* const events_;
  const HRESULT activate_result_;
  bool running_ = false;
};

class FakeLoader : public TipCoreLoader, public CoreEvents {
 public:
  std::wstring GetLatestCoreName() override { return latest; }
  wil::com_ptr_nothrow<ITfTextInputProcessorEx> CreateTextService(
      const std::wstring& core_name) override {
    if (core_name == missing) {
      return nullptr;
    }
    return MakeComPtr<FakeCore>(core_name, this,
                                core_name == broken ? E_FAIL : S_OK);
  }

  std::wstring latest = L"old";
  std::wstring missing;
  std::wstring broken;
};

class CompositionSink final
    : public ComImplements<ComImplementsTraits, ITfCompositionSink> {
 public:
  STDMETHODIMP OnCompositionTerminated(TfEditCookie, ITfComposition*) override {
    return S_OK;
  }
};

// Starts or ends a composition, as the IME does while the user is typing.
class CompositionSession final
    : public ComImplements<ComImplementsTraits, ITfEditSession> {
 public:
  CompositionSession(ITfContext* context,
                     wil::com_ptr_nothrow<ITfComposition>& composition)
      : context_(context), composition_(composition) {}

  STDMETHODIMP DoEditSession(TfEditCookie cookie) override {
    if (composition_) {
      const HRESULT result = composition_->EndComposition(cookie);
      composition_.reset();
      return result;
    }
    wil::com_ptr_nothrow<ITfRange> range;
    const auto insert = ComQuery<ITfInsertAtSelection>(context_);
    RETURN_IF_FAILED(insert->InsertTextAtSelection(cookie, TF_IAS_QUERYONLY,
                                                   nullptr, 0, &range));
    const auto compositions = ComQuery<ITfContextComposition>(context_);
    const auto sink = MakeComPtr<CompositionSink>();
    return compositions->StartComposition(cookie, range.get(), sink.get(),
                                          composition_.put());
  }

 private:
  wil::com_ptr_nothrow<ITfContext> context_;
  wil::com_ptr_nothrow<ITfComposition>& composition_;
};

class TipShimTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ASSERT_HRESULT_SUCCEEDED(
        ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    thread_mgr_ = ComCreateInstance<ITfThreadMgrEx>(CLSID_TF_ThreadMgr);
    ASSERT_NE(thread_mgr_, nullptr);
    ASSERT_HRESULT_SUCCEEDED(
        thread_mgr_->ActivateEx(&client_id_, TF_TMAE_NOACTIVATETIP));
    shim_ = CreateTipShim(&loader_);
  }

  void TearDown() override {
    shim_.reset();
    thread_mgr_->Deactivate();
    thread_mgr_.reset();
    ::CoUninitialize();
  }

  void Activate() {
    ASSERT_HRESULT_SUCCEEDED(
        shim_->ActivateEx(thread_mgr_.get(), client_id_, kFlags));
    loader_.log.clear();
  }

  // The user comes back to the application, and it handles its messages.
  void Focus(DWORD msec = 200) {
    ASSERT_HRESULT_SUCCEEDED(
        ComQuery<ITfThreadFocusSink>(shim_)->OnSetThreadFocus());
    HandleMessages(msec);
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

  std::wstring Activated(const std::wstring& name) const {
    return L"activate " + name + L" " + std::to_wstring(client_id_) + L" " +
           std::to_wstring(kFlags);
  }

  static constexpr DWORD kFlags = TF_TMAE_UIELEMENTENABLEDONLY;
  FakeLoader loader_;
  wil::com_ptr_nothrow<ITfThreadMgrEx> thread_mgr_;
  TfClientId client_id_ = TF_CLIENTID_NULL;
  wil::com_ptr_nothrow<ITfTextInputProcessorEx> shim_;
};

TEST_F(TipShimTest, SwitchesToNewCoreOnFocus) {
  Activate();
  Focus();
  EXPECT_THAT(loader_.log, IsEmpty());

  loader_.latest = L"new";
  Focus();
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate old", Activated(L"new")));

  loader_.log.clear();
  Focus();
  EXPECT_THAT(loader_.log, IsEmpty());
  EXPECT_HRESULT_SUCCEEDED(shim_->Deactivate());
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate new"));
}

TEST_F(TipShimTest, UsesNewCoreOnNextActivation) {
  Activate();
  shim_->Deactivate();
  loader_.latest = L"new";
  loader_.log.clear();
  EXPECT_HRESULT_SUCCEEDED(
      shim_->ActivateEx(thread_mgr_.get(), client_id_, kFlags));
  EXPECT_THAT(loader_.log, ElementsAre(Activated(L"new")));
  shim_->Deactivate();
}

TEST_F(TipShimTest, DoesNotSwitchWhileTyping) {
  wil::com_ptr_nothrow<ITfDocumentMgr> document;
  ASSERT_HRESULT_SUCCEEDED(thread_mgr_->CreateDocumentMgr(&document));
  wil::com_ptr_nothrow<ITfContext> context;
  TfEditCookie cookie = 0;
  ASSERT_HRESULT_SUCCEEDED(
      document->CreateContext(client_id_, 0, nullptr, &context, &cookie));
  ASSERT_HRESULT_SUCCEEDED(document->Push(context.get()));
  ASSERT_HRESULT_SUCCEEDED(thread_mgr_->SetFocus(document.get()));
  wil::com_ptr_nothrow<ITfComposition> composition;
  const auto session =
      MakeComPtr<CompositionSession>(context.get(), composition);
  HRESULT result = E_FAIL;
  ASSERT_HRESULT_SUCCEEDED(context->RequestEditSession(
      client_id_, session.get(), TF_ES_SYNC | TF_ES_READWRITE, &result));
  ASSERT_HRESULT_SUCCEEDED(result);
  ASSERT_NE(composition, nullptr);

  Activate();
  loader_.latest = L"new";
  Focus();
  EXPECT_THAT(loader_.log, IsEmpty());

  // The user finishes typing without leaving the application.
  ASSERT_HRESULT_SUCCEEDED(context->RequestEditSession(
      client_id_, session.get(), TF_ES_SYNC | TF_ES_READWRITE, &result));
  ASSERT_HRESULT_SUCCEEDED(result);
  HandleMessages(1500);
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate old", Activated(L"new")));
  shim_->Deactivate();
  document->Pop(TF_POPF_ALL);
}

TEST_F(TipShimTest, KeepsOldCoreUntilNewCoreIsInstalled) {
  Activate();
  loader_.latest = loader_.missing = L"new";
  Focus();
  EXPECT_THAT(loader_.log, IsEmpty());

  // The installer has put the file.
  loader_.missing.clear();
  Focus();
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate old", Activated(L"new")));
  shim_->Deactivate();
}

TEST_F(TipShimTest, ReturnsToOldCoreWhenNewCoreFails) {
  Activate();
  loader_.latest = loader_.broken = L"new";
  Focus();
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate old", Activated(L"new"),
                                       Activated(L"old")));
  loader_.log.clear();
  Focus();
  EXPECT_THAT(loader_.log, IsEmpty());

  // The user switches to another IME and comes back.
  shim_->Deactivate();
  loader_.log.clear();
  EXPECT_HRESULT_SUCCEEDED(
      shim_->ActivateEx(thread_mgr_.get(), client_id_, kFlags));
  EXPECT_THAT(loader_.log, ElementsAre(Activated(L"old")));
  shim_->Deactivate();
}

TEST_F(TipShimTest, StopsWhenDeactivatedBeforeSwitching) {
  Activate();
  loader_.latest = L"new";
  Focus(/*msec=*/0);
  shim_->Deactivate();
  shim_.reset();
  HandleMessages(200);
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate old"));
}

TEST_F(TipShimTest, StopsWhenReleasedWhileSwitching) {
  loader_.on_deactivate = [this] {
    if (shim_) {
      shim_->Deactivate();
      shim_.reset();
    }
  };
  Activate();
  loader_.latest = L"new";
  Focus();
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate old"));
}

TEST_F(TipShimTest, StartsWhenCoreIsInstalledAfterApplicationStarts) {
  loader_.missing = L"old";
  Activate();
  Focus();
  EXPECT_THAT(loader_.log, IsEmpty());

  loader_.missing.clear();
  Focus();
  EXPECT_THAT(loader_.log, ElementsAre(Activated(L"old")));
  loader_.log.clear();
  shim_->Deactivate();
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate old"));
}

// The cores may dispatch window messages, which may let Windows do this.
TEST_F(TipShimTest, WorksWhenReactivatedWhileDeactivating) {
  Activate();
  loader_.latest = L"new";
  loader_.on_deactivate = [this] {
    loader_.on_deactivate = nullptr;
    EXPECT_HRESULT_SUCCEEDED(
        shim_->ActivateEx(thread_mgr_.get(), client_id_, kFlags));
  };
  shim_->Deactivate();
  EXPECT_FALSE(loader_.released_while_running);
  shim_->Deactivate();
}

TEST_F(TipShimTest, WorksWhenReactivatedWhileActivating) {
  loader_.on_activate = [this] {
    loader_.on_activate = nullptr;
    EXPECT_HRESULT_SUCCEEDED(shim_->Deactivate());
    EXPECT_HRESULT_SUCCEEDED(
        shim_->ActivateEx(thread_mgr_.get(), client_id_, kFlags));
  };
  Activate();
  shim_->Deactivate();
  shim_.reset();
  // Windows does not have to call the shim any more.
  EXPECT_EQ(loader_.live_cores, 0);
}

TEST_F(TipShimTest, WorksWhenReactivatedWhileSwitching) {
  bool reactivated = false;
  loader_.on_deactivate = [&] {
    if (!reactivated) {
      reactivated = true;
      EXPECT_HRESULT_SUCCEEDED(shim_->Deactivate());
      EXPECT_HRESULT_SUCCEEDED(
          shim_->ActivateEx(thread_mgr_.get(), client_id_, kFlags));
    }
  };
  Activate();
  loader_.latest = L"new";
  Focus();
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate old", Activated(L"new")));
  loader_.log.clear();
  shim_->Deactivate();
  EXPECT_THAT(loader_.log, ElementsAre(L"deactivate new"));
}

}  // namespace
}  // namespace tsf
}  // namespace win32
}  // namespace mozc

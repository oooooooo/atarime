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

#include "converter/neural_converter.h"

#ifdef _WIN32
#include <windows.h>
#else  // _WIN32
#include <dlfcn.h>
#endif  // _WIN32

#include <algorithm>
#include <cstdint>
#include <cstdlib>  // For setenv().
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <thread>  // For hardware_concurrency().
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/strings/string_view.h"
#include "absl/synchronization/mutex.h"
#include "absl/synchronization/notification.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "base/file_util.h"
#include "base/japanese_util.h"
#include "base/strings/unicode.h"
#include "ggml-backend.h"
#include "llama.h"

#ifdef _WIN32
#include "base/win32/wide_char.h"
#endif  // _WIN32

namespace mozc {
namespace {

constexpr absl::string_view kModelFile = "zenz-v3.2-small.gguf";
#ifdef _WIN32
constexpr absl::string_view kGgmlFile = "ggml.dll";
constexpr absl::string_view kLlamaFile = "llama.dll";
#elif defined(__APPLE__)
constexpr absl::string_view kGgmlFile = "libggml.1.dylib";
constexpr absl::string_view kLlamaFile = "libllama.1.dylib";
#else   // _WIN32, __APPLE__
constexpr absl::string_view kGgmlFile = "libggml.so.1";
constexpr absl::string_view kLlamaFile = "libllama.so";
#endif  // _WIN32, __APPLE__

// Tags of the prompt, from
// https://github.com/azooKey/AzooKeyKanaKanjiConverter/blob/main/Docs/zenzai.md
constexpr char32_t kInputTag = U'\uEE00';
constexpr char32_t kOutputTag = U'\uEE01';
constexpr char32_t kPrecedingTextTag = U'\uEE02';
constexpr char32_t kFollowingTextTag = U'\uEE07';
constexpr char32_t kLastTag = U'\uEE0F';

// The length used by azooKey.
constexpr size_t kMaxSurroundingTextSize = 40;
// The number of tokens of the prompt and the conversion.
constexpr int kContextSize = 512;
constexpr int kMaxThreads = 4;

// Finds functions of a library, which stays loaded until the process ends.
class Library {
 public:
  explicit Library(const std::string& path) {
#ifdef _WIN32
    // The libraries used by this library are in the same directory.
    handle_ = ::LoadLibraryExW(win32::Utf8ToWide(path).c_str(), nullptr,
                               LOAD_WITH_ALTERED_SEARCH_PATH);
#else   // _WIN32
    handle_ = ::dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif  // _WIN32
  }

  template <typename Function>
  bool Find(const char* name, Function*& function) const {
    if (handle_ == nullptr) {
      return false;
    }
#ifdef _WIN32
    function = reinterpret_cast<Function*>(::GetProcAddress(handle_, name));
#else   // _WIN32
    function = reinterpret_cast<Function*>(::dlsym(handle_, name));
#endif  // _WIN32
    return function != nullptr;
  }

 private:
#ifdef _WIN32
  HMODULE handle_ = nullptr;
#else   // _WIN32
  void* handle_ = nullptr;
#endif  // _WIN32
};

struct LlamaFunctions {
  // Returns false if a function is not found.
  bool Load(const std::string& directory) {
    const Library llama(FileUtil::JoinPath(directory, kLlamaFile));
    const Library ggml(FileUtil::JoinPath(directory, kGgmlFile));
#define MOZC_FIND(library, name) library.Find(#name, name)
    return MOZC_FIND(ggml, ggml_backend_load_all_from_path) &&
           MOZC_FIND(llama, llama_batch_get_one) &&
           MOZC_FIND(llama, llama_context_default_params) &&
           MOZC_FIND(llama, llama_decode) && MOZC_FIND(llama, llama_free) &&
           MOZC_FIND(llama, llama_get_logits_ith) &&
           MOZC_FIND(llama, llama_get_memory) &&
           MOZC_FIND(llama, llama_init_from_model) &&
           MOZC_FIND(llama, llama_log_set) &&
           MOZC_FIND(llama, llama_memory_clear) &&
           MOZC_FIND(llama, llama_model_default_params) &&
           MOZC_FIND(llama, llama_model_free) &&
           MOZC_FIND(llama, llama_model_get_vocab) &&
           MOZC_FIND(llama, llama_model_load_from_file) &&
           MOZC_FIND(llama, llama_token_to_piece) &&
           MOZC_FIND(llama, llama_tokenize) &&
           MOZC_FIND(llama, llama_vocab_is_eog) &&
           MOZC_FIND(llama, llama_vocab_n_tokens);
#undef MOZC_FIND
  }

// A name cannot be declared in parentheses.
// NOLINTNEXTLINE(bugprone-macro-parentheses)
#define MOZC_DECLARE(name) decltype(::name)* name = nullptr
  MOZC_DECLARE(ggml_backend_load_all_from_path);
  MOZC_DECLARE(llama_batch_get_one);
  MOZC_DECLARE(llama_context_default_params);
  MOZC_DECLARE(llama_decode);
  MOZC_DECLARE(llama_free);
  MOZC_DECLARE(llama_get_logits_ith);
  MOZC_DECLARE(llama_get_memory);
  MOZC_DECLARE(llama_init_from_model);
  MOZC_DECLARE(llama_log_set);
  MOZC_DECLARE(llama_memory_clear);
  MOZC_DECLARE(llama_model_default_params);
  MOZC_DECLARE(llama_model_free);
  MOZC_DECLARE(llama_model_get_vocab);
  MOZC_DECLARE(llama_model_load_from_file);
  MOZC_DECLARE(llama_token_to_piece);
  MOZC_DECLARE(llama_tokenize);
  MOZC_DECLARE(llama_vocab_is_eog);
  MOZC_DECLARE(llama_vocab_n_tokens);
#undef MOZC_DECLARE
};

// Removes what has a special meaning in the prompt.
std::u32string ToPromptText(absl::string_view text) {
  std::u32string result;
  for (const char32_t c : Utf8AsChars32(text)) {
    if (kInputTag <= c && c <= kLastTag) {
      continue;
    }
    result += c == U' ' ? U'\u3000' : c;
  }
  return result;
}

std::string MakePrompt(absl::string_view reading,
                       absl::string_view preceding_text,
                       absl::string_view following_text) {
  // Only the line of the cursor.
  std::u32string preceding = ToPromptText(
      preceding_text.substr(preceding_text.find_last_of("\r\n") + 1));
  if (preceding.size() > kMaxSurroundingTextSize) {
    preceding.erase(0, preceding.size() - kMaxSurroundingTextSize);
  }
  const std::u32string following =
      ToPromptText(
          following_text.substr(0, following_text.find_first_of("\r\n")))
          .substr(0, kMaxSurroundingTextSize);
  std::u32string prompt;
  if (!preceding.empty()) {
    prompt += kPrecedingTextTag + preceding;
  }
  if (!following.empty()) {
    prompt += kFollowingTextTag + following;
  }
  prompt += kInputTag;
  prompt += ToPromptText(japanese_util::HiraganaToKatakana(reading));
  prompt += kOutputTag;
  return strings::Utf32ToUtf8(prompt);
}

}  // namespace

class NeuralConverter::Model {
 public:
  Model() = default;
  Model(const Model&) = delete;
  Model& operator=(const Model&) = delete;

  ~Model() {
    if (context_ != nullptr) {
      llama_.llama_free(context_);
    }
    if (model_ != nullptr) {
      llama_.llama_model_free(model_);
    }
  }

  void Load(const std::string& directory) {
    if (!LoadFiles(directory)) {
      LOG(WARNING) << "Neural conversion is not available: " << directory;
    }
    loaded_.Notify();
  }

  void Wait() const { loaded_.WaitForNotification(); }

  std::optional<std::string> Convert(const std::string& prompt,
                                     absl::Time deadline) {
    if (!loaded_.HasBeenNotified() || context_ == nullptr) {
      return std::nullopt;
    }
    absl::MutexLock lock(mutex_);
    deadline_ = deadline;

    // A token has at least one byte.
    std::vector<llama_token> tokens(prompt.size());
    const int prompt_size = llama_.llama_tokenize(
        vocab_, prompt.data(), prompt.size(), tokens.data(), tokens.size(),
        /*add_special=*/false, /*parse_special=*/false);
    // The conversion is usually shorter than the reading.
    const int max_size = 2 * prompt_size;
    if (prompt_size <= 0 || max_size > kContextSize) {
      return std::nullopt;
    }
    tokens.resize(prompt_size);

    llama_.llama_memory_clear(llama_.llama_get_memory(context_),
                              /*data=*/true);
    std::string result;
    for (int size = prompt_size; size <= max_size; ++size) {
      if (absl::Now() >= deadline ||
          llama_.llama_decode(
              context_,
              llama_.llama_batch_get_one(tokens.data(), tokens.size())) != 0) {
        return std::nullopt;
      }
      const float* logits = llama_.llama_get_logits_ith(context_, -1);
      const llama_token token =
          std::max_element(logits,
                           logits + llama_.llama_vocab_n_tokens(vocab_)) -
          logits;
      if (llama_.llama_vocab_is_eog(vocab_, token)) {
        return result;
      }
      char piece[64];
      const int piece_size = llama_.llama_token_to_piece(
          vocab_, token, piece, sizeof(piece), /*lstrip=*/0, /*special=*/false);
      if (piece_size < 0) {
        return std::nullopt;
      }
      result.append(piece, piece_size);
      tokens = {token};
    }
    return std::nullopt;
  }

 private:
  bool LoadFiles(const std::string& directory) {
#ifdef __APPLE__
    // Otherwise, llama.cpp compiles its programs for the GPU when it is loaded,
    // which took 26 seconds on GitHub Actions, although the GPU is not used.
    ::setenv("GGML_METAL_DEVICES", "0", /*overwrite=*/1);
#endif  // __APPLE__

    const std::string model_path = FileUtil::JoinPath(directory, kModelFile);
    if (!FileUtil::FileExists(model_path).ok() || !llama_.Load(directory)) {
      return false;
    }
    llama_.llama_log_set([](ggml_log_level, const char*, void*) {}, nullptr);
    llama_.ggml_backend_load_all_from_path(directory.c_str());

    // llama.cpp does not know the name of the pre-tokenizer in the model, which
    // is the one of GPT-2.
    llama_model_kv_override overrides[2] = {};
    std::strcpy(overrides[0].key, "tokenizer.ggml.pre");
    overrides[0].tag = LLAMA_KV_OVERRIDE_TYPE_STR;
    std::strcpy(overrides[0].val_str, "gpt-2");
    llama_model_params model_params = llama_.llama_model_default_params();
    model_params.kv_overrides = overrides;
    model_params.n_gpu_layers = 0;
    // A mapped file could not be replaced by the installer.
    model_params.load_mode = LLAMA_LOAD_MODE_NONE;
    model_ =
        llama_.llama_model_load_from_file(model_path.c_str(), model_params);
    if (model_ == nullptr) {
      return false;
    }
    vocab_ = llama_.llama_model_get_vocab(model_);

    llama_context_params context_params = llama_.llama_context_default_params();
    context_params.n_ctx = kContextSize;
    context_params.n_batch = kContextSize;
    context_params.n_ubatch = kContextSize;
    // Hyper-threads do not make it faster.
    const int cores = std::thread::hardware_concurrency() / 2;
    context_params.n_threads = std::clamp(cores, 1, kMaxThreads);
    context_params.n_threads_batch = context_params.n_threads;
    context_params.abort_callback = [](void* data) {
      return absl::Now() >= static_cast<const Model*>(data)->deadline_;
    };
    context_params.abort_callback_data = this;
    context_ = llama_.llama_init_from_model(model_, context_params);
    return context_ != nullptr;
  }

  absl::Notification loaded_;
  LlamaFunctions llama_;
  llama_model* model_ = nullptr;
  const llama_vocab* vocab_ = nullptr;
  absl::Mutex mutex_;
  // The variables below are used by one conversion at a time.
  llama_context* context_ = nullptr;
  absl::Time deadline_ = absl::InfiniteFuture();
};

NeuralConverter::NeuralConverter(std::string directory, absl::Duration timeout)
    : timeout_(timeout),
      model_(std::make_unique<Model>()),
      loader_([model = model_.get(), directory = std::move(directory)] {
        model->Load(directory);
      }) {}

NeuralConverter::~NeuralConverter() = default;

std::optional<std::string> NeuralConverter::Convert(
    absl::string_view reading, absl::string_view preceding_text,
    absl::string_view following_text) const {
  return model_->Convert(MakePrompt(reading, preceding_text, following_text),
                         absl::Now() + timeout_);
}

void NeuralConverter::Wait() const { model_->Wait(); }

}  // namespace mozc

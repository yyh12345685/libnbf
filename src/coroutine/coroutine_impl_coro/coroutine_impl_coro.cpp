#include "coroutine_impl_coro.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "common/logger.h"
#include "coroutine/coroutine_actor.h"
#include "coroutine/coroutine_release.h"
#include "coroutine/coroutine_impl_c/coroutine_actor_c.h"

namespace bdf {

LOGGER_CLASS_IMPL(logger_, CoroutineImplCoro);

CoroContextCoro::CoroContextCoro()
    : function(nullptr),
      function_data(nullptr),
      release(nullptr),
      owner(nullptr),
      status(Coroutine::kCoroutineReady) {
  stack.sptr = nullptr;
  stack.ssze = 0;
}

CoroutineImplCoro::CoroutineImplCoro() = default;

CoroutineImplCoro::~CoroutineImplCoro() {
  Release();
}

CoroContextCoro* CoroutineImplCoro::Cast(CoroContext* coro) {
  return dynamic_cast<CoroContextCoro*>(coro);
}

bool CoroutineImplCoro::CoroutineInit(
    CoroutineFunc func, void* data, CoroRelease* release,
    std::unordered_set<CoroContext*>& free_list, int coroutine_size,
    int stack_size) {
  if (coroutine_size < 0) {
    return false;
  }

  function_ = func;
  function_data_ = data;
  release_ = release;
  coroutine_size_ = coroutine_size;
  stack_size_ = stack_size > 0 ? stack_size : DEFAULT_STACK_SIZE;

  for (int index = 0; index < coroutine_size_; ++index) {
    CoroContext* coro = CoroutineNew(function_, function_data_, release_, stack_size_);
    if (!coro) {
      Release();
      free_list.clear();
      return false;
    }
    free_list.insert(coro);
  }
  return true;
}

void CoroutineImplCoro::Release() {
  running_ = nullptr;
  for (CoroContextCoro* coro : contexts_) {
    DestroyContext(coro);
  }
  contexts_.clear();
}

int CoroutineImplCoro::CoroutineSize() {
  return coroutine_size_;
}

bool CoroutineImplCoro::InitializeContext(CoroContextCoro* coro, int stack_size) {
  const size_t stack_words = static_cast<size_t>(std::max(stack_size, 1)) /
      sizeof(void*) + 1;
  if (!coro_stack_alloc(&coro->stack, static_cast<unsigned int>(stack_words))) {
    return false;
  }
  coro->owner = this;
  coro->status = Coroutine::kCoroutineReady;
  coro_create(&coro->context, &CoroutineImplCoro::RunCoroutine, coro,
              coro->stack.sptr, coro->stack.ssze);
  return true;
}

CoroContext* CoroutineImplCoro::CoroutineNew(
    CoroutineFunc func, void* data, CoroRelease* release, int stack_size) {
  const int actual_stack_size = stack_size > 0 ? stack_size :
      (stack_size_ > 0 ? stack_size_ : DEFAULT_STACK_SIZE);
  auto* coro = new CoroContextCoro;
  coro->function = func ? func : function_;
  coro->function_data = data ? data : function_data_;
  coro->release = release ? release : release_;
  coro->actor = new CoroutineActorc();
  if (!InitializeContext(coro, actual_stack_size)) {
    delete coro->actor;
    delete coro;
    return nullptr;
  }
  contexts_.insert(coro);
  return coro;
}

void CoroutineImplCoro::CoroutineStart(
    CoroContext* coro, CoroutineFunc func, void* data) {
  auto* context = Cast(coro);
  if (!context || running_) {
    return;
  }
  if (func) {
    context->function = func;
  }
  if (data) {
    context->function_data = data;
  }
  CoroutineResume(context);
}

bool CoroutineImplCoro::CoroutineResume(CoroContext* coro) {
  auto* context = Cast(coro);
  if (!context || running_ ||
      (context->status != Coroutine::kCoroutineReady &&
       context->status != Coroutine::kCoroutineSuspend)) {
    return false;
  }

  running_ = context;
  context->status = Coroutine::kCoroutineRunning;
  coro_transfer(&main_context_, &context->context);

  if (context->status == Coroutine::kCoroutineInvalid) {
    contexts_.erase(context);
    DestroyContext(context);
  }
  return true;
}

int CoroutineImplCoro::CoroutineStatus(CoroContext* coro) {
  auto* context = Cast(coro);
  return context ? context->status : Coroutine::kCoroutineInvalid;
}

void CoroutineImplCoro::CoroutineYield() {
  if (!running_) {
    return;
  }
  CoroContextCoro* current = running_;
  current->status = Coroutine::kCoroutineSuspend;
  running_ = nullptr;
  coro_transfer(&current->context, &main_context_);
}

CoroContext* CoroutineImplCoro::GetCurrentCoroutine() {
  return running_;
}

void CoroutineImplCoro::RunCoroutine(void* data) {
  auto* context = static_cast<CoroContextCoro*>(data);
  if (!context || !context->owner || !context->function) {
    std::abort();
  }
  context->function(context->function_data);
  context->status = Coroutine::kCoroutineInvalid;
  context->owner->running_ = nullptr;
  if (context->release) {
    context->release->ReleaseResource(context);
  }
  coro_transfer(&context->context, &context->owner->main_context_);
  std::abort();
}

void CoroutineImplCoro::DestroyContext(CoroContextCoro* coro) {
  if (!coro) {
    return;
  }
  coro_stack_free(&coro->stack);
  delete coro->actor;
  delete coro;
}

}  // namespace bdf

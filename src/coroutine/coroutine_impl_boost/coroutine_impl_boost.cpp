#include "coroutine_impl_boost.h"

#include <algorithm>
#include <cstdlib>

#include "coroutine/coroutine_impl_c/coroutine_actor_c.h"
#include "coroutine/coroutine_release.h"

namespace bdf {

LOGGER_CLASS_IMPL(logger_, CoroutineImplBoost);

CoroContextBoost::CoroContextBoost()
    : context(nullptr),
      stack(nullptr),
      stack_size(0),
      function(nullptr),
      function_data(nullptr),
      release(nullptr),
      owner(nullptr),
      status(Coroutine::kCoroutineReady) {}

CoroutineImplBoost::CoroutineImplBoost() = default;

CoroutineImplBoost::~CoroutineImplBoost() {
  Release();
}

CoroContextBoost* CoroutineImplBoost::Cast(CoroContext* coro) {
  return dynamic_cast<CoroContextBoost*>(coro);
}

bool CoroutineImplBoost::CoroutineInit(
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

void CoroutineImplBoost::Release() {
  running_ = nullptr;
  for (CoroContextBoost* coro : contexts_) {
    DestroyContext(coro);
  }
  contexts_.clear();
}

int CoroutineImplBoost::CoroutineSize() {
  return coroutine_size_;
}

bool CoroutineImplBoost::InitializeContext(CoroContextBoost* coro, int stack_size) {
  const std::size_t size = static_cast<std::size_t>(std::max(stack_size, 1));
  coro->stack = std::malloc(size);
  if (!coro->stack) {
    return false;
  }
  coro->stack_size = size;
  coro->owner = this;
  coro->status = Coroutine::kCoroutineReady;
  coro->context = boost_context::make_fcontext(
      static_cast<char*>(coro->stack) + size, size,
      &CoroutineImplBoost::RunCoroutine);
  return coro->context != nullptr;
}

CoroContext* CoroutineImplBoost::CoroutineNew(
    CoroutineFunc func, void* data, CoroRelease* release, int stack_size) {
  const int actual_stack_size = stack_size > 0 ? stack_size :
      (stack_size_ > 0 ? stack_size_ : DEFAULT_STACK_SIZE);
  auto* coro = new CoroContextBoost;
  coro->function = func ? func : function_;
  coro->function_data = data ? data : function_data_;
  coro->release = release ? release : release_;
  coro->actor = new CoroutineActorc();
  if (!InitializeContext(coro, actual_stack_size)) {
    delete coro->actor;
    std::free(coro->stack);
    delete coro;
    return nullptr;
  }
  contexts_.insert(coro);
  return coro;
}

void CoroutineImplBoost::CoroutineStart(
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

bool CoroutineImplBoost::CoroutineResume(CoroContext* coro) {
  auto* context = Cast(coro);
  if (!context || running_ ||
      (context->status != Coroutine::kCoroutineReady &&
       context->status != Coroutine::kCoroutineSuspend)) {
    return false;
  }

  running_ = context;
  context->status = Coroutine::kCoroutineRunning;
  boost_context::jump_fcontext(
      &main_context_, context->context, reinterpret_cast<intptr_t>(context));

  if (context->status == Coroutine::kCoroutineInvalid) {
    contexts_.erase(context);
    DestroyContext(context);
  }
  return true;
}

int CoroutineImplBoost::CoroutineStatus(CoroContext* coro) {
  auto* context = Cast(coro);
  return context ? context->status : Coroutine::kCoroutineInvalid;
}

void CoroutineImplBoost::CoroutineYield() {
  if (!running_) {
    return;
  }
  CoroContextBoost* current = running_;
  current->status = Coroutine::kCoroutineSuspend;
  running_ = nullptr;
  boost_context::jump_fcontext(&current->context, main_context_, 0);
}

CoroContext* CoroutineImplBoost::GetCurrentCoroutine() {
  return running_;
}

void CoroutineImplBoost::RunCoroutine(intptr_t data) {
  auto* context = reinterpret_cast<CoroContextBoost*>(data);
  if (!context || !context->owner || !context->function) {
    std::abort();
  }
  context->function(context->function_data);
  context->status = Coroutine::kCoroutineInvalid;
  context->owner->running_ = nullptr;
  if (context->release) {
    context->release->ReleaseResource(context);
  }
  boost_context::jump_fcontext(
      &context->context, context->owner->main_context_, 0);
  std::abort();
}

void CoroutineImplBoost::DestroyContext(CoroContextBoost* coro) {
  if (!coro) {
    return;
  }
  std::free(coro->stack);
  delete coro->actor;
  delete coro;
}

}  // namespace bdf

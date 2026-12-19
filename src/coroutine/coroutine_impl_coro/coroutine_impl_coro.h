#pragma once

#include <set>

#include "common/logger.h"
#include "coro.h"
#include "coroutine/coro_context.h"
#include "coroutine/coroutine.h"

namespace bdf {

class CoroutineImplCoro;

struct CoroContextCoro : public CoroContext {
  CoroContextCoro();

  coro_context context;
  coro_stack stack;
  CoroutineFunc function;
  void* function_data;
  CoroRelease* release;
  CoroutineImplCoro* owner;
  int status;
};

// Adapter around the bundled libcoro implementation. The scheduler owns one
// instance per service-handler thread and never moves a context between
// threads.
class CoroutineImplCoro : public Coroutine {
public:
  CoroutineImplCoro();
  ~CoroutineImplCoro() override;

  bool CoroutineInit(
      CoroutineFunc func, void* data, CoroRelease* release,
      std::unordered_set<CoroContext*>& free_list,
      int coroutine_size = DEFAULT_COROUTINE,
      int stack_size = 0) override;

  void Release() override;
  int CoroutineSize() override;
  CoroContext* CoroutineNew(
      CoroutineFunc func, void* data, CoroRelease* release,
      int stack_size = 0) override;
  void CoroutineStart(
      CoroContext* coro, CoroutineFunc func = nullptr,
      void* data = nullptr) override;
  bool CoroutineResume(CoroContext* coro) override;
  int CoroutineStatus(CoroContext* coro) override;
  void CoroutineYield() override;
  CoroContext* GetCurrentCoroutine() override;

private:
  LOGGER_CLASS_DECL(logger_);

  static void RunCoroutine(void* data);
  static CoroContextCoro* Cast(CoroContext* coro);
  bool InitializeContext(CoroContextCoro* coro, int stack_size);
  void DestroyContext(CoroContextCoro* coro);

  coro_context main_context_{};
  CoroContextCoro* running_ = nullptr;
  std::set<CoroContextCoro*> contexts_;
  int coroutine_size_ = 0;
  int stack_size_ = 0;
  CoroutineFunc function_ = nullptr;
  void* function_data_ = nullptr;
  CoroRelease* release_ = nullptr;
};

}  // namespace bdf

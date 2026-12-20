#pragma once

#include <set>

#include "boost_fcontext.h"
#include "common/logger.h"
#include "coroutine/coro_context.h"
#include "coroutine/coroutine.h"

namespace bdf {

class CoroutineImplBoost;

struct CoroContextBoost : public CoroContext {
  CoroContextBoost();

  boost_context::fcontext_t context;
  void* stack;
  std::size_t stack_size;
  CoroutineFunc function;
  void* function_data;
  CoroRelease* release;
  CoroutineImplBoost* owner;
  int status;
};

class CoroutineImplBoost : public Coroutine {
public:
  CoroutineImplBoost();
  ~CoroutineImplBoost() override;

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

  static void RunCoroutine(intptr_t data);
  static CoroContextBoost* Cast(CoroContext* coro);
  bool InitializeContext(CoroContextBoost* coro, int stack_size);
  void DestroyContext(CoroContextBoost* coro);

  boost_context::fcontext_t main_context_ = nullptr;
  CoroContextBoost* running_ = nullptr;
  std::set<CoroContextBoost*> contexts_;
  int coroutine_size_ = 0;
  int stack_size_ = 0;
  CoroutineFunc function_ = nullptr;
  void* function_data_ = nullptr;
  CoroRelease* release_ = nullptr;
};

}  // namespace bdf

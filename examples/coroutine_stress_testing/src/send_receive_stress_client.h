#pragma once

#include <atomic>

#include "task.h"

namespace bdf {

class ClientMgr;

class SendReceiveStressTask : public Task {
public:
  SendReceiveStressTask(ClientMgr& client_mgr, const std::atomic<bool>& stop_requested)
      : client_mgr_(client_mgr), stop_requested_(stop_requested) {}

  void OnTask(void*) override;

private:
  ClientMgr& client_mgr_;
  const std::atomic<bool>& stop_requested_;
};

}  // namespace bdf

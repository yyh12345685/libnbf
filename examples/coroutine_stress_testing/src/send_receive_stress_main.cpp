#include <atomic>
#include <vector>

#include "app/app.h"
#include "send_receive_stress_client.h"
#include "service/coroutine_service_handle.h"
#include "service/service_manager.h"

int main(int argc, char* argv[]) {
  std::atomic<bool> stop_requested{false};
  std::vector<bdf::SendReceiveStressTask> stress_tasks;
  bdf::Application<bdf::CoroutineServiceHandler> app;
  app.SetOnStop([&] {
    stop_requested.store(true, std::memory_order_relaxed);
    return 0;
  });
  app.SetOnAfterStart([&] {
    auto& service_manager = bdf::service::GetServiceManager();
    const auto count = service_manager.GetServiceHandleCount();
    stress_tasks.reserve(count);
    for (size_t i = 0; i < count; ++i) {
      stress_tasks.emplace_back(*app.GetClientMgr(), stop_requested);
    }
    // Each long-running task occupies one service thread's task queue.
    for (auto& task : stress_tasks) {
      service_manager.SendTaskToServiceHandle(&task);
    }
    return 0;
  });
  return app.AppRun(argc, argv);
}

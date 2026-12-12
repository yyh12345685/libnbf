#include "send_receive_stress_client.h"

#include "client/client_mgr.h"
#include "coroutine/coroutine_manager.h"
#include "message.h"

namespace {

bdf::EventMessage* SendHttp(bdf::ClientMgr* client_mgr) {
  auto* message = bdf::MessageFactory::Allocate<bdf::HttpMessage>();
  message->InitRequest("POST", true);
  message->http_info.headers.emplace("Content-Type", "text/html");
  message->http_info.url = "/oy?a=xx&b=yy";
  message->http_info.body = "HttpTest send receive.";
  return client_mgr->SendRecieve("http_test_client", message);
}

bdf::EventMessage* SendRapid(bdf::ClientMgr* client_mgr) {
  auto* message = bdf::MessageFactory::Allocate<bdf::RapidMessage>();
  message->body = "send recieve rapid.";
  return client_mgr->SendRecieve("rapid_test_client", message);
}

}  // namespace

void bdf::SendReceiveStressTask::OnTask(void*) {
  while (!stop_requested_.load(std::memory_order_relaxed)) {
    auto* http = SendHttp(&client_mgr_);
    if (http) {
      MessageFactory::Destroy(http);
    }

    auto* rapid = SendRapid(&client_mgr_);
    if (rapid) {
      MessageFactory::Destroy(rapid);
    }
    if (!http && !rapid) {
      CoroutineManager::GetScheduler()->CoroutineYield();
    }
  }
}

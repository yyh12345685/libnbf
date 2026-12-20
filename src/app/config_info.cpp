#include "app/config_info.h"
#include "common/ini_files.h"
#include "common/string_util.h"
#include "coroutine/coroutine.h"

namespace bdf{

LOGGER_CLASS_IMPL(logger_, ConfigInfo)

void ServiceConfig::Dump(std::ostream& os) const {
  os << "{\"type\": \"ServiceConfig\""
    << ", \"io_thread_count\": " << io_thread_count
    << ", \"service_handle_thread_count\": " << service_handle_thread_count
    << ", \"service_count\": " << service_count
    << ", \"coroutine_size\": " << coroutine_size
    << ", " << "\"coroutine_type\": " << coroutine_type
    << ", " << "\"coroutine_stack_size\": " << coroutine_stack_size
    << ", \"max_coroutine_size\": " << max_coroutine_size
    << ", \"client_send_queue_limit\": " << client_send_queue_limit
    << ", \"client_max_inflight\": " << client_max_inflight
    << ", \"services_config\": ";
    for(const auto& srv_conf:server_config){
      os << "{\"name\":"<< srv_conf.name
        << ", \"address\": " << srv_conf.address
        << "}";
    }
    os << ", \"router_file\": " << router_file
    << ", \"monitor_token_bucket\": " << monitor_token_bucket
    << ", \"monitor_queue_bucket\": " << monitor_queue_bucket
    << ", \"monitor_queue_size\": " << monitor_queue_size
    << "}";
}

std::ostream& operator << (std::ostream& os, const ServiceConfig& config) {
  config.Dump(os);
  return os;
}

void ClientRoutersConfig::Dump(std::ostream& os) const {
  os << "{\"type\": \"ClientRoutersConfig\",\"router\":";
  for (const auto& router : client_router_config) {
    os << "[\"name\":" << router.name
      << ", \"mapping\": " << router.mapping
      << ", \"sigle_send_sigle_recv\": " << router.sigle_send_sigle_recv
      << ",\"clients\":";
      for (const auto& cli: router.clients){
        os << "[\"heartbeat\":" << cli.heartbeat
          << "\"timeout\":" << cli.timeout
          << "\"single_addr_connect_count\":" << cli.single_addr_connect_count
          << "\"address\":"<<cli.address;
      
        os << "]";
      }
      os << "]";
  }
  os << "}";
}

std::ostream& operator << (std::ostream& os, const ClientRoutersConfig& config) {
  config.Dump(os);
  return os;
}

ConfigInfo::ConfigInfo() {
}

ConfigInfo::~ConfigInfo() {
}

int ConfigInfo::LoadConfig(const std::string& config_path){
  CIniFileS ini_config;
  if (!ini_config.Open(config_path.c_str())) {
    WARN(logger_, "open config file error,path:" << config_path);
    return -1;
  }

  if (0 != LoadServiceConfig(ini_config, &service_config_)) {
    return -2;
  }
  
  if (0 != LoadServicesConfig(
    ini_config, service_config_.service_count,service_config_.server_config)) {
    return -3;
  }

  if (0!= LoadRouterConfig(service_config_.router_file)){
    return -4;
  }

  if (0 != LoadApplicationConfig(ini_config)){
    return -5;
  }
  
  INFO(logger_, "config info" << *this);
  return 0;
}

int ConfigInfo::LoadServiceConfig(CIniFileS& ini, ServiceConfig* config){
  config->io_thread_count = ini.GetValueInt("io_service", "io_thread_count", 2);
  config->service_handle_thread_count = ini.GetValueInt("io_service", "service_handle_thread_count", 2);
  config->service_count = ini.GetValueInt("io_service", "services_count", 1);

  config->router_file = ini.GetValue("io_service", "router_file", "");

  // Read signed: coroutine_size is uint32_t, so a negative value used to
  // wrap to ~4e9 and abort in vector::resize.
  int coroutine_size = ini.GetValueInt("io_service", "coroutine_size", 512);

  config->monitor_file_name = ini.GetValue("io_service", "monitor_file", "");
  config->monitor_token_bucket = ini.GetValueInt("io_service", "monitor_token_bucket", 16);
  config->monitor_queue_bucket = ini.GetValueInt("io_service", "monitor_queue_bucket", 16);
  config->monitor_queue_size = ini.GetValueInt("io_service", "monitor_queue_size", 1024*512);

  // Reject values that crash later (modulo by zero in thread selection,
  // vector::resize with a huge size, bucket % 0 in the monitor).
  if (config->io_thread_count <= 0 || config->service_handle_thread_count <= 0) {
    ERROR(logger_, "io_thread_count and service_handle_thread_count must be > 0, got "
      << config->io_thread_count << "," << config->service_handle_thread_count);
    return -1;
  }
  if (coroutine_size <= 0 || coroutine_size > 100000) {
    ERROR(logger_, "coroutine_size must be in 1..100000, got " << coroutine_size);
    return -1;
  }
  config->coroutine_size = static_cast<uint32_t>(coroutine_size);
  config->coroutine_type = ini.GetValueInt("io_service", "coroutine_type", 0);
  if (config->coroutine_type != Coroutine::kCoroutineTypeC &&
      config->coroutine_type != Coroutine::kCoroutineTypeLibcoro &&
      config->coroutine_type != Coroutine::kCoroutineTypeBoost) {
    ERROR(logger_, "coroutine_type must be 0 (C), 1 (libcoro), or 2 (Boost), got "
      << config->coroutine_type);
    return -1;
  }
  config->coroutine_stack_size = ini.GetValueInt("io_service", "coroutine_stack_size");
  if (config->coroutine_stack_size < 0) {
    ERROR(logger_, "coroutine_stack_size must be >= 0, got "
      << config->coroutine_stack_size);
    return -1;
  }
  int max_coroutine_size = ini.GetValueInt("io_service", "max_coroutine_size",
    coroutine_size > 10000 ? coroutine_size : 10000);
  if (max_coroutine_size < coroutine_size) {
    ERROR(logger_, "max_coroutine_size must be >= coroutine_size, got " << max_coroutine_size);
    return -1;
  }
  config->max_coroutine_size = static_cast<uint32_t>(max_coroutine_size);
  int send_queue_limit = ini.GetValueInt("io_service", "client_send_queue_limit", 30000);
  if (send_queue_limit < 0) {
    ERROR(logger_, "client_send_queue_limit must be >= 0 (0 = unlimited), got " << send_queue_limit);
    return -1;
  }
  config->client_send_queue_limit = static_cast<uint32_t>(send_queue_limit);
  int max_inflight = ini.GetValueInt("io_service", "client_max_inflight", 3000);
  if (max_inflight < 0) {
    ERROR(logger_, "client_max_inflight must be >= 0 (0 = unlimited), got " << max_inflight);
    return -1;
  }
  config->client_max_inflight = static_cast<uint32_t>(max_inflight);
  return 0;
}

int ConfigInfo::LoadServicesConfig(CIniFileS& ini, int srv_cnt, std::vector<ServerConfig>& config) {
  if (srv_cnt < 1){
    return -1;
  }

  for (int idx = 0; idx < srv_cnt;idx++) {
    ServerConfig srv_config;
    std::string section("service");
    section.append(common::ToString(idx));
    srv_config.name = ini.GetValue(section.c_str(), "name", "");
    srv_config.address = ini.GetValue(section.c_str(), "address", "");
    config.push_back(srv_config);
  }
  
  return 0;
}

int ConfigInfo::LoadRouterConfig(const std::string& file_path){
  if (file_path.empty()){
    INFO(logger_, "not need RouterConfig.");
    return 0;
  }
  CIniFileS ini_config;
  if (!ini_config.Open(file_path.c_str())) {
    WARN(logger_, "open router config file error,path:" << file_path);
    return -1;
  }

  // Default 0: a router file without a [router] section used to create one
  // client with an empty address, and startup failed.
  int clients_cnt = ini_config.GetValueInt("router", "client_count", 0);
  if (clients_cnt < 0) {
    ERROR(logger_, "client_count must be >= 0, got " << clients_cnt);
    return -1;
  }
  for (int idx = 0; idx < clients_cnt;idx++) {
    std::string section("client");
    section.append(common::ToString(idx));
    ClientRouterConfig router;
    router.name  = ini_config.GetValue(section.c_str(), "name", "");
    router.mapping = ini_config.GetValue(section.c_str(), "mapping", "");
    router.sigle_send_sigle_recv = 
      ini_config.GetValueInt(section.c_str(), "sigle_send_sigle_recv", 0);
    int addr_cnt = ini_config.GetValueInt(section.c_str(), "address_count", 1);
    if (addr_cnt <= 0) {
      // An empty router makes every lookup do "idx % 0".
      ERROR(logger_, section << ": address_count must be > 0, got " << addr_cnt);
      return -1;
    }

    for (int jdx = 0; jdx < addr_cnt; jdx++) {
      ClientConfig client;
      client.single_addr_connect_count =
        ini_config.GetValueInt(section.c_str(), "single_addr_connect_count", 3);
      client.heartbeat = ini_config.GetValueInt(section.c_str(), "heartbeat_ms", 3000);
      client.timeout = ini_config.GetValueInt(section.c_str(), "timeout_ms", 100);
      std::string section1("address");
      section1.append(common::ToString(jdx));
      client.address = ini_config.GetValue(section.c_str(), section1.c_str(), "");
      if (client.address.empty() || client.single_addr_connect_count <= 0
        || client.timeout <= 0 || client.heartbeat < 0) {
        ERROR(logger_, section << "." << section1 << ": need a non-empty address,"
          " single_addr_connect_count > 0, timeout_ms > 0, heartbeat_ms >= 0");
        return -1;
      }
      router.clients.push_back(client);
    }
    client_routers_config_.client_router_config.push_back(router);
  }
  return 0;
}

int ConfigInfo::LoadApplicationConfig(CIniFileS& ini){
  return 0;
}

void ConfigInfo::Dump(std::ostream& os) const{
  os << "ServiceConfig:" << service_config_ << std::endl;
  os << "ClientRouterConfig:" << client_routers_config_ << std::endl;
}

std::ostream& operator << (std::ostream& os, const ConfigInfo& config){
  config.Dump(os);
  return os;
}

}

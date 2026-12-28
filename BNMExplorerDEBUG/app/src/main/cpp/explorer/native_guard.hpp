#pragma once
#include <atomic>
#include <string>

namespace native_guard {
extern thread_local bool server_thread;
extern std::atomic<bool> unity_paused;
bool reject_request(const std::string& path, const std::string& action);
std::string check_lua(const std::string& request,int& status);
}

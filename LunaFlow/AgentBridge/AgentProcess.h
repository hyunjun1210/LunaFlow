#pragma once
#include "AgentBridge/AgentConfig.h"
#include <windows.h>
#include <atomic>
#include <deque>
#include <filesystem>
#include <mutex>
#include <thread>

namespace LunaFlow {
// Own one hidden worker and keep network I/O off the editor thread.
class AgentProcess {
public:
    ~AgentProcess(){Cancel();}
    void Submit(const ModelConnection&,const Json& request);
    void Cancel();
    std::vector<Json> Poll();
    bool Busy() const {return busy_;}
private:
    void Publish(Json);
    std::mutex mutex_;
    std::deque<Json> events_;
    std::thread worker_;
    HANDLE process_=nullptr;
    std::atomic<bool> busy_{false},cancelled_{false};
};
}

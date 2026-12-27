#pragma once
#include "Core/Serialization.h"
#include <windows.h>
#include <functional>

namespace LunaFlow {
// One explicit, non-network editor endpoint per Windows user and login session.
// The render thread never waits for an external tool or accepts raw editor commands.
class McpPipe {
public:
    McpPipe()=default;
    McpPipe(const McpPipe&)=delete;
    McpPipe& operator=(const McpPipe&)=delete;
    ~McpPipe(){Close();}
    void Enable();
    void Close();
    bool Enabled()const{return pipe_!=INVALID_HANDLE_VALUE;}
    void Pump(const std::function<Json(const Json&)>& handle);
private:
    void Disconnect();
    HANDLE pipe_=INVALID_HANDLE_VALUE;
    bool connected_=false,replied_=false;
    ULONGLONG since_=0;
};
Json ContactEditor(const Json& tool);
}

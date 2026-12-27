#pragma once
#include "Core/Serialization.h"

namespace LunaFlow {
// One line of JSON-RPC per stdio message. A null reply is a notification.
class McpServer {
public:
    Json Dispatch(const Json& message);
private:
    bool initialized_=false,ready_=false;
};
}

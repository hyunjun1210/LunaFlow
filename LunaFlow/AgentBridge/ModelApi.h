#pragma once
#include "AgentBridge/AgentConfig.h"

namespace LunaFlow {
struct ModelHttpRequest {
    std::string host,path,headers,body;
    bool secure=false;
    int port=0;
};
ModelHttpRequest BuildHttpRequest(const ModelConnection&,const Json& request);
Json DecodeModelReply(const ModelConnection&,const Json& request,const Json& response);
Json RunModel(const ModelConnection&,const Json& request);
}

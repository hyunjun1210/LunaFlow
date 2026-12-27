#include "AgentBridge/McpProtocol.h"
#include "AgentBridge/ModelApi.h"
#include "AgentBridge/SceneRequest.h"
#include <fcntl.h>
#include <io.h>
#include <iostream>
#include <stdexcept>

namespace LunaFlow {
namespace {
void Emit(const Json& data){
    std::cout<<data.dump(-1,' ',false,Json::error_handler_t::replace)<<'\n'<<std::flush;
}
bool ReadLine(std::string& line){
    line.clear();char c;
    while(std::cin.get(c)){
        if(c=='\n')return true;
        if(line.size()<=1024*1024)line+=c;
    }
    return !line.empty();
}
int SingleRequest(std::string& line){
    ModelConnection c;
    Json event={{"status","failed"},{"message","The model returned an unexpected response. Check model compatibility."}};
    try{
        auto envelope=ReadBoundedJson(line);
        EraseString(line);
        const auto& r=envelope.at("request");
        event["requestId"]=r.at("requestId");event["sessionId"]=r.at("sessionId");
        c=ParseConnection(envelope.at("connection"));
        envelope.erase("connection");
        auto response=RunModel(c,r);c.ForgetKey();Emit(response);return 0;
    }catch(const std::runtime_error& e){
        // Only the adapter's bounded diagnostic, never raw response bodies, request data or headers.
        const std::string what=e.what();
        if(what.size()<=512&&(c.apiKey.empty()||what.find(c.apiKey)==std::string::npos))event["message"]=what;
    }catch(const std::exception&){ }
    EraseString(line);c.ForgetKey();Emit(event);return 1;
}
}
}
int main(int argc,char** argv){
    using namespace LunaFlow;
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
    std::ios_base::sync_with_stdio(false);std::cin.tie(nullptr);
    std::string line;
    if(argc==2&&std::string(argv[1])=="--request")return ReadLine(line)?SingleRequest(line):1;
    if(argc>2||(argc==2&&std::string(argv[1])!="--mcp"))return 2;
    McpServer server;
    while(ReadLine(line)){
        Json message;
        try{message=ReadBoundedJson(line);}
        catch(const std::exception&){
            Emit({{"jsonrpc","2.0"},{"id",nullptr},{"error",{{"code",-32700},{"message","Invalid or oversized JSON."}}}});
            continue;
        }
        try{
            auto reply=server.Dispatch(message);if(!reply.is_null())Emit(reply);
        }catch(const std::exception&){
            if(message.is_object()&&message.contains("id"))Emit({{"jsonrpc","2.0"},{"id",message.at("id")},{"error",{{"code",-32602},{"message","Invalid parameters."}}}});
        }
    }
    return 0;
}

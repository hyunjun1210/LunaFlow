#include "AgentBridge/McpPipe.h"
#include "AgentBridge/SceneRequest.h"
#include <sddl.h>
#include <stdexcept>
#include <vector>

namespace LunaFlow {
namespace {
constexpr DWORD Limit=768*1024;
constexpr DWORD ToolTimeout=10000;
struct Handle { HANDLE h=nullptr;~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);} };
std::wstring UserId(){
    Handle token;DWORD n=0;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token.h))throw std::runtime_error("Cannot read the current account.");
    GetTokenInformation(token.h,TokenUser,nullptr,0,&n);
    std::vector<unsigned char> data(n);
    if(!n||!GetTokenInformation(token.h,TokenUser,data.data(),n,&n))throw std::runtime_error("Cannot read the user SID.");
    LPWSTR ptr=nullptr;
    if(!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(data.data())->User.Sid,&ptr))throw std::runtime_error("Cannot identify this account.");
    std::wstring sid(ptr);LocalFree(ptr);return sid;
}
std::wstring PipeName(const std::wstring& sid){
    DWORD session=0;
    if(!ProcessIdToSessionId(GetCurrentProcessId(),&session))throw std::runtime_error("Cannot identify this Windows session.");
    return L"\\\\.\\pipe\\LunaFlow.Editor.v1."+sid+L"."+std::to_wstring(session);
}
DWORD Transfer(HANDLE file,bool send,void* data,DWORD size){
    Handle event{CreateEventW(nullptr,TRUE,FALSE,nullptr)};
    if(!event.h)throw std::runtime_error("Cannot allocate a local tool event.");
    OVERLAPPED op{};op.hEvent=event.h;
    DWORD bytes=0;
    if(send?WriteFile(file,data,size,&bytes,&op):ReadFile(file,data,size,&bytes,&op))return bytes;
    if(GetLastError()!=ERROR_IO_PENDING)throw std::runtime_error("LunaFlow disconnected. Check the MCP switch in Settings.");
    if(WaitForSingleObject(event.h,ToolTimeout)!=WAIT_OBJECT_0){
        CancelIoEx(file,&op);GetOverlappedResult(file,&op,&bytes,TRUE);
        throw std::runtime_error("The editor did not answer in time. Check its status before trying another edit.");
    }
    if(!GetOverlappedResult(file,&op,&bytes,FALSE))throw std::runtime_error("The local editor connection closed.");
    return bytes;
}
}
void McpPipe::Enable(){
    if(Enabled())return;
    const auto sid=UserId(),name=PipeName(sid);
    const auto sddl=L"D:P(A;;GA;;;"+sid+L")";
    PSECURITY_DESCRIPTOR sd=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(),SDDL_REVISION_1,&sd,nullptr))
        throw std::runtime_error("Cannot restrict MCP to this Windows user.");
    SECURITY_ATTRIBUTES attrs{sizeof(attrs),sd,FALSE};
    pipe_=CreateNamedPipeW(name.c_str(),PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_NOWAIT|PIPE_REJECT_REMOTE_CLIENTS,1,Limit,Limit,1000,&attrs);
    LocalFree(sd);
    if(!Enabled())throw std::runtime_error("Cannot enable MCP. Check that it is off in other LunaFlow windows.");
}
void McpPipe::Disconnect(){
    if(Enabled())DisconnectNamedPipe(pipe_);
    connected_=false;replied_=false;
}
void McpPipe::Close(){
    if(Enabled()){Disconnect();CloseHandle(pipe_);pipe_=INVALID_HANDLE_VALUE;}
}
void McpPipe::Pump(const std::function<Json(const Json&)>& handle){
    if(!Enabled())return;
    if(!connected_){
        if(!ConnectNamedPipe(pipe_,nullptr)){
            const auto error=GetLastError();
            if(error==ERROR_PIPE_LISTENING)return;
            if(error!=ERROR_PIPE_CONNECTED){Disconnect();return;}
        }
        connected_=true;since_=GetTickCount64();
    }
    DWORD avail=0;
    if(!PeekNamedPipe(pipe_,nullptr,0,nullptr,&avail,nullptr)||GetTickCount64()-since_>ToolTimeout||avail>Limit){
        Disconnect();return;
    }
    if(replied_||!avail)return;
    std::string bytes(avail,'\0');DWORD n=0;
    if(!ReadFile(pipe_,bytes.data(),avail,&n,nullptr)||!n){Disconnect();return;}
    bytes.resize(n);
    std::string output;
    try{
        auto result=handle(ReadBoundedJson(bytes,Limit));
        output=Json{{"value",std::move(result)}}.dump();
        if(output.size()>Limit)throw std::runtime_error("Result is too large. Request fewer joints.");
    }catch(const std::exception& e){
        output=Json{{"error",std::string(e.what()).substr(0,512)}}.dump(-1,' ',false,Json::error_handler_t::replace);
    }
    if(!WriteFile(pipe_,output.data(),static_cast<DWORD>(output.size()),&n,nullptr)||n!=output.size()){Disconnect();return;}
    replied_=true; // Wait for the client's close; early DisconnectNamedPipe discards unread data.
}
Json ContactEditor(const Json& tool){
    auto input=tool.dump();
    if(input.size()>Limit)throw std::runtime_error("The tool request is too large.");
    const auto name=PipeName(UserId());
    Handle handle;const auto start=GetTickCount64();
    do{
        handle.h=CreateFileW(name.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr);
        if(handle.h!=INVALID_HANDLE_VALUE)break;
        if(GetLastError()!=ERROR_PIPE_BUSY||!WaitNamedPipeW(name.c_str(),2000))break;
    }while(GetTickCount64()-start<3000);
    if(handle.h==INVALID_HANDLE_VALUE)throw std::runtime_error("Open LunaFlow and enable MCP in Settings > AI connections in the same Windows session.");
    DWORD mode=PIPE_READMODE_MESSAGE;
    if(!SetNamedPipeHandleState(handle.h,&mode,nullptr,nullptr))throw std::runtime_error("Unable to configure the editor connection.");
    if(Transfer(handle.h,true,input.data(),static_cast<DWORD>(input.size()))!=input.size())throw std::runtime_error("Editor request was not delivered.");
    std::string output(Limit,'\0');output.resize(Transfer(handle.h,false,output.data(),Limit));
    auto response=ReadBoundedJson(output,Limit);
    if(response.contains("error"))throw std::runtime_error(response["error"].get<std::string>());
    return response.at("value");
}
}

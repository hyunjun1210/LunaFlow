#include "AgentBridge/AgentProcess.h"
#include "AgentBridge/SceneRequest.h"
#include <stdexcept>

namespace LunaFlow {
namespace {
struct Handle {HANDLE h=nullptr;~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}HANDLE* Put(){return &h;}};
}
void AgentProcess::Publish(Json event){std::lock_guard<std::mutex> lock(mutex_);if(events_.size()<256)events_.push_back(std::move(event));}
std::vector<Json> AgentProcess::Poll(){std::lock_guard<std::mutex> lock(mutex_);std::vector<Json> result;while(!events_.empty()){result.push_back(std::move(events_.front()));events_.pop_front();}return result;}
void AgentProcess::Cancel(){
    cancelled_=true;
    {std::lock_guard<std::mutex> lock(mutex_);if(process_)TerminateProcess(process_,3);}
    if(worker_.joinable())worker_.join();busy_=false;
}
void AgentProcess::Submit(const ModelConnection& connection,const Json& request){
    if(busy_)throw std::runtime_error("The assistant is already working.");
    Cancel();Poll();cancelled_=false;
    connection.Validate(request.value("format","")=="lunaflow.models");
    const auto binary=AgentExecutable();
    if(!std::filesystem::is_regular_file(binary))throw std::runtime_error("Keep LunaFlowAgent.exe beside LunaFlow.exe.");
    const auto id=request.at("requestId"),session=request.at("sessionId");
    Json packet={{"connection",PrivateConnection(connection)}};
    if(request.value("format","")=="lunaflow.agent.request"){
        auto& summary=packet["request"]=Json::object();
        for(const auto* field:{"format","requestId","sessionId","agentId","prompt","language","conversationHistory"})
            if(request.contains(field))summary[field]=request.at(field);
        summary["scene"]=CompactScene(request);
    }else packet["request"]=request;
    auto input=packet.dump();
    if(input.size()>1024*1024){EraseString(input);throw std::runtime_error("Reduce the scene or conversation to fit the 1 MB request budget.");}
    input+='\n';busy_=true;
    try{
    worker_=std::thread([this,binary,input=std::move(input),id,session]() mutable {
        Handle ownedProcess;
        auto fail=[&](const std::string& message){Publish({{"requestId",id},{"sessionId",session},{"status","failed"},{"message",message}});};
        try{
            SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES),nullptr,TRUE};Handle read,write,childRead,childWrite;
            if(!CreatePipe(childRead.Put(),write.Put(),&security,0)||!CreatePipe(read.Put(),childWrite.Put(),&security,0))throw std::runtime_error("Cannot create model pipes.");
            SetHandleInformation(write.h,HANDLE_FLAG_INHERIT,0);SetHandleInformation(read.h,HANDLE_FLAG_INHERIT,0);
            // Only the two dedicated pipe ends may cross the process boundary.
            STARTUPINFOEXW info{};auto& startup=info.StartupInfo;
            startup.cb=sizeof(info);startup.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;startup.wShowWindow=SW_HIDE;
            startup.hStdInput=childRead.h;startup.hStdOutput=childWrite.h;startup.hStdError=childWrite.h;
            HANDLE inherited[]={childRead.h,childWrite.h};
            SIZE_T bytes=0;InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
            std::vector<unsigned char> storage(bytes);
            info.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
            if(!InitializeProcThreadAttributeList(info.lpAttributeList,1,0,&bytes))throw std::runtime_error("Cannot initialize worker handles.");
            PROCESS_INFORMATION process{};
            auto command=L"\""+binary.wstring()+L"\" --request";
            const bool started=UpdateProcThreadAttribute(info.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherited,sizeof(inherited),nullptr,nullptr)&&
                CreateProcessW(binary.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,binary.parent_path().c_str(),&startup,&process);
            DeleteProcThreadAttributeList(info.lpAttributeList);
            if(!started)throw std::runtime_error("Cannot start LunaFlowAgent.exe.");
            ownedProcess.h=process.hProcess;Handle thread;thread.h=process.hThread;
            {std::lock_guard<std::mutex> lock(mutex_);process_=ownedProcess.h;if(cancelled_)TerminateProcess(process_,3);}
            CloseHandle(childRead.h);childRead.h=nullptr;CloseHandle(childWrite.h);childWrite.h=nullptr;
            DWORD written=0;size_t offset=0;
            while(offset<input.size()){
                if(!WriteFile(write.h,input.data()+offset,static_cast<DWORD>(input.size()-offset),&written,nullptr)||written==0)throw std::runtime_error("model request pipe closed.");offset+=written;
            }
            EraseString(input);CloseHandle(write.h);write.h=nullptr; // One request per owned worker; EOF permits clean shutdown.
            std::string line;char chunk[4096];DWORD count=0;bool terminal=false;
            while(!cancelled_&&ReadFile(read.h,chunk,sizeof(chunk),&count,nullptr)&&count){
                for(DWORD i=0;i<count;++i){
                    if(chunk[i]=='\n'){
                        if(!line.empty()&&line.back()=='\r')line.pop_back();
                        auto event=Json::parse(line,nullptr,false);line.clear();
                        if(event.is_discarded()||!event.is_object()||event.value("requestId",Json())!=id||event.value("sessionId",Json())!=session)continue;
                        const auto state=event.value("status",std::string{});terminal|=state=="completed"||state=="failed";Publish(std::move(event));
                    }else {line+=chunk[i];if(line.size()>2*1024*1024)throw std::runtime_error("model output exceeds its size limit.");}
                }
            }
            if(!terminal&&!cancelled_)fail("The model worker exited without a response.");
            WaitForSingleObject(ownedProcess.h,2000);
            {std::lock_guard<std::mutex> lock(mutex_);if(WaitForSingleObject(ownedProcess.h,0)==WAIT_TIMEOUT)TerminateProcess(ownedProcess.h,3);process_=nullptr;}
        }catch(const std::exception& e){
            {std::lock_guard<std::mutex> lock(mutex_);if(process_){TerminateProcess(process_,3);process_=nullptr;}}
            if(!cancelled_)fail(e.what());
        }
        EraseString(input);busy_=false;
    });
    }catch(...){busy_=false;throw;}
}
}

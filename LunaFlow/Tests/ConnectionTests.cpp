#include "App/EditorApp.h"
#include "AgentBridge/McpProtocol.h"
#include "AgentBridge/ModelApi.h"
#include "AgentBridge/SceneRequest.h"
#include "App/UiTheme.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_dx11.h"
#include "ImGuizmo.h"
#include <future>
#include <fstream>
#include <iostream>
#include <thread>
using namespace LunaFlow;
namespace fs=std::filesystem;
namespace {
int checks=0;
void Check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);++checks;}
template<class F> void RejectAt(F f,int line){try{f();}catch(const std::exception&){++checks;return;}throw std::runtime_error("Invalid input accepted at line "+std::to_string(line));}
#define Reject(...) RejectAt(__VA_ARGS__,__LINE__)
Json Step(const std::string& action,Json arguments,const std::string& target="selectedClip"){
    return {{"operation",action},{"targetRef",target},{"arguments",arguments}};
}
std::string Content(const ModelAsset& model){
    // Undo advances revision counters so old external proposals stay invalid.
    ModelAsset snapshot;snapshot.skeleton=model.skeleton;snapshot.clips=model.clips;snapshot.effects=model.effects;
    for(auto& clip:snapshot.clips)clip.revision=0;
    return EditStateFingerprint(snapshot);
}
Json Actions(){
    Json first=Step("duplicate_motion",{{"name","Test wave"}});first["resultRef"]="copy";
    return Json::array({first,Step("retime_motion",{{"duration",1.5}},"copy"),
        Step("create_particles",{{"preset","fire"},{"clipRef","copy"}},"selectedBone"),
        Step("preview_motion",{{"play",false},{"time",.2}},"copy")});
}
void ProviderTests(){
    auto model=MakeCourierScene();model.source="private-name.fbx";
    auto r=DraftSceneEdit(model,0,10,-1,.1,"Wave","session",false);
    const auto scene=CompactScene(r);const auto payload=scene.dump();
    Check(payload.find("private-name")==std::string::npos&&payload.find("vertices")==std::string::npos&&
        payload.find("sourcePrompt")==std::string::npos,"Model payload includes private data");
    Check(scene.at("bones").size()==19&&scene.at("allowedOperations").size()==13,"Compact scene shape");
    Json packet={{"scene",scene},{"prompt","Wave"},{"language","en"},{"format","lunaflow.agent.request"},
                 {"requestId",r.at("requestId")},{"sessionId",r.at("sessionId")}};
    for(int i=0;i<static_cast<int>(ProviderId::Count);++i){
        ModelConnection c;c.provider=static_cast<ProviderId>(i);
        const auto& p=Provider(c.provider);c.port=p.port;c.model="fixture";
        if(!p.Local())c.apiKey="sample-key-only-for-tests";
        auto http=BuildHttpRequest(c,packet);
        Check(http.host==p.host&&http.port==c.port&&http.path==p.path,"Routing");
        Check(http.secure!=p.Local(),"HTTPS required except for loopback");
        Check(http.body.find("sample-key-only-for-tests")==std::string::npos,"Credential appeared in the message body");
        const auto data=Json::parse(http.body);
        Check(data.at("model")==c.model&&data.at("stream")==false,"Provider model settings");
        if(p.Local()){
            Check(http.host=="127.0.0.1"&&http.headers.find("Authorization")==std::string::npos,"Local request is credential-free");
            Check(data.at("response_format").at("type")=="json_schema"&&data.at("temperature")==0,"Constrained edit grammar");
            auto limited=packet;
            limited["scene"]["allowedOperations"]={"create_particles","update_particles","attach_effect","preview_motion"};
            const auto vfx=Json::parse(BuildHttpRequest(c,limited).body).at("response_format").dump();
            Check(vfx.find("create_particles")!=std::string::npos&&vfx.find("duplicate_motion")==std::string::npos,"Local schema respects the VFX scope");
            auto list=BuildHttpRequest(c,{{"format","lunaflow.models"}});
            Check(list.path=="/v1/models"&&list.body.empty(),"Local discovery is GET");
        }else{
            Check(http.headers.find(c.provider==ProviderId::Anthropic?"x-api-key: sample-key":"Bearer sample-key")!=std::string::npos,"Provider header");
            Reject([&]{BuildHttpRequest(c,{{"format","lunaflow.models"}});});
        }
        Json answer={{"summary","Retimed copy"},{"steps",Actions()}};
        const auto reply=[&](const std::string& value)->Json {
            if(c.provider==ProviderId::Anthropic)return {{"content",Json::array({{{"type","text"},{"text",value}}})}};
            return {{"choices",Json::array({{{"message",{{"content",value}}}}})}};
        };
        auto event=DecodeModelReply(c,packet,reply("~~~json\n"+answer.dump()+"\n~~~"));
        Check(event.at("status")=="completed"&&event.at("plan").at("steps").size()==4,"Decode normalized plan");
        auto edit=EditPlan{};edit.Begin(model,r,event.at("plan"));
        if(!p.Local())Reject([&]{DecodeModelReply(c,packet,reply(c.apiKey));});
        answer["requestId"]="old";Reject([&]{DecodeModelReply(c,packet,reply(answer.dump()));});
        Reject([&]{DecodeModelReply(c,packet,reply("invalid"));});
        c.apiKey="key\r\nUnwanted: data";Reject([&]{c.Validate();});
        c.apiKey.clear();c.port=70000;Reject([&]{c.Validate();});
    }
    ModelConnection local;local.provider=ProviderId::Ollama;local.port=11434;local.model="test:CLOUD";
    Reject([&]{local.Validate();});
    local.model="sk-private";Reject([&]{local.Validate();});
    Reject([]{ReadBoundedJson(std::string(70,'[')+std::string(70,']'));});
    Reject([]{ReadBoundedJson("[1]",2);});
    Reject([&]{NormalizeProposal(r,{{"steps",Json::array({Step("create_motion","not an object")})}});});
    Reject([&]{NormalizeProposal(r,{{"steps",Json::array()}});});
    auto stale=NormalizeProposal(r,{{"steps",Actions()}});
    model.skeleton.bones[9].bindLocal.translation.x+=.1f;
    Reject([&]{EditPlan{}.Begin(model,r,stale);});
}

Json Request(int id,const char* method,const Json& params=Json::object()){
    return {{"jsonrpc","2.0"},{"method",method},{"params",params},{"id",id}};
}
void ProtocolTests(){
    McpServer m;
    Check(m.Dispatch(Request(1,"tools/list")).contains("error"),"No uninitialized calls");
    const auto init=m.Dispatch(Request(2,"initialize",{{"protocolVersion","2025-11-25"}}));
    Check(init.at("result").at("protocolVersion")=="2025-11-25","Legacy negotiation");
    Check(m.Dispatch({{"jsonrpc","2.0"},{"method","notifications/initialized"}}).is_null(),"No notification output");
    Check(m.Dispatch(Request(3,"tools/list")).at("result").at("tools").size()==5,"Tools available");
    auto call=Request(4,"tools/call",{{"name","lunaflow_reference"},{"arguments",{{"topic","unity"}}}});
    Check(!m.Dispatch(call).at("result").at("isError").get<bool>(),"Offline reference");
    call["params"]["arguments"]["unknown"]=5;
    Check(m.Dispatch(call).at("result").at("isError")==true,"Additional arguments rejected");
    call["params"]["name"]="execute_file";
    Check(m.Dispatch(call).contains("error"),"Only published tools are callable");
    Json meta={{"io.modelcontextprotocol/protocolVersion","2026-07-28"},{"io.modelcontextprotocol/clientCapabilities",Json::object()}};
    Check(McpServer{}.Dispatch(Request(5,"server/discover",{{"_meta",meta}})).at("result").contains("supportedVersions"),"Stateless discovery");
    Check(McpServer{}.Dispatch(Request(6,"tools/list",{{"_meta",meta}})).at("result").at("tools").size()==5,"Stateless tools");
    meta["io.modelcontextprotocol/protocolVersion"]="unknown";
    Check(McpServer{}.Dispatch(Request(7,"tools/list",{{"_meta",meta}})).at("error").at("code")==-32022,"Version mismatch");
}
}
namespace LunaFlow {
struct EditorAppTestAccess {
    static Json Call(EditorApp& e,const char* name,Json args=Json::object()){
        const Json request={{"name",name},{"arguments",args}};
        auto response=std::async(std::launch::async,[request]{return ContactEditor(request);});
        while(response.wait_for(std::chrono::milliseconds(1))==std::future_status::timeout)e.PumpMcp();
        e.PumpMcp();return response.get();
    }
    static void Run(EditorApp& e){
        Check(!e.settings_.korean&&!e.ModelReady()&&!e.mcp_.Enabled()&&e.showCurves_,"Offline English first launch");
        Reject([&]{e.McpTool({{"name","lunaflow_get_scene"}});});
        e.mcp_.Enable();
        Reject([]{McpPipe other;other.Enable();});
        const auto scene=Call(e,"lunaflow_get_scene");
        Check(!scene.contains("key")&&scene.at("reviewRequired")==true,"No MCP credential exposure");
        auto pose=Call(e,"lunaflow_get_pose",{{"time",.17},{"bonePath",scene.at("selectedBonePath")}});
        Check(pose.at("joints").size()==1,"Live selected joint pose");
        Reject([&]{Call(e,"lunaflow_get_pose",{{"time",999}});});
        Reject([&]{Call(e,"lunaflow_get_pose",{{"bonePath","missing"}});});
        const auto before=Content(e.model_);
        const auto oldCount=e.model_.clips.size(),oldFx=e.model_.effects.size();
        Json draft={{"sceneToken",scene.at("sceneToken")},{"summary","Copy, retime and add fire"},{"steps",Actions()},{"dryRun",true}};
        auto invalid=draft;invalid["steps"].push_back(Step("delete_file",Json::object()));
        Reject([&]{Call(e,"lunaflow_edit",invalid);});
        invalid=draft;invalid["steps"].push_back(Step("rotate_bone_key",{{"time",0},{"bonePath","unknown"},{"rotationDegrees",{0,10,0}}}));
        Reject([&]{Call(e,"lunaflow_edit",invalid);});
        Check(Call(e,"lunaflow_edit",draft).at("state")=="validated"&&!e.mcpReview_.Pending(),"Dry run");
        draft["dryRun"]=false;
        const auto pending=Call(e,"lunaflow_edit",draft);
        Check(pending.at("state")=="pending_review"&&Content(e.model_)==before,"Review before mutation");
        Reject([&]{Call(e,"lunaflow_edit",draft);});
        e.DecideMcp(false);
        Check(Call(e,"lunaflow_edit_status",{{"editId",pending.at("editId")}}).at("state")=="rejected","Rejection visible");
        Call(e,"lunaflow_edit",draft);int bone=e.selectedBone_;e.SelectJoint(0);e.DecideMcp(true);
        Check(e.mcpReview_.state=="stale"&&Content(e.model_)==before,"Stale proposal discarded");
        Reject([&]{Call(e,"lunaflow_edit",draft);});
        e.SelectJoint(bone);Call(e,"lunaflow_edit",draft);e.DecideMcp(true);
        Check(e.mcpReview_.state=="applied"&&e.model_.clips.size()==oldCount+1&&e.model_.effects.size()==oldFx+1&&
              std::abs(PlaybackDuration(e.Clip())-1.5)<.001,"Reviewed MCP edit applied atomically");
        e.Undo();Check(Content(e.model_)==before&&!e.dirty_,"Single undo restores scene");
        Reject([&]{Call(e,"lunaflow_edit",draft);});
        e.Redo();Check(e.dirty_&&e.model_.clips.size()==oldCount+1,"Redo marks the scene unsaved");
        e.Undo();Check(Content(e.model_)==before&&!e.dirty_,"Undo returns to clean state");
        e.DisableMcp();Check(!e.mcp_.Enabled()&&!e.mcpReview_.Pending(),"Disconnect clears pending data");
    }
    static void Demo(EditorApp& e,const fs::path& root){
        e.projectPath_=root/"blocked.lunaflow";e.dirty_=true;
        Check(!e.SaveCurrentProject()&&!e.SaveCurrentProject(true),"Demo blocks both project saves");
        e.ExportCharacter();e.ExportSkeleton();e.ExportBake();e.ExportUnity();e.SaveMotion();e.ExportImage();
        Check(e.dirty_&&!fs::exists(e.projectPath_),"Demo export gate has no side effects");
    }
    static void SdkFixture(EditorApp& e){
        // Disposable, in-memory sample only. This mode exists solely in the test executable.
        e.mcp_.Enable();
        const auto before=Content(e.model_);
        std::cout<<"SDK_READY"<<std::endl;
        auto stop=GetTickCount64()+30000;
        bool reviewed=false;
        while(GetTickCount64()<stop){
            e.PumpMcp();
            if(!reviewed&&e.mcpReview_.Pending()){
                Check(Content(e.model_)==before,"An external SDK must wait for review");
                e.DecideMcp(false);
                reviewed=true;
                stop=GetTickCount64()+3000;
            }
            Sleep(2);
        }
        e.DisableMcp();
        Check(reviewed&&Content(e.model_)==before,"A rejected edit leaves the sample unchanged");
    }
    static void Local(EditorApp& e,int port,const std::string& model,bool live){
        e.connection_.provider=ProviderId::Ollama;e.connection_.port=port;e.connection_.model=model;
        const auto before=Content(e.model_);
        auto request=[&]{
            Check(e.SendAssistant("Duplicate the selected motion. Name the copy ShortWave."),"Spawn model worker");
            const auto stop=GetTickCount64()+(live?180000:15000);
            while(e.assistantActive_&&!e.modelReview_.Pending()&&GetTickCount64()<stop){e.PumpAssistant(.8f);Sleep(4);}
            if(e.error_||!e.modelReview_.Pending())throw std::runtime_error("No reviewable model proposal: "+e.status_);
            for(int i=0;i<6;++i)e.PumpAssistant(.8f);
            Check(Content(e.model_)==before&&!e.dirty_&&e.editPlan_.Completed()==0,"Model edit waits for approval");
        };
        if(!live){
            request();e.DecideModel(false);
            Check(Content(e.model_)==before&&!e.assistantActive_&&!e.modelReview_.Pending(),"Declined model edit leaves the scene intact");
            request();const auto previous=e.selectedBone_;e.SelectJoint(0);e.DecideModel(true);
            Check(e.error_&&Content(e.model_)==before&&!e.assistantActive_&&!e.modelReview_.Pending(),"Reject stale model edits");
            e.SelectJoint(previous);
        }
        request();
        const auto& steps=e.modelReview_.proposal.at("steps");
        Check(steps.size()==1&&steps.at(0).at("operation")=="duplicate_motion","Expected one duplication");
        if(live)Check(steps.at(0).at("arguments").at("name")=="ShortWave","Model did not use requested name");
        e.DecideModel(true);e.PumpAssistant(.8f);
        if(e.error_||e.assistantActive_||e.model_.clips.size()!=5)throw std::runtime_error("Local workflow failed: "+e.status_);
        if(live)Check(e.model_.clips.back().name=="ShortWave","Wrong name after applying reviewed edit");
        e.Undo();Check(before==Content(e.model_)&&!e.dirty_,"Local plan undoes once");
    }
};
}
int main(int argc,char** argv){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    try{
        ProviderTests();ProtocolTests();
        ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
        Check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)),"DX11 test device");
        ImGui::CreateContext();ImGui::GetIO().IniFilename=nullptr;ConfigureUiTheme();
        const auto root=fs::current_path()/"test-output"/(argc==2?"worker":"integration");
        const auto shaders=fs::path(LUNAFLOW_SOURCE_DIR)/"Rendering"/"Shaders";
        {
            EditorApp editor(nullptr,device.Get(),context.Get(),shaders,root/"test-only.json");
            if(argc==2&&std::string(argv[1])=="--sdk-fixture")EditorAppTestAccess::SdkFixture(editor);
            else if(argc==4&&std::string(argv[1])=="--live-local")EditorAppTestAccess::Local(editor,std::stoi(argv[2]),argv[3],true);
            else if(argc==2)EditorAppTestAccess::Local(editor,std::stoi(argv[1]),"fixture",false);
            else EditorAppTestAccess::Run(editor);
        }
        {
            EditorApp demo(nullptr,device.Get(),context.Get(),shaders,root/"demo-test-only.json",true);
            EditorAppTestAccess::Demo(demo,root);
        }
        ImGui::DestroyContext();CoUninitialize();
        std::cout<<"PASS "<<checks<<" connection and demo checks\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL ("<<checks<<") "<<e.what()<<"\n";return 1;}
}

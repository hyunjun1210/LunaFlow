#include "App/EditorApp.h"
#include "AgentBridge/SceneRequest.h"
#include "App/UiKit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cstring>

namespace LunaFlow {
namespace {
void HintText(const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text,UI::Quiet);ImGui::TextWrapped("%s",text);ImGui::PopStyleColor();
}
void DraftText(char* buffer,size_t count,const std::string& text){
    strncpy_s(buffer,count,text.c_str(),_TRUNCATE);
}
}
bool EditorApp::ModelReady()const{return !connection_.model.empty();}
void EditorApp::ClearConnectionDraft(){
    discovery_.Cancel();discovery_.Poll();SecureZeroMemory(draft_.key,sizeof(draft_.key));draft_={};
}
void EditorApp::OpenConnections(bool mcp){
    ClearConnectionDraft();draft_.show=true;draft_.mcp=mcp;
    draft_.provider=connection_.provider;draft_.port=connection_.port;draft_.remember=connection_.remember;
    DraftText(draft_.model,sizeof(draft_.model),ModelReady()?connection_.model:Provider(draft_.provider).suggestedModel);
}
void EditorApp::Connections(){
    auto& d=draft_;
    constexpr auto id="Connections###Connections";
    if(d.show){ImGui::OpenPopup(id);d.show=false;}
    if(!ImGui::IsPopupOpen(id))return;
    bool open=true;const auto space=ImGui::GetMainViewport()->WorkSize;
    const float panel=std::min(space.x*.94f,UiScale(544));
    ImGui::SetNextWindowSizeConstraints({panel,0},{panel,space.y*.94f});
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),ImGuiCond_Appearing,{.5f,.5f});
    if(ImGui::BeginPopupModal(T("AI 연결###Connections","AI connections###Connections"),&open,ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_AlwaysAutoResize)){
        const auto gap=ImGui::GetStyle().ItemSpacing;
        const float width=(ImGui::GetContentRegionAvail().x-gap.x)*.5f;
        for(int i=0;i<2;++i){
            if(i)ImGui::SameLine();
            bool useMcp=i==1;
            if(UI::IconButton(i?"##mcp-tab":"##api-tab",i?UI::Icon::Layers:UI::Icon::Key,
                    i?T("외부 에이전트","External agent"):T("편집기에서 직접 요청","Ask inside the editor"),useMcp==d.mcp,
                    i?T("외부 MCP","External MCP"):T("모델 API","Model API"),width,UI::Button::Surface)){
                d.mcp=useMcp;d.hint.clear();
            }
        }
        ImGui::Spacing();
        if(d.mcp)McpSetup();else ModelSetup();
        if(!d.hint.empty()){ImGui::Spacing();ImGui::TextWrapped("%s",d.hint.c_str());}
        if(ImGui::IsKeyPressed(ImGuiKey_Escape,false)&&!ImGui::IsAnyItemActive()){ImGui::CloseCurrentPopup();open=false;}
        ImGui::EndPopup();
    }
    if(!open||!ImGui::IsPopupOpen(id))ClearConnectionDraft();
}
void EditorApp::ModelSetup(){
    auto& d=draft_;
    for(const auto& event:discovery_.Poll()){
        if(event.at("requestId")!=d.query)continue;
        d.query.clear();
        if(event.at("status")=="failed")d.hint=event.value("message","Check your local server.");
        else if(event.contains("models")){
            d.models=event.at("models").get<std::vector<std::string>>();
            if(d.models.empty())d.hint=T("로컬 서버에 설치된 모델이 없습니다.","No locally installed models found.");
            else{
                if(!d.model[0])DraftText(d.model,sizeof(d.model),d.models.front());
                d.hint=T("드롭다운에서 설치된 모델을 고르세요.","Choose an installed model from the list.");
            }
        }
    }
    ImGui::SeparatorText(T("편집기 안에서 사용","IN THE EDITOR"));
    HintText(T("동작·파티클·도움말이 이 연결을 공유합니다. 일반 편집은 연결 없이 사용할 수 있습니다.",
        "Motion, particles and help share one connection. Editing works offline without a model."));
    ImGui::Spacing();
    ImGui::TextUnformatted(T("제공업체","Provider"));ImGui::SetNextItemWidth(-1);
    if(ImGui::BeginCombo("##model-provider",Provider(d.provider).name)){
        for(int i=0;i<static_cast<int>(ProviderId::Count);++i){
            const auto id=static_cast<ProviderId>(i);const auto& option=Provider(id);
            if(i==static_cast<int>(ProviderId::Ollama))ImGui::SeparatorText(T("이 PC","ON THIS PC"));
            if(ImGui::Selectable(option.name,d.provider==id)&&d.provider!=id){
                discovery_.Cancel();discovery_.Poll();d.models.clear();d.query.clear();
                SecureZeroMemory(d.key,sizeof(d.key));d.replaceKey=false;
                d.provider=id;d.port=option.port;d.hint.clear();d.remember=false;
                const bool current=ModelReady()&&id==connection_.provider;
                if(current){d.remember=connection_.remember;d.port=connection_.port;}
                DraftText(d.model,sizeof(d.model),current?connection_.model:option.suggestedModel);
            }
        }
        ImGui::EndCombo();
    }
    const auto& p=Provider(d.provider);
    if(p.Local()){
        ImGui::TextUnformatted(T("로컬 포트","Local port"));ImGui::SetNextItemWidth(UiScale(94));
        if(ImGui::InputInt("##model-port",&d.port,0,0)){
            discovery_.Cancel();d.models.clear();d.query.clear();d.hint.clear();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(discovery_.Busy());
        if(ImGui::Button(T("모델 찾기###FindModels","Find models###FindModels"))){
            ModelConnection local;local.provider=d.provider;local.port=d.port;
            try{
                d.query=NewClipId();d.models.clear();d.hint=T("모델 조회 중…","Looking for installed models…");
                discovery_.Submit(local,{{"format","lunaflow.models"},{"sessionId",d.query},{"requestId",d.query}});
            }catch(const std::exception& e){d.hint=e.what();d.query.clear();}
        }
        ImGui::EndDisabled();ImGui::SameLine();ImGui::TextDisabled("127.0.0.1");
    }else{
        ImGui::TextUnformatted(T("개인 API 키","Personal API key"));ImGui::SameLine();ImGui::TextDisabled("%s",p.host);
        if(d.provider==connection_.provider&&!connection_.apiKey.empty()&&!d.replaceKey){
            if(ImGui::Button(T("기존 키 교체","Replace key")))d.replaceKey=true;
            ImGui::SameLine();ImGui::TextDisabled("%s",T("연결된 키 사용","Using the current key"));
        }else{
            ImGui::PushID(static_cast<int>(d.provider));ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##model-key",T("API 키 붙여넣기","Paste API key"),d.key,sizeof(d.key),ImGuiInputTextFlags_Password|ImGuiInputTextFlags_NoUndoRedo|ImGuiInputTextFlags_CharsNoBlank);
            ImGui::PopID();
        }
    }
    ImGui::TextUnformatted(T("모델 ID","Model ID"));
    const float toggle=!d.models.empty()?ImGui::GetFrameHeight()+ImGui::GetStyle().ItemSpacing.x:0;
    ImGui::SetNextItemWidth(-1-toggle);
    ImGui::PushID(static_cast<int>(d.provider));
    ImGui::InputTextWithHint("##model-id",T("설치한 모델의 정확한 ID","Exact model ID"),d.model,sizeof(d.model),ImGuiInputTextFlags_CharsNoBlank);
    ImGui::PopID();
    if(!d.models.empty()){
        ImGui::SameLine();
        if(ImGui::ArrowButton("##choose-model",ImGuiDir_Down))ImGui::OpenPopup("Models");
        if(ImGui::BeginPopup("Models")){
            for(const auto& model:d.models)if(ImGui::Selectable(model.c_str(),model==d.model))DraftText(d.model,sizeof(d.model),model);
            ImGui::EndPopup();
        }
    }
    ImGui::Checkbox(T("Windows 자격 증명 관리자에 연결 저장","Remember in Windows Credential Manager"),&d.remember);
    if(p.Local())HintText(T("로컬 서버에만 전송합니다. 모델은 서버에서 직접 설치하세요. 클라우드 키는 사용하지 않습니다.",
        "Start the local server and load a model first. LunaFlow sends requests to this PC only, without a cloud key."));
    else HintText(T("전송할 때만 요청·최근 대화·장면 정보가 이 제공업체로 전달됩니다. 제공업체의 API 요금이 적용됩니다.",
        "Sending a request shares your prompt, recent chat and scene details with this provider. Your provider's API fees apply."));
    ImGui::Spacing();
    ImGui::BeginDisabled(assistantActive_||helpBot_.active);
    if(UI::IconButton("##use-model",UI::Icon::Check,T("요청을 보내지 않고 설정만 적용","Save without sending a request"),false,T("모델 사용","Use model"),UiScale(139),UI::Button::Accent)){
        ModelConnection c;c.provider=d.provider;c.port=d.port;c.remember=d.remember;c.model=d.model;
        if(!p.Local())c.apiKey=(connection_.provider==d.provider&&!d.replaceKey&&!connection_.apiKey.empty())?connection_.apiKey:std::string(d.key);
        try{
            c.Validate();
            if(c.remember||connection_.remember)SaveConnection(c);
            const bool reset=c.provider!=connection_.provider||c.model!=connection_.model||c.port!=connection_.port||c.apiKey!=connection_.apiKey;
            connection_.ForgetKey();connection_=std::move(c);showCurves_=false;ChatVisible()=true;
            if(reset){
                // Preserve unsent drafts when opening setup from a composer.
                std::string text(prompt_);auto effect=vfxAgent_.prompt;auto question=helpBot_.prompt;
                ClearAssistantHistory();DraftText(prompt_,sizeof(prompt_),text);vfxAgent_.prompt=effect;helpBot_.prompt=question;
            }
            vfxMode_=0;helpBot_.configured=true;
            status_=std::string(T("모델 설정됨 · ","Model set · "))+p.name;error_=false;ImGui::CloseCurrentPopup();
        }catch(const std::exception& e){c.ForgetKey();d.hint=e.what();}
    }
    if(ModelReady()){
        ImGui::SameLine();
        if(ImGui::Button(T("연결 해제 및 키 삭제","Disconnect and forget"))){
            try{
                if(connection_.remember)ForgetConnection();
                connection_.ForgetKey();connection_={};ClearAssistantHistory();
                helpBot_.configured=false;helpBot_.mode=1;status_=T("연결을 해제했습니다.","Model disconnected.");error_=false;
                ImGui::CloseCurrentPopup();
            }catch(const std::exception& e){d.hint=e.what();}
        }
    }
    ImGui::EndDisabled();
    if(assistantActive_||helpBot_.active)HintText(T("진행 중인 요청을 먼저 중지하세요.","Stop the current request before changing models."));
}
void EditorApp::McpSetup(){
    ImGui::SeparatorText(T("이 세션에서만 연결","THIS SESSION"));
    HintText(T("외부 AI 도구가 현재 장면과 관절 정보를 읽고 편집을 제안합니다. 변경 전 직접 검토합니다.",
               "Let an external assistant read the scene and pose and propose edits. Review each proposal before it changes the scene."));
    ImGui::Spacing();
    bool on=mcp_.Enabled();
    if(ImGui::Checkbox(T("이 PC에서 MCP 허용###EnableMcp","Enable MCP on this PC###EnableMcp"),&on)){
        try{if(on)mcp_.Enable();else DisableMcp();draft_.hint.clear();}
        catch(const std::exception& e){draft_.hint=e.what();}
    }
    if(mcp_.Enabled())ImGui::TextColored(UI::Mint,"%s",T("외부 요청 대기 중","Listening for local tools"));
    HintText(T("같은 Windows 사용자로 실행한 앱에 허용합니다. 앱을 종료하면 꺼집니다. 이 도구는 모델 키에 접근할 수 없습니다.",
               "Available to apps in this Windows login until you close LunaFlow. The tools cannot access API keys or save files."));
    ImGui::Spacing();ImGui::SeparatorText(T("클라이언트 설정","CLIENT SETUP"));
    HintText(T("설정을 복사해 사용하는 에이전트의 MCP 설정에 추가한 뒤 다시 연결하세요. 연결 방식은 stdio입니다.",
               "Add a local stdio server in your assistant, then reconnect. Paste a configuration or enter the command path and --mcp."));
    ImGui::Spacing();
    const auto path=AgentExecutable().u8string();
    const auto copy=[&](const char* label,const std::string& config){
        if(ImGui::Button(label)){ImGui::SetClipboardText(config.c_str());draft_.hint=T("클립보드에 복사했습니다.","Copied to clipboard.");}
    };
    copy(T("Codex 설정 복사","Copy Codex TOML"),"[mcp_servers.lunaflow]\ncommand = "+Json(path).dump()+"\nargs = [\"--mcp\"]\n");
    ImGui::SameLine();
    copy(T("JSON 설정 복사","Copy MCP JSON"),Json{{"mcpServers",{{"lunaflow",{{"command",path},{"args",Json::array({"--mcp"})}}}}}}.dump(2));
    ImGui::SameLine();copy(T("경로 복사","Copy path"),path);
    ImGui::Spacing();ImGui::SeparatorText(T("첫 요청","FIRST REQUEST"));
    ImGui::TextWrapped("%s",T("“LunaFlow에서 현재 동작을 복제하고 길이를 1.5초로 바꿔 줘.”",
          "“In LunaFlow, duplicate my selected motion and retime the copy to 1.5 seconds.”"));
    HintText(T("외부 AI의 데이터 처리 방식과 요금제가 적용됩니다.","Your external assistant's privacy settings and usage limits apply."));
}
}

#include "App/EditorApp.h"
#include "AgentBridge/SceneRequest.h"
#include "App/UiTheme.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

namespace LunaFlow {
namespace {
enum class StepIcon { Done,Failed,Stopped,Active,Pending };
void Icon(StepIcon icon){
    const float h=ImGui::GetTextLineHeight(),r=h*.32f,line=UiScale(1.6f);const ImVec2 p=ImGui::GetCursorScreenPos(),c{p.x+h*.5f,p.y+h*.5f};
    auto* draw=ImGui::GetWindowDrawList();const ImU32 muted=ImGui::GetColorU32(ImGuiCol_TextDisabled);
    switch(icon){
    case StepIcon::Done:{
        draw->AddCircleFilled(c,r+UiScale(1),ImGui::GetColorU32(ImVec4{.25f,.70f,.55f,1}));
        const ImVec2 check[]={{c.x-r*.5f,c.y},{c.x-r*.1f,c.y+r*.42f},{c.x+r*.55f,c.y-r*.4f}};draw->AddPolyline(check,3,IM_COL32_WHITE,line);break;}
    case StepIcon::Failed:{
        draw->AddCircleFilled(c,r+UiScale(1),ImGui::GetColorU32(ImVec4{.85f,.32f,.36f,1}));const float k=r*.45f;
        draw->AddLine({c.x-k,c.y-k},{c.x+k,c.y+k},IM_COL32_WHITE,line);draw->AddLine({c.x-k,c.y+k},{c.x+k,c.y-k},IM_COL32_WHITE,line);break;}
    case StepIcon::Stopped:draw->AddCircle(c,r,muted,0,line);draw->AddLine({c.x-r*.45f,c.y},{c.x+r*.45f,c.y},muted,line);break;
    case StepIcon::Active:{const float a=static_cast<float>(ImGui::GetTime())*6;draw->PathArcTo(c,r,a,a+IM_PI*1.4f,16);draw->PathStroke(ImGui::GetColorU32(ImVec4{.76f,.81f,.87f,1}),line);break;}
    case StepIcon::Pending:draw->AddCircle(c,r,muted,0,UiScale(1.2f));break;
    }
    ImGui::Dummy({h,h});ImGui::SameLine(0,ImGui::GetStyle().ItemInnerSpacing.x);
}
void MutedWrapped(const std::string& text){
    ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));ImGui::TextWrapped("%s",text.c_str());ImGui::PopStyleColor();
}
}
Json EditorApp::DraftEdit(const std::string& prompt) const{
    return DraftSceneEdit(model_,selectedClip_,selectedBone_,selectedEffect_,time_,prompt,sceneSession_,settings_.korean);
}
void EditorApp::FocusEdit(const PlanFocus& focus){
    for(size_t i=0;i<model_.clips.size();++i)if(model_.clips[i].id==focus.clipId)selectedClip_=static_cast<int>(i);
    if(!focus.effectId.empty()){
        for(size_t i=0;i<model_.effects.size();++i)if(model_.effects[i].id==focus.effectId)selectedEffect_=static_cast<int>(i);
        SelectTarget(Target::Effect);options_.showEffects=true;
    }else if(!focus.clipId.empty())SelectTarget(Target::Joint);
    for(size_t i=0;i<model_.skeleton.bones.size();++i)if(model_.skeleton.bones[i].path==focus.bonePath)selectedBone_=static_cast<int>(i);
    revealSelected_=true;editBone_=-1;editClip_=-1;nameClip_=-1;bindPose_=false;loop_=Clip().loop;SetTime(focus.time);playing_=focus.play;
}
void EditorApp::ClearAssistantHistory(){
    messages_.clear();prompt_[0]=0;vfxAgent_=VfxAgentState{};assistantVfx_=false;vfxMode_=-1;
    editPlan_=EditPlan{};assistantActivity_.clear();NewHelpConversation();
}
void EditorApp::NoteAssistantActivity(const std::string& text){
    if(!text.empty()&&(assistantActivity_.empty()||assistantActivity_.back()!=text)){assistantActivity_.push_back(text);(assistantVfx_?vfxAgent_.scroll:chatScroll_)=true;}
}
void EditorApp::AddAssistantReply(std::string text){AddAssistantMessage(false,text,assistantSource_);}
void EditorApp::CancelAssistant(){
    assistant_.Cancel();editPlan_.Cancel();assistantActive_=false;assistantRequest_=Json();modelReview_={};
}
void EditorApp::DecideModel(bool accept){
    if(!modelReview_.Pending())return;
    const bool stale=!assistantActive_||!editPlan_.Running()||modelReview_.token!=SceneToken()||
        mocap_.active||review_.active||Checking()||pendingSceneChange_||closeRequested_||fileQueued_;
    if(!accept||stale){
        CancelAssistant();
        error_=accept&&stale;
        status_=error_?T("장면이 변경되어 제안을 적용하지 않았습니다.","The scene changed. The proposal was discarded."):
            T("제안을 거절했습니다. 장면은 그대로입니다.","Declined. The scene is unchanged.");
        AddAssistantReply(status_);
    }else{
        modelReview_={};assistantStepTime_=0;
        status_=T("확인한 편집을 적용합니다.","Applying the reviewed edit.");
    }
}
bool EditorApp::SendAssistant(const std::string& text,bool vfx){
    if(mcpReview_.Pending()){status_=T("외부 편집 제안을 먼저 검토하세요.","Review the external edit first.");return false;}
    if(assistantActive_){status_=T("현재 AI 작업을 완료하거나 중지한 뒤 요청하세요.","Finish or stop the current AI task first.");return false;}
    if(!ModelReady()){OpenConnections();return false;}
    bool submitted=false;
    Try([&]{
        auto request=DraftEdit(text);
        if(vfx)request=VfxAgentRequest(std::move(request),vfxAgent_);
        else AddEditHistory(request,messages_);
        assistantSource_=Provider(connection_.provider).name;
        assistant_.Submit(connection_,request);assistantRequest_=std::move(request);assistantActive_=true;assistantVfx_=vfx;assistantUndoCaptured_=false;assistantElapsed_=0;assistantThought_=-1;editPlan_=EditPlan{};
        AddAssistantMessage(true,text,vfx?std::string("VFX"):std::string(ClipLabel(Clip())));
        status_=T("모델 응답을 기다리는 중입니다.","Waiting for the model.");
        assistantActivity_.clear();
        NoteAssistantActivity(vfx?T("현재 장면·효과 목록·VFX 대화를 요청에 담았습니다.","Packed the scene, effects and VFX conversation into the request."):T("현재 장면·뼈대·선택한 동작을 요청에 담았습니다.","Packed the scene, rig and selected motion into the request."));
        NoteAssistantActivity(status_);submitted=true;
    });
    return submitted;
}
void EditorApp::PumpAssistant(float deltaTime){
    if(assistantActive_)assistantElapsed_+=std::max(deltaTime,0.0f);
    for(auto& event:assistant_.Poll()){
        if(!assistantActive_||!assistantRequest_.is_object()||event.value("requestId",Json())!=assistantRequest_["requestId"]||event.value("sessionId",Json())!=assistantRequest_["sessionId"])continue;
        const auto state=event.value("status",std::string{}),message=event.value("message",std::string{});
        if(state=="running"){status_=message;NoteAssistantActivity(message);continue;}
        if(state=="failed"){status_=message;error_=true;AddAssistantReply(message);assistantActive_=false;continue;}
        if(state!="completed")continue;
        if(!event.contains("plan")||event["plan"].is_null()){
            AddAssistantReply(message);assistantActive_=false;status_=T("답변을 받았습니다. 편집 계획은 실행되지 않았습니다.","Reply received. No edit plan was executed.");continue;
        }
        Try([&]{
            editPlan_.Begin(model_,assistantRequest_,event["plan"]);AddAssistantReply(editPlan_.Summary());assistantStepTime_=0;
            if(editPlan_.Running()){
                // A valid plan can still be different from what the user meant.
                // Freeze this view until consent. The model cannot approve its own proposal.
                modelReview_={"","pending_review",SceneToken(),"",nullptr,std::move(event["plan"])};
                status_=editPlan_.Rebased()?T("현재 장면에서 다시 검증했습니다. 바뀔 내용을 확인하세요.",
                    "Revalidated against your latest edits. Check the proposed changes."):
                    T("변경할 내용을 확인하세요.","Review the proposed changes.");
                NoteAssistantActivity(status_);
            }
        });
        if(error_){ExplainPlanError();editPlan_.Cancel();AddAssistantReply(status_);assistantActive_=false;}
        else if(!editPlan_.Running())assistantActive_=false;
    }
    if(!assistantActive_||modelReview_.Pending()||!editPlan_.Running())return;
    assistantStepTime_-=std::min(deltaTime,.1f);if(assistantStepTime_>0)return;assistantStepTime_=.35f;
    Try([&]{
        std::shared_ptr<ModelAsset> snapshot;if(!assistantUndoCaptured_)snapshot=std::make_shared<ModelAsset>(model_);
        auto focus=editPlan_.Advance(model_);
        if(focus.changed){
            if(!assistantUndoCaptured_){
                UndoState state;state.clip=selectedClip_;state.scene=std::move(snapshot);PushUndo(std::move(state));assistantUndoCaptured_=true;
            }
            dirty_=true;
        }
        FocusEdit(focus);
        const auto& completed=editPlan_.Steps()[editPlan_.Completed()-1];status_=completed.description;
        if(!editPlan_.Running()){
            assistantActive_=false;AddAssistantReply(assistantUndoCaptured_?T("편집 단계를 모두 적용했습니다. Ctrl+Z로 이번 AI 작업을 되돌릴 수 있습니다.","All edit steps applied. Ctrl+Z undoes this AI task."):T("미리 보기 단계를 완료했습니다.","Preview steps completed."));
            if(!focus.play){SetTime(0);playing_=true;}
        }
    });
    if(error_){ExplainPlanError();editPlan_.Cancel();assistantActive_=false;AddAssistantReply(status_);}
}
void EditorApp::ExplainPlanError(){
    const std::string failed=T("작업 실패: ","Operation failed: ");
    if(status_.find(PlanRigChangedError)!=std::string::npos)
        status_=failed+T("AI가 작업하는 동안 캐릭터 뼈대가 바뀌어 계획을 적용하지 않았습니다. 같은 요청을 다시 보내세요.","The character rig changed while the AI was working, so nothing was applied. Send the request again.");
    else if(status_.find(PlanSceneEditedError)!=std::string::npos)
        status_=failed+T("AI가 단계를 적용하는 동안 장면을 직접 편집해 남은 단계를 멈췄습니다. 적용된 부분은 Ctrl+Z로 되돌릴 수 있습니다.","You edited the scene while AI steps were being applied, so the remaining steps were stopped. Ctrl+Z undoes the applied part.");
    else if(editPlan_.Rebased())
        status_+=T(" (기다리는 동안 장면이 바뀌어 이 계획을 현재 장면에 적용할 수 없습니다. 같은 요청을 다시 보내세요.)"," (The scene changed while waiting and this plan no longer fits it. Send the request again.)");
}
void EditorApp::AssistantProgress(){
    const float line=ImGui::GetTextLineHeight(),inset=line+ImGui::GetStyle().ItemInnerSpacing.x;
    if(assistantActive_&&editPlan_.Steps().empty()){
        // Placeholder assistant turn while waiting: breathing dot, shimmering label and the real
        // bridge stage. No percentage is invented before a plan with known steps exists.
        ImGui::TextColored({.41f,.79f,.70f,1},"LunaFlow");ImGui::SameLine();ImGui::TextDisabled("%s",assistantSource_.c_str());
        const ImVec2 p=ImGui::GetCursorScreenPos();const float pulse=.5f+.5f*std::sin(static_cast<float>(ImGui::GetTime())*3.2f);
        ImGui::GetWindowDrawList()->AddCircleFilled({p.x+line*.5f,p.y+line*.5f},line*(.20f+.10f*pulse),ImGui::GetColorU32(ImVec4{.48f,.84f,.75f,.55f+.45f*pulse}));
        ImGui::Dummy({line,line});ImGui::SameLine(0,ImGui::GetStyle().ItemInnerSpacing.x);
        ShimmerText(T("생각 중…","Thinking…"),{.45f,.55f,.54f,1},{.88f,1,.97f,1});
        ImGui::SameLine();ImGui::TextDisabled(T("%.0f초","%.0fs"),assistantElapsed_);
        ImGui::Indent(inset);
        if(!status_.empty())MutedWrapped(status_);
        if(assistantActivity_.size()>1&&ImGui::TreeNode("AiStatus",T("진행 단계 (%d)","Activity (%d)"),static_cast<int>(assistantActivity_.size()))){
            for(size_t i=0;i<assistantActivity_.size();++i){Icon(i+1<assistantActivity_.size()?StepIcon::Done:StepIcon::Active);MutedWrapped(assistantActivity_[i]);}
            ImGui::TreePop();
        }
        ImGui::Unindent(inset);ImGui::Spacing();
    }
    if(!editPlan_.Steps().empty()){
        const auto& steps=editPlan_.Steps();const size_t total=steps.size(),done=editPlan_.Completed();
        if(editPlan_.Running()){
            char label[128];std::snprintf(label,sizeof(label),T("편집 적용 중 %zu/%zu","Applying edits %zu/%zu"),std::min(done+1,total),total);
            ShimmerText(label,{.45f,.55f,.54f,1},{.88f,1,.97f,1});
        }
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram,ImVec4{.55f,.42f,.95f,1});
        ImGui::ProgressBar(static_cast<float>(done)/static_cast<float>(total),{-1,UiScale(4)},"");ImGui::PopStyleColor();
        bool activeShown=false;
        for(const auto& step:steps){
            StepIcon icon=StepIcon::Pending;
            if(step.state=="completed")icon=StepIcon::Done;else if(step.state=="failed")icon=StepIcon::Failed;else if(step.state=="cancelled")icon=StepIcon::Stopped;
            else if(editPlan_.Running()&&!activeShown){icon=StepIcon::Active;activeShown=true;}
            Icon(icon);if(icon==StepIcon::Pending)MutedWrapped(step.description);else ImGui::TextWrapped("%s",step.description.c_str());
        }
        ImGui::Separator();
    }
}
}

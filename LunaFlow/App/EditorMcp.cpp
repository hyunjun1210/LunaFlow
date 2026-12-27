#include "App/EditorApp.h"
#include "AgentBridge/SceneRequest.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "App/UiKit.h"
#include <cmath>
#include <stdexcept>
#include <map>

namespace LunaFlow {
std::string EditorApp::SceneToken() const{
    // Playback does not invalidate an edit. Project, selection, rig and authored data do.
    return sceneSession_+"."+EditStateFingerprint(model_)+"."+std::to_string(selectedClip_)+"."+
        std::to_string(selectedBone_)+"."+std::to_string(selectedEffect_);
}
Json EditorApp::McpTool(const Json& tool){
    if(!mcp_.Enabled())throw std::runtime_error("MCP access is off.");
    const auto name=tool.at("name").get<std::string>();
    const auto& args=tool.at("arguments");
    if(!args.is_object())throw std::runtime_error("Expected an arguments object.");
    if(name=="lunaflow_edit_status"){
        if(mcpReview_.id.empty()||args.at("editId")!=mcpReview_.id)throw std::runtime_error("Unknown or superseded edit ID.");
        return {{"editId",mcpReview_.id},{"state",mcpReview_.state},{"detail",mcpReview_.detail}};
    }
    if(name=="lunaflow_get_scene"){
        auto scene=CompactScene(DraftEdit("Inspect scene"));
        scene["sceneToken"]=SceneToken();
        scene["reviewRequired"]=true;scene["changesPending"]=mcpReview_.Pending()||modelReview_.Pending();
        scene["view"]=review_.active?"Preview":"Edit";
        return scene;
    }
    if(name=="lunaflow_get_pose"){
        const double t=args.value("time",time_);
        if(!std::isfinite(t)||t<0||t>PlaybackDuration(Clip()))throw std::runtime_error("Time is outside the selected clip.");
        const auto path=args.value("bonePath",std::string{});
        const auto pose=EvaluatePose(model_.skeleton,&Clip(),t);
        Json result={{"time",t},{"clipId",Clip().id},{"joints",Json::array()}};
        for(size_t i=0;i<model_.skeleton.bones.size();++i){
            const auto& joint=model_.skeleton.bones[i];
            if(!path.empty()&&path!=joint.path)continue;
            if(result["joints"].size()>=512)throw std::runtime_error("Choose a bonePath for this large rig.");
            const auto& world=pose.global.at(i);
            const auto& tr=pose.local.at(i);
            result["joints"].push_back({{"bonePath",joint.path},{"worldPosition",{world._41,world._42,world._43}},
               {"translation",{tr.translation.x,tr.translation.y,tr.translation.z}},{"scale",{tr.scale.x,tr.scale.y,tr.scale.z}},
               {"rotation",{tr.rotation.x,tr.rotation.y,tr.rotation.z,tr.rotation.w}}});
        }
        if(result["joints"].empty())throw std::runtime_error("The selected joint was not found.");
        return result;
    }
    if(name!="lunaflow_edit")throw std::runtime_error("Unsupported LunaFlow tool.");
    if(assistantActive_||mocap_.active||review_.active||Checking()||draggingBone_||gizmoWasUsing_||keyDrag_.moving||rangeDrag_.moving||
        closeRequested_||pendingSceneChange_||fileQueued_)throw std::runtime_error("Finish the active task and return to Edit before proposing changes.");
    if(mcpReview_.Pending())throw std::runtime_error("An earlier proposal is waiting for review.");
    const auto token=SceneToken();
    if(args.at("sceneToken")!=token)throw std::runtime_error("The scene or selection changed. Read the scene again.");
    const auto summary=args.at("summary").get<std::string>();
    if(summary.empty()||summary.size()>1024)throw std::runtime_error("Supply a short summary.");
    auto request=DraftEdit(summary);
    auto plan=NormalizeProposal(request,{{"summary",summary},{"steps",args.at("steps")}});
    EditPlan preflight;preflight.Begin(model_,request,plan);
    if(args.value("dryRun",false))return {{"state","validated"},{"steps",preflight.Steps().size()}};
    mcpReview_={NewClipId(),"pending_review",token,"Review this edit in LunaFlow.",std::move(request),std::move(plan)};
    return {{"state",mcpReview_.state},{"editId",mcpReview_.id},{"detail",mcpReview_.detail}};
}
void EditorApp::DisableMcp(){
    mcp_.Close();mcpReview_={};sceneSession_=NewClipId();
}
void EditorApp::DecideMcp(bool accept){
    auto& review=mcpReview_;
    if(!review.Pending())return;
    if(!accept){review.state="rejected";review.detail="Declined in the editor.";}
    else if(!mcp_.Enabled()||review.token!=SceneToken()||assistantActive_||mocap_.active||review_.active||Checking()||pendingSceneChange_){
        review.state="stale";review.detail="The target changed. Read the scene again.";
        status_=T("장면이 변경되어 제안을 적용하지 않았습니다.","Scene changed. Proposal dismissed.");error_=true;
    }else{
        Try([&]{
            // Execute on isolated animation data. Commit every step together or none at all.
            EditPlan edit;edit.Begin(model_,review.request,review.proposal);
            ModelAsset scratch;scratch.clips=model_.clips;scratch.skeleton=model_.skeleton;scratch.effects=model_.effects;
            bool changed=false;PlanFocus focus;
            while(edit.Running()){
                const auto next=edit.Advance(scratch);changed|=next.changed;
                if(!next.bonePath.empty())focus.bonePath=next.bonePath;
                if(!next.effectId.empty())focus.effectId=next.effectId;
                focus.clipId=next.clipId;focus.time=next.time;focus.play=next.play;
            }
            if(changed){
                UndoState undo;undo.clip=selectedClip_;undo.scene=std::make_shared<ModelAsset>(model_);PushUndo(std::move(undo));
                model_.clips.swap(scratch.clips);model_.effects.swap(scratch.effects);dirty_=true;
            }
            FocusEdit(focus);
            review.state="applied";review.detail="Applied "+std::to_string(edit.Completed())+" step(s).";
            status_=changed?T("MCP 편집 적용됨 · Ctrl+Z로 되돌리기","MCP edit applied · Ctrl+Z to undo"):T("동작 미리보기","Previewing motion");
        });
        if(error_){review.state="failed";review.detail="The editor could not apply this proposal.";}
    }
    review.request=nullptr;review.proposal=nullptr;
}
void EditorApp::ReviewEdit(){
    const bool direct=modelReview_.Pending();
    auto& review=direct?modelReview_:mcpReview_;
    constexpr auto id="Review edit###McpReview";
    if(!review.Pending()&&!ImGui::IsPopupOpen(id))return;
    if(!ImGui::IsPopupOpen(id)){
        if(ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)||ImGui::IsAnyItemActive()||mocap_.active)return;
        ImGui::OpenPopup(id);
    }
    const auto size=ImGui::GetMainViewport()->WorkSize;
    ImGui::SetNextWindowSize({std::min(size.x-UiScale(24),UiScale(568)),std::min(size.y-UiScale(36),UiScale(436))},ImGuiCond_Appearing);
    const char* title=direct?T("편집 제안 검토###McpReview","Review proposed edit###McpReview"):
        T("MCP 편집 검토###McpReview","Review MCP edit###McpReview");
    if(!ImGui::BeginPopupModal(title,nullptr,ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoResize))return;
    if(!review.Pending()){ImGui::CloseCurrentPopup();ImGui::EndPopup();return;}
    const auto& source=direct?assistantRequest_:review.request;
    if(direct){
        ImGui::TextWrapped("%s  ·  %s",assistantSource_.c_str(),T("적용하기 전에 대상과 값을 확인하세요.","Check targets and values before applying."));
        if(editPlan_.Rebased())ImGui::TextWrapped("%s",T("응답을 기다리는 동안 변경한 내용이 있습니다. 현재 장면에서 제안을 다시 검사했습니다.",
            "You edited the scene while waiting. The proposal was checked against your latest changes."));
    }else ImGui::TextWrapped("%s",T("외부 에이전트의 제안입니다. 아래 명령과 값을 확인하세요.","An external agent proposed these operations. Check the targets and values before applying."));
    ImGui::Spacing();
    ImGui::BeginChild("review-body",{0,-ImGui::GetFrameHeightWithSpacing()-UiScale(8)},ImGuiChildFlags_Borders);
    if(direct){
        ImGui::TextDisabled("%s",T("내 요청","Your request"));
        ImGui::TextWrapped("%s",source.at("prompt").get_ref<const std::string&>().c_str());
        ImGui::Spacing();
    }
    ImGui::TextDisabled("%s",T("에이전트 설명","Agent summary"));
    ImGui::TextWrapped("%s",review.proposal.at("summary").get_ref<const std::string&>().c_str());
    ImGui::Separator();
    // While a model was running the artist may have selected a different clip.
    // Show the original targets bound by EditPlan, not today's selection.
    const auto clipId=source.value("clipId","");
    const auto bonePath=source.value("selectedBonePath","");
    const auto effectId=source.value("selectedEffectId","");
    std::map<std::string,std::string> labels;
    for(const auto& clip:model_.clips)labels[clip.id]=ClipLabel(clip);
    for(const auto& effect:model_.effects)labels[effect.id]=effect.name;
    for(size_t i=0;i<model_.skeleton.bones.size();++i)labels[model_.skeleton.bones[i].path]=JointLabel(static_cast<int>(i));
    auto displayOf=[&](const std::string& key){return labels.count(key)?labels.at(key):key;};
    labels["selectedClip"]=displayOf(clipId);labels["selectedBone"]=displayOf(bonePath);
    ImGui::TextWrapped("%s  /  %s",labels["selectedClip"].c_str(),labels["selectedBone"].c_str());
    if(!effectId.empty()){
        labels["selectedEffect"]=displayOf(effectId);
        ImGui::TextWrapped("%s",labels["selectedEffect"].c_str());
    }
    const auto operation=[&](const std::string& op){
        if(op=="duplicate_motion")return T("동작 복제","Duplicate motion");
        if(op=="create_motion")return T("새 동작","Create motion");
        if(op=="retime_motion")return T("길이 변경","Change duration");
        if(op=="rename_motion")return T("동작 이름 바꾸기","Rename motion");
        if(op=="preview_motion")return T("미리보기","Preview motion");
        if(op=="create_sword_swing")return T("검 휘두르기","Create sword swing");
        if(op=="set_loop")return T("반복 설정","Set looping");
        if(op=="set_bone_key")return T("관절 키 설정","Set joint key");
        if(op=="rotate_bone_key")return T("관절 회전","Rotate joint");
        if(op=="aim_bone_key")return T("관절 방향 변경","Aim joint");
        if(op=="create_particles")return T("파티클 추가","Add particles");
        if(op=="update_particles")return T("파티클 수정","Edit particles");
        if(op=="attach_effect")return T("효과 부착","Attach effect");
        return op.c_str();
    };
    int n=0;
    for(const auto& step:review.proposal.at("steps")){
        ImGui::Spacing();
        const auto& op=step.at("operation").get_ref<const std::string&>();
        const auto& args=step.at("arguments");
        const auto target=step.at("targetRef").get<std::string>();
        const auto display=labels.count(target)?labels[target]:target;
        const auto name=args.contains("name")&&args.at("name").is_string()?args.at("name").get<std::string>():"";
        std::string detail=display;
        for(const char* key:{"bonePath","clipRef","preset","side"})if(args.contains(key)&&args.at(key).is_string())
            detail+="  ·  "+displayOf(args.at(key).get<std::string>());
        if(!name.empty())detail+="  →  "+name;
        if(args.contains("duration")&&args.at("duration").is_number())detail+="  ·  "+args.at("duration").dump()+" s";
        if(args.contains("time")&&args.at("time").is_number())detail+="  @  "+args.at("time").dump()+" s";
        if(args.contains("loop")&&args.at("loop").is_boolean())detail+=args.at("loop").get<bool>()?T("  ·  켜기","  ·  On"):T("  ·  끄기","  ·  Off");
        if(step.contains("resultRef")&&step.at("resultRef").is_string())
            labels[step.at("resultRef").get<std::string>()]=name.empty()?display:name;
        ImGui::PushID(++n);
        ImGui::TextColored(UI::Mint,"%d   %s",n,operation(op));
        ImGui::TextWrapped("%s",detail.c_str());
        const bool extra=std::any_of(args.begin(),args.end(),[](const auto& item){return item.is_object()||item.is_array();});
        if(extra)ImGui::SetNextItemOpen(true,ImGuiCond_Appearing);
        if(ImGui::TreeNodeEx("##details",ImGuiTreeNodeFlags_None,"%s",T("상세 값","Details"))){
            ImGui::TextWrapped("%s",step.dump(2).c_str());ImGui::TreePop();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    const bool reject=ImGui::Button(T("거절###RejectMcp","Decline###RejectMcp"),{UiScale(106),0})||ImGui::IsKeyPressed(ImGuiKey_Escape,false);
    ImGui::SameLine();ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(),ImGui::GetWindowWidth()-ImGui::GetStyle().WindowPadding.x-UiScale(142)));
    const bool accept=UI::IconButton("##apply-mcp",UI::Icon::Check,T("한 번에 적용","Apply as one edit"),false,T("적용","Apply edit"),UiScale(142),UI::Button::Accent);
    if(accept||reject){
        if(direct)DecideModel(accept&&!reject);
        else DecideMcp(accept&&!reject);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}
}

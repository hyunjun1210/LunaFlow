#include "App/EditorApp.h"
#include "App/UiKit.h"
#include "App/UiFonts.h"
#include <algorithm>
#include <cstdio>
#include <string_view>

namespace LunaFlow {
const char* EditorApp::JointLabel(int index) const {
    const auto& name=model_.skeleton.bones.at(index).name;
    if(!settings_.korean)return name.c_str();
    static constexpr std::pair<std::string_view,const char*> labels[]={
        {"rootnode","루트"},{"hips","골반"},{"spine","허리"},{"chest","가슴"},{"neck","목"},
        {"head","머리"},{"headtopend","정수리"},
        {"leftshoulder","왼쪽 어깨"},{"leftupperarm","왼쪽 위팔"},{"leftforearm","왼쪽 아래팔"},
        {"lefthand","왼손"},{"lefthandend","왼손 끝"},{"rightshoulder","오른쪽 어깨"},
        {"rightupperarm","오른쪽 위팔"},{"rightforearm","오른쪽 아래팔"},
        {"righthand","오른손"},{"righthandend","오른손 끝"},
        {"leftupperleg","왼쪽 허벅지"},{"leftlowerleg","왼쪽 종아리"},{"leftfoot","왼발"},
        {"lefttoes","왼쪽 발가락"},{"lefttoesend","왼쪽 발끝"},
        {"rightupperleg","오른쪽 허벅지"},{"rightlowerleg","오른쪽 종아리"},{"rightfoot","오른발"},
        {"righttoes","오른쪽 발가락"},{"righttoesend","오른쪽 발끝"}
    };
    const auto key=HumanoidName(model_.skeleton,index);
    for(const auto& label:labels)if(key==label.first)return label.second;
    return name.c_str();
}

void EditorApp::SelectNode(int bone){
    showShortChat_=false;
    const int object=ObjectForBone(model_,static_cast<uint32_t>(bone));
    if(!Checking()&&object>=0&&model_.objects[object].root==static_cast<uint32_t>(bone)){
        SelectTarget(Target::Object);
        selectedBone_=bone;revealSelected_=true;handleVisible_=true;showInspector_=true;
    }else SelectJoint(bone);
}

void EditorApp::SelectJoint(int bone){
    if(target_!=Target::Joint)SelectTarget(Target::Joint);
    selectedBone_=bone;selectedEffect_=-1;editBone_=-1;selectedKeyTime_=-1;
    revealSelected_=true;handleVisible_=true;
}

void EditorApp::PickClip(int index){
    FinishCheck(false);
    if(target_!=Target::Joint)SelectTarget(Target::Joint);
    selectedClip_=index;bindPose_=false;selectedKeyTime_=-1;editClip_=-1;nameClip_=-1;
    loop_=Clip().loop;SetTime(0);
}

void EditorApp::PreviewCheck(RigCheck type,int object,const char* label){
    if(Checking()&&check_.type==type&&check_.object==object){FinishCheck(false);return;}
    Try([&]{
        auto clip=RigCheckClip(model_,object,type,label);
        const auto oldTarget=Checking()?check_.previousTarget:target_;
        const auto oldTool=Checking()?check_.previousTool:tool_;
        playing_=false;draggingBone_=false;editBone_=-1;
        const int oldBone=Checking()?check_.previousBone:selectedBone_;
        const double oldKey=Checking()?check_.previousKey:selectedKeyTime_;
        const bool oldHandle=Checking()?check_.previousHandle:handleVisible_;
        if(target_!=Target::Joint)SelectTarget(Target::Joint);
        check_={std::move(clip),type,0,true,object,oldBone,oldKey,oldHandle,oldTarget,oldTool};
        const char* focus=type==RigCheck::Legs?"rightupperleg":type==RigCheck::Torso?"chest":"rightupperarm";
        for(const auto& track:check_.clip.tracks)if(HumanoidName(model_.skeleton,track.bone)==focus) {
            SelectJoint(static_cast<int>(track.bone));break;
        }
        // A preview owns neither the active clip nor the project's playback time.
        status_=T("리깅 점검 중  ·  클립 추가로 편집하거나 Esc로 원래 동작에 돌아갑니다.",
                  "Rig check  ·  Add clip to edit this motion or press Esc to return.");
    });
}

void EditorApp::FinishCheck(bool keep){
    if(!Checking())return;
    auto preview=std::move(check_);check_={};editBone_=-1;
    if(keep){
        auto& sample=preview.clip;
        const auto base=sample.name;
        auto used=[&](const auto& c){return c.name==sample.name;};
        for(int i=2;std::any_of(model_.clips.begin(),model_.clips.end(),used);++i)sample.name=base+" "+std::to_string(i);
        sample.id=NewClipId();sample.revision=0;
        UndoState state;state.clip=selectedClip_;state.scene=std::make_shared<ModelAsset>(model_);
        model_.clips.push_back(std::move(sample));
        PushUndo(std::move(state));dirty_=true;
        PickClip(static_cast<int>(model_.clips.size())-1);
        handleVisible_=false;
        SetTime(preview.time);
        libraryTab_=LibraryTab::Motions;selectLibraryTab_=true;
        status_=T("새 동작을 추가했습니다. Ctrl+Z로 취소할 수 있습니다.","Added a new motion. Press Ctrl+Z to undo.");
    }else{
        if(target_!=preview.previousTarget)SelectTarget(preview.previousTarget);
        tool_=preview.previousTool;
        if(preview.previousBone>=0&&preview.previousBone<static_cast<int>(model_.skeleton.bones.size())){
            selectedBone_=preview.previousBone;selectedKeyTime_=preview.previousKey;
            handleVisible_=preview.previousHandle;revealSelected_=true;
        }
        SetTime(time_);
        status_=T("원래 동작으로 돌아왔습니다.","Returned to the original clip.");
    }
}

void EditorApp::RigLibrary(int object){
    using namespace UI;
    if(target_==Target::Effect||!SupportsRigChecks(model_,object))return;
    const float room=ImGui::GetContentRegionAvail().x;
    const bool compactRows=ImGui::GetWindowHeight()<UiScale(342)&&room>=UiScale(108);
    if(compactRows){
        ImGui::Separator();
        ImGui::PushFont(UiFonts::regular,14);
    }else LineGap();
    Heading(T("리깅 점검","Rig check"));
    ImGui::BeginDisabled(assistantActive_||mocap_.active);
    int item=0;
    auto row=[&](RigCheck type,const char* label,const char* compact,const char* detail){
        if(compactRows&&(item++%2))ImGui::SameLine(0,UiScale(3));
        ImGui::PushID(static_cast<int>(type));
        const bool active=Checking()&&check_.type==type&&check_.object==object;
        const float w=compactRows?(room-UiScale(3))*.5f:room,h=ImGui::GetFrameHeight();
        const auto p=ImGui::GetCursorScreenPos();
        if(ImGui::Selectable("##check",active,0,{w,h}))PreviewCheck(type,object,label);
        auto* draw=ImGui::GetWindowDrawList();
        const ImU32 text=ImGui::GetColorU32(active?Mint:ImGui::GetStyleColorVec4(ImGuiCol_Text));
        const float inset=UiScale(compactRows?18.f:27.f);
        DrawIcon(draw,active?Icon::Close:Icon::Play,{p.x+UiScale(compactRows?8.f:11.f),p.y+h*.5f},UiScale(compactRows?12.f:15.f),text);
        const char* caption=compactRows&&ImGui::CalcTextSize(label).x>w-inset?compact:label;
        DrawLabel(draw,{p.x+inset,p.y},{p.x+w,p.y+h},caption,text);
        Tip(active?T("리깅 점검 끝내기  Esc","End rig check  Esc"):detail);
        ImGui::PopID();
    };
    row(RigCheck::Arms,T("팔 올리기","Arm raise"),T("팔","Arm"),T("오른팔과 왼팔을 번갈아 올립니다.","Raise each arm in turn."));
    row(RigCheck::Legs,T("무릎 굽히기","Knee lift"),T("무릎","Knee"),T("양쪽 무릎과 발목을 차례로 굽힙니다.","Bend the hips, knees and ankles."));
    row(RigCheck::Torso,T("몸통 돌리기","Torso turn"),T("몸통","Turn"),T("골반을 고정하고 허리와 가슴을 돌립니다.","Turn the spine and chest with the hips still."));
    row(RigCheck::Wave,T("손 흔들기","Wave"),T("손","Wave"),T("어깨부터 손목까지 이어지는 동작을 확인합니다.","Preview a wave from the shoulder to the wrist."));
    ImGui::EndDisabled();
    if(compactRows)ImGui::PopFont();
}
}

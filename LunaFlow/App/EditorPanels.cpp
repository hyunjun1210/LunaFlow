#include "App/EditorApp.h"
#include "Core/LimbIK.h"
#include "imgui.h"
#include "App/ContinuousInput.h"
#include "UiFonts.h"
#include "App/UiKit.h"
#include <cctype>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace LunaFlow {
// Manual layout so X/Y/Z always get equal widths; a stretch table derived its weights from the first frame's content and collapsed X.
static bool VectorRow(const char* label,const char* id,XMFLOAT3& value,float step,const char* format,bool positive=false) {
    bool changed=false;ImGui::PushID(id);
    const ImGuiStyle& style=ImGui::GetStyle();
    const float start=ImGui::GetCursorPosX(),avail=ImGui::GetContentRegionAvail().x;
    const float labelWidth=std::max(UiScale(48),ImGui::CalcTextSize(label).x+style.ItemSpacing.x);
    const float letterGap=UiScale(3),letterWidth=ImGui::CalcTextSize("X").x+letterGap;
    const float field=std::max(UiScale(24),(avail-labelWidth-3*letterWidth-2*style.ItemSpacing.x)/3);
    ImGui::AlignTextToFramePadding();ImGui::TextUnformatted(label);
    const ImVec4 colors[]={{.91f,.43f,.50f,1},{.53f,.78f,.47f,1},{.45f,.63f,.93f,1}};const char* axes[]={"X","Y","Z"};float* values=&value.x;
    const char* dot=std::strchr(format,'.');const float zero=.5f*std::pow(10.0f,-static_cast<float>(dot?std::atoi(dot+1):3));
    for(int i=0;i<3;++i){
        ImGui::SameLine(0,i?style.ItemSpacing.x:0);
        if(i==0)ImGui::SetCursorPosX(start+labelWidth);
        // Values that round to zero are shown as 0 instead of "-0.0"; the stored value only changes when edited.
        float shown=std::fabs(values[i])<zero?0.0f:values[i];
        ImGui::PushID(i);ImGui::TextColored(colors[i],"%s",axes[i]);ImGui::SameLine(0,letterGap);ImGui::SetNextItemWidth(field);
        if(ContinuousDragFloat("##v",&shown,step,positive?.001f:0,positive?10000.0f:0,format,positive?ImGuiSliderFlags_AlwaysClamp:0)){values[i]=shown;changed=true;}
        ImGui::PopID();
    }
    ImGui::PopID();return changed;
}
static std::string SearchText(std::string_view input){
    std::string key;
    for(unsigned char c:input)if(c!=' '&&c!='_'&&c!='-'&&c!='.')key+=static_cast<char>(std::tolower(c));
    return key;
}
// Keep visible labels within the current tree column. CalcTextSizeA leaves
// the remainder on a UTF-8 boundary. Tooltips still show the original path.
static std::string TreeLabel(const char* label,float width){
    if(ImGui::CalcTextSize(label).x<=width)return label;
    std::string value(label);
    if(value.rfind("Right",0)==0)value.replace(0,5,"R ");
    else if(value.rfind("Left",0)==0)value.replace(0,4,"L ");
    const float dots=ImGui::CalcTextSize("...").x;
    if(ImGui::CalcTextSize(value.c_str()).x<=width)return value;
    if(width<=dots)return {};
    const char* end=nullptr;
    ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(),width-dots,0,value.c_str(),nullptr,&end);
    value.resize(static_cast<size_t>(end-value.c_str()));
    return value+"...";
}

bool EditorApp::MatchesJoint(int bone,const std::string& query) const {
    const auto& item=model_.skeleton.bones[bone];
    return query.empty()||SearchText(item.name).find(query)!=std::string::npos||
        SearchText(JointLabel(bone)).find(query)!=std::string::npos||
        HumanoidName(model_.skeleton,bone).find(query)!=std::string::npos;
}

int EditorApp::JointPicker(const char* id,int current,int excludeObject){
    using namespace UI;
    const auto& bones=model_.skeleton.bones;
    const auto root=excludeObject>=0?static_cast<int>(model_.objects.at(excludeObject).root):-1;
    const auto allowed=[&](int index){
        if(root>=0)for(int i=index;i>=0;i=bones[i].parent)if(i==root)return false;
        return true;
    };
    const char* label=allowed(current)?JointLabel(current):T("관절 선택","Select joint");
    ImGui::SetNextWindowSizeConstraints({UiScale(238),0},{FLT_MAX,UiScale(362)});
    int picked=-1;
    if(ImGui::BeginCombo(id,label,ImGuiComboFlags_HeightLarge)){
        const bool opening=ImGui::IsWindowAppearing();
        if(opening){pickerFilter_[0]=0;pickerMatch_=0;ImGui::SetKeyboardFocusHere();}
        ImGui::SetNextItemWidth(-1);
        const bool submit=ImGui::InputTextWithHint("##filter",T("관절 이름 검색","Search joints"),pickerFilter_,sizeof(pickerFilter_),
            ImGuiInputTextFlags_EscapeClearsAll|ImGuiInputTextFlags_EnterReturnsTrue);
        const bool typed=ImGui::IsItemEdited()&&!submit;
        const int step=ImGui::IsItemActive()?ImGui::IsKeyPressed(ImGuiKey_DownArrow)-ImGui::IsKeyPressed(ImGuiKey_UpArrow):0;
        const auto query=SearchText(pickerFilter_);
        std::vector<int> matches;
        for(int i=0;i<static_cast<int>(bones.size());++i)if(allowed(i)&&MatchesJoint(i,query)){
            if(opening&&i==current)pickerMatch_=static_cast<int>(matches.size());
            matches.push_back(i);
        }
        const int count=static_cast<int>(matches.size());
        if(typed)pickerMatch_=0;
        if(count>0)pickerMatch_=(std::clamp(pickerMatch_,0,count-1)+count+step)%count;
        const float rowHeight=ImGui::GetFrameHeight();
        ImGui::BeginChild("##results",{0,std::clamp(count,1,10)*(rowHeight+ImGui::GetStyle().ItemSpacing.y)});
        if(!count)Caption(T("검색 결과 없음","No results"));
        for(int row=0;row<count;++row){
            const auto index=matches[row];
            ImGui::PushID(index);
            const bool active=row==pickerMatch_;
            const auto text=TreeLabel(JointLabel(index),ImGui::GetContentRegionAvail().x);
            if(ImGui::Selectable(text.c_str(),active,0,{0,rowHeight})||(active&&submit))picked=index;
            if(active&&(opening||typed||step))ImGui::SetScrollHereY(.5f);
            Tip(bones[index].path.c_str());
            ImGui::PopID();
        }
        ImGui::EndChild();
        if(picked>=0)ImGui::CloseCurrentPopup();
        ImGui::EndCombo();
    }
    return picked;
}

void EditorApp::SceneTree() {
    using namespace UI;
    const float h=ImGui::GetFrameHeight(),gap=ImGui::GetStyle().ItemSpacing.x;
    const float input=ImGui::GetContentRegionAvail().x-h-gap;
    ImGui::SetNextItemWidth(std::max(1.f,input));
    if(focusSceneSearch_){ImGui::SetKeyboardFocusHere();focusSceneSearch_=false;}
    const bool submit=ImGui::InputTextWithHint("##joint-filter",T("장면에서 찾기","Search scene"),boneFilter_,sizeof(boneFilter_),
        ImGuiInputTextFlags_EscapeClearsAll|ImGuiInputTextFlags_EnterReturnsTrue|ImGuiInputTextFlags_AutoSelectAll);
    const bool searching=ImGui::IsItemActive();
    const bool typed=ImGui::IsItemEdited()&&!submit;
    if(typed)sceneMatch_=0;
    Tip(T("장면 검색  Ctrl+F\n관절 이름으로 찾아 ↑ ↓로 이동하고 Enter로 선택합니다.",
          "Search scene  Ctrl+F\nUse Up / Down to browse and Enter to select a joint."));
    ImGui::SameLine();
    if(*boneFilter_){
        if(IconButton("##clear-filter",Icon::Close,T("검색 지우기","Clear search")))boneFilter_[0]=0;
    }else{
        ImGui::BeginDisabled(Checking());
        if(IconButton("##add-to-scene",Icon::Add,T("오브젝트 또는 효과 추가","Add object or effect")))ImGui::OpenPopup("scene-add");
        if(ImGui::BeginPopup("scene-add")){AddActions();ImGui::EndPopup();}
        ImGui::EndDisabled();
    }
    const bool compact=ImGui::GetContentRegionAvail().x<UiScale(197);
    if(compact)ImGui::PushFont(UiFonts::regular,14);
    ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing,UiScale(compact?7.f:12.f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2{UiScale(3),UiScale(3)});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2{UiScale(4),UiScale(2)});
    std::vector<const SceneObject*> objects(model_.skeleton.bones.size());
    for(const auto& object:model_.objects)if(object.root<objects.size())objects[object.root]=&object;
    auto label=[&](int index){
        const auto* object=objects[index];
        if(!object||object->name.empty())return JointLabel(index);
        if(object->name=="DefaultCharacter")return T("기본 캐릭터","Default character");
        return object->name.c_str();
    };
    auto choose=[&](int index){
        SelectNode(index);
        if(target_==Target::Joint)options_.skeleton=true;
    };
    ImGui::BeginChild("nodes",{0,0});
    std::vector<std::vector<int>> children(model_.skeleton.bones.size());std::vector<int> roots;
    for(size_t i=0;i<model_.skeleton.bones.size();++i){const int parent=model_.skeleton.bones[i].parent;if(parent<0)roots.push_back(static_cast<int>(i));else children[parent].push_back(static_cast<int>(i));}
    if(*boneFilter_){
        const auto query=SearchText(boneFilter_);
        std::vector<int> matches;
        for(size_t i=0;i<model_.skeleton.bones.size();++i){
            const int index=static_cast<int>(i);
            if(MatchesJoint(index,query)||SearchText(label(index)).find(query)!=std::string::npos)matches.push_back(index);
        }
        const int n=static_cast<int>(matches.size());
        const int step=searching?ImGui::IsKeyPressed(ImGuiKey_DownArrow)-ImGui::IsKeyPressed(ImGuiKey_UpArrow):0;
        if(n>0)sceneMatch_=(std::clamp(sceneMatch_,0,n-1)+n+step)%n;
        else Caption(T("검색 결과 없음","No results"));
        int picked=-1;
        for(int row=0;row<n;++row){
            const int i=matches[row];
            ImGui::PushID(i);
            const auto shown=TreeLabel(label(i),ImGui::GetContentRegionAvail().x);
            if(ImGui::Selectable(shown.c_str(),(searching?row==sceneMatch_:i==selectedBone_),0,{0,h})||
               (submit&&row==sceneMatch_))picked=i;
            if((typed||step)&&row==sceneMatch_)ImGui::SetScrollHereY(.5f);
            Tip(model_.skeleton.bones[i].path.c_str());
            ImGui::PopID();
        }
        if(picked>=0){choose(picked);boneFilter_[0]=0;sceneMatch_=0;}
    }else{
    std::vector<bool> ancestors(model_.skeleton.bones.size(),false);
    for(int p=selectedBone_;p>=0;p=model_.skeleton.bones[p].parent)ancestors[p]=true;
    std::function<void(int,int)> tree=[&](int index,int depth){
        const auto& bone=model_.skeleton.bones[index];const bool leaf=children[index].empty();
        ImGuiTreeNodeFlags flags=ImGuiTreeNodeFlags_OpenOnArrow|ImGuiTreeNodeFlags_OpenOnDoubleClick|ImGuiTreeNodeFlags_SpanAvailWidth|ImGuiTreeNodeFlags_FramePadding;
        if(leaf)flags|=ImGuiTreeNodeFlags_Leaf|ImGuiTreeNodeFlags_NoTreePushOnOpen;
        if(index==selectedBone_)flags|=ImGuiTreeNodeFlags_Selected;
        if(!leaf){if(revealSelected_&&ancestors[index])ImGui::SetNextItemOpen(true);else ImGui::SetNextItemOpen(depth<3,ImGuiCond_Once);}
        const float space=ImGui::GetContentRegionAvail().x-ImGui::GetTreeNodeToLabelSpacing()-UiScale(2);
        const auto shown=TreeLabel(label(index),space);
        const bool open=ImGui::TreeNodeEx(reinterpret_cast<void*>(static_cast<intptr_t>(index+1)),flags,"%s",shown.c_str());
        if(ImGui::IsItemClicked()&&!ImGui::IsItemToggledOpen()){choose(index);}
        if(revealSelected_&&index==selectedBone_){
            const auto top=ImGui::GetWindowPos().y,bottom=top+ImGui::GetWindowHeight();
            if(ImGui::GetItemRectMin().y<top||ImGui::GetItemRectMax().y>bottom)ImGui::SetScrollHereY(.5f);
        }
        if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",bone.path.c_str());
        if(open&&!leaf){
            const bool stopIndent=depth==(compact?5:8);
            if(stopIndent)ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing,0.f);
            for(int child:children[index])tree(child,depth+1);
            if(stopIndent)ImGui::PopStyleVar();
            ImGui::TreePop();
        }
    };
    for(int root:roots)tree(root,0);revealSelected_=false;
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    if(compact)ImGui::PopFont();
}

void EditorApp::Library() {
    using namespace UI;
    const bool narrow=ImGui::GetContentRegionAvail().x<UiScale(205);
    AutoRigNotice();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2{UiScale(narrow?6.f:11.f),UiScale(5)});
    const bool opened=ImGui::BeginTabBar("library-tabs",ImGuiTabBarFlags_FittingPolicyShrink|ImGuiTabBarFlags_DrawSelectedOverline);
    ImGui::PopStyleVar();
    if(!opened)return;
    const int requested=selectLibraryTab_?static_cast<int>(libraryTab_):-1;selectLibraryTab_=false;
    auto tab=[&](const char* label,LibraryTab value){
        const auto flags=requested==static_cast<int>(value)?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None;
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2{UiScale(narrow?6.f:11.f),UiScale(5)});
        const bool visible=ImGui::BeginTabItem(label,nullptr,flags);
        ImGui::PopStyleVar();
        if(visible&&(requested<0||requested==static_cast<int>(value))&&libraryTab_!=value){
            if(value==LibraryTab::Effects)SelectTarget(Target::Effect);
            else if(value==LibraryTab::Motions&&target_==Target::Effect)SelectTarget(Target::Joint);
            libraryTab_=value;
        }
        if(visible)ImGui::Spacing();
        return visible;
    };
    if(tab(T("동작###Motions","Clips###Motions"),LibraryTab::Motions)){
        const int object=ObjectForBone(model_,static_cast<uint32_t>(selectedBone_));
        char title[80];std::snprintf(title,sizeof(title),T("클립  %zu","Clips  %zu"),model_.clips.size());
        const auto p=ImGui::GetCursorScreenPos();
        const float w=ImGui::GetContentRegionAvail().x,h=ImGui::GetFrameHeight();
        const float actions=4*h+UiScale(6);
        const float available=w-actions-UiScale(2);
        if(narrow)std::snprintf(title,sizeof(title),"%d/%zu",selectedClip_+1,model_.clips.size());
        if(ImGui::CalcTextSize(title).x<=available){
            DrawLabel(ImGui::GetWindowDrawList(),p,{p.x+available,p.y+h},title,ImGui::GetColorU32(narrow?ImGuiCol_TextDisabled:ImGuiCol_Text),true);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX()+w-actions);
        }else ImGui::SetCursorPosX(ImGui::GetCursorPosX()+std::max(0.f,(w-actions)*.5f));
        ImGui::BeginDisabled(Checking());
        if(IconButton("##create-clip",Icon::Add,T("새 동작","New motion")))Dispatch("new_clip",{{"name",T("새 동작","New motion")}});
        ImGui::SameLine(0,UiScale(2));
        if(IconButton("##edit-clip",Icon::Tuning,T("클립 이름 및 길이","Clip name and length")))ImGui::OpenPopup("clip-settings");
        ImGui::SameLine(0,UiScale(2));
        if(IconButton("##copy-clip",Icon::Copy,T("동작 복제  Ctrl+D","Duplicate motion  Ctrl+D")))DuplicateClip();
        ImGui::SameLine(0,UiScale(2));
        ImGui::BeginDisabled(model_.clips.size()<2);
        if(IconButton("##delete-clip",Icon::Trash,T("선택한 동작 삭제","Delete selected motion")))Dispatch("delete_clip");
        ImGui::EndDisabled();ImGui::EndDisabled();
        const float rows=std::clamp(std::floor(ImGui::GetContentRegionAvail().y*.35f/(h+UiScale(5))),1.f,6.f);
        const float listHeight=std::min(rows,static_cast<float>(model_.clips.size()))*(h+UiScale(5))+UiScale(3);
        ImGui::BeginChild("clip-list",{0,listHeight});
        for(size_t i=0;i<model_.clips.size();++i){
            ImGui::PushID(static_cast<int>(i));
            const auto& clip=model_.clips[i];
            const bool current=!Checking()&&selectedClip_==static_cast<int>(i);
            const auto pos=ImGui::GetCursorScreenPos();const float row=ImGui::GetContentRegionAvail().x;
            if(ImGui::Selectable("##select",current,0,{row,h}))PickClip(static_cast<int>(i));
            auto* draw=ImGui::GetWindowDrawList();
            const ImU32 color=ImGui::GetColorU32(current?Mint:Quiet);
            if(current)draw->AddRectFilled({pos.x,pos.y-UiScale(2)},{pos.x+UiScale(2),pos.y+h+UiScale(2)},color);
            DrawIcon(draw,Icon::Film,{pos.x+UiScale(15),pos.y+h*.5f},UiScale(16),color);
            char length[64];std::snprintf(length,sizeof(length),"%.2f s",PlaybackDuration(clip));
            const float end=pos.x+row-UiScale(5),timeWidth=ImGui::CalcTextSize(length).x;
            const float start=pos.x+UiScale(30);
            const bool showLength=end-start-timeWidth>UiScale(83);
            const float limit=showLength?end-timeWidth-UiScale(5):end;
            const auto text=TreeLabel(ClipLabel(clip),limit-start-UiScale(3));
            DrawLabel(draw,{start,pos.y},{limit,pos.y+h},text.c_str(),ImGui::GetColorU32(ImGuiCol_Text),current);
            if(showLength)DrawLabel(draw,{end-timeWidth,pos.y},{end,pos.y+h},length,color);
            if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))ImGui::SetTooltip("%s  ·  %s",ClipLabel(clip),length);
            ImGui::PopID();
        }
        ImGui::EndChild();
        RigLibrary(object);
        ImGui::SetNextWindowSize({UiScale(290),0},ImGuiCond_Appearing);
        if(ImGui::BeginPopup("clip-settings")){
        Heading(T("클립 설정","Clip settings"));
        if(nameClip_!=selectedClip_){
            strncpy_s(clipName_,ClipLabel(Clip()),_TRUNCATE);
            durationDraft_=PlaybackDuration(Clip());nameClip_=selectedClip_;
        }
        Caption(T("이름","Name"));ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##motion-name",clipName_,sizeof(clipName_));
        if(ImGui::IsItemDeactivatedAfterEdit()){
            Dispatch("rename_clip",{{"name",clipName_}});nameClip_=-1;
        }
        Caption(T("길이 (초)","Duration (s)"));
        ImGui::SetNextItemWidth(std::max(1.f,ImGui::GetContentRegionAvail().x-h-ImGui::GetStyle().ItemSpacing.x));
        ImGui::InputDouble("##length",&durationDraft_,.1,1,"%.3f");ImGui::SameLine();
        ImGui::BeginDisabled(std::abs(durationDraft_-PlaybackDuration(Clip()))<1e-6||durationDraft_<=0);
        if(IconButton("##apply-duration",Icon::Check,T("길이 변경 적용","Apply new duration"),true)){
            Dispatch("retime_clip",{{"duration",durationDraft_}});nameClip_=-1;
        }
        ImGui::EndDisabled();
        ImGui::EndPopup();
        }
        ImGui::BeginDisabled(Checking());
        LineGap();ProportionReportPanel();
        ImGui::EndDisabled();
        ImGui::EndTabItem();
    }
    if(tab(T("효과###Effects","FX###Effects"),LibraryTab::Effects)){
        ImGui::BeginDisabled(Checking());EffectLibrary();ImGui::EndDisabled();ImGui::EndTabItem();
    }
    if(tab(T("정보###Asset","Info###Asset"),LibraryTab::Asset)){
        Heading(T("모델 정보","Model"));
        ImGui::TextWrapped("%s",model_.source.filename().u8string().c_str());
        size_t triangles=0,vertices=0;
        for(const auto& m:model_.meshes){triangles+=m.indices.size()/3;vertices+=m.vertices.size();}
        RowTitle(T("메시","Meshes"),std::to_string(model_.meshes.size()).c_str());
        RowTitle(T("정점","Vertices"),std::to_string(vertices).c_str());
        RowTitle(T("삼각형","Triangles"),std::to_string(triangles).c_str());
        RowTitle(T("노드","Nodes"),std::to_string(model_.skeleton.bones.size()).c_str());
        const int object=ObjectForBone(model_,static_cast<uint32_t>(selectedBone_));
        if(HasDefaultRig(model_,object)){
            LineGap();Heading(T("기본 캐릭터","Default character"));
            ImGui::TextWrapped("%s",T("이전 버전에서 저장한 스킨을 보정합니다. 뼈와 동작 키는 유지합니다.",
                                       "Update skin weights in older projects. Joints and keys are preserved."));
            ImGui::BeginDisabled(Checking()||assistantActive_);
            if(ImGui::Button(T("스킨 가중치 보정###Refit","Refit skin###Refit"),{-1,0}))RepairCharacterSkin();
            ImGui::EndDisabled();
        }
        if(!model_.warnings.empty()||!renderer_.Warnings().empty()){
            LineGap();Heading(T("가져오기 기록","Import log"));
            for(const auto& warning:model_.warnings)ImGui::TextWrapped("%s",warning.c_str());
            for(const auto& warning:renderer_.Warnings())ImGui::TextWrapped("%s",warning.c_str());
        }
        ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
}
void EditorApp::Inspector() {
    using namespace UI;
    const bool compact=ImGui::GetContentRegionAvail().x<UiScale(294)||ImGui::GetContentRegionAvail().y<UiScale(320);
    if(target_==Target::Effect||selectedEffect_>=0){
        ImGui::PushFont(UiFonts::regular,14);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{UiScale(5),UiScale(2)});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{UiScale(5),UiScale(3)});
        EffectInspector();ImGui::PopStyleVar(2);ImGui::PopFont();return;
    }
    const auto bone=model_.skeleton.bones.at(selectedBone_);
    Heading(target_==Target::Object?T("오브젝트","Object"):T("관절 속성","Joint properties"));
    ImGui::Spacing();
    ImGui::SetNextItemWidth(-1);
    if(const int next=JointPicker("##joint",selectedBone_);next>=0)SelectNode(next);
    Tip(model_.skeleton.bones[selectedBone_].path.c_str());
    if(settings_.korean&&!compact&&bone.name!=JointLabel(selectedBone_))Caption(bone.name.c_str());
    ImGui::Spacing();ImGui::Separator();ImGui::Spacing();
    if(compact)ImGui::PushFont(UiFonts::regular,14);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{UiScale(4),UiScale(compact?3.f:5.f)});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{UiScale(5),UiScale(compact?4.f:7.f)});
    if(editBone_!=selectedBone_||editClip_!=selectedClip_||std::abs(editTime_-time_)>1e-8||playing_||Checking()){
        edit_=pose_.local.at(selectedBone_);editAngles_=DegreesFromQuaternion(edit_.rotation);
        editBone_=selectedBone_;editClip_=selectedClip_;editTime_=time_;
    }
    ImGui::BeginDisabled(playing_||bindPose_||Checking());
    bool changed=VectorRow(T("위치","Pos"),"position",edit_.translation,.005f,"%.3f");
    changed|=VectorRow(T("회전°","Rot°"),"rotation",editAngles_,.5f,"%.1f");
    changed|=VectorRow(T("크기","Scale"),"scale",edit_.scale,.005f,"%.3f",true);
    if(changed){RememberEdit();Try([&]{CommitPose();});}
    ImGui::Spacing();
    const float width=(ImGui::GetContentRegionAvail().x-ImGui::GetStyle().ItemSpacing.x)*.5f;
    if(target_==Target::Object){
        if(IconButton("##animate-object",Icon::Key,T("배치는 유지하고 오브젝트 전체에 동작 키 기록","Animate the whole object from this placement"),
                      false,T("키 편집","Animate"),width,Button::Surface))SelectTarget(Target::Joint);
    }else if(IconButton("##record-key",Icon::Key,T("현재 프레임에 키 추가  K","Insert key  K"),false,
                  compact?T("키 추가","Key"):T("키 추가","Set key"),width,Button::Surface)){
        RememberEdit();Try([&]{CommitPose();});
    }
    ImGui::SameLine();
    if(IconButton("##reset",Icon::Reset,T("선택한 관절을 기준 자세로 되돌리고 키 기록","Key the selected joint at its bind transform"),
                  false,T("초기화","Reset"),width,Button::Surface)){
        RememberEdit();edit_=model_.skeleton.bones.at(selectedBone_).bindLocal;editAngles_=DegreesFromQuaternion(edit_.rotation);
        Try([&]{CommitPose(false);});
    }
    ImGui::EndDisabled();
    ImGui::PopStyleVar(2);if(compact)ImGui::PopFont();
    if(!compact)LineGap();else ImGui::Separator();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{UiScale(3),UiScale(1)});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,UiScale(1));
    ImGui::PushStyleColor(ImGuiCol_Border,ImVec4{.35f,.39f,.41f,1});
    ImGui::BeginDisabled(Checking());
    if(ImGui::Checkbox(T("기준 자세 보기","Bind pose"),&bindPose_)){
        playing_=false;editBone_=-1;pose_=EvaluatePose(model_.skeleton,bindPose_?nullptr:&Clip(),time_);
    }
    ImGui::EndDisabled();
    if(target_==Target::Joint){
        if(ImGui::GetContentRegionAvail().x>UiScale(202))ImGui::SameLine(0,UiScale(15));
        ImGui::Checkbox(T("가중치","Weights"),&options_.weights);
        if(IsLimbTip(model_.skeleton,selectedBone_)){
            ImGui::BeginDisabled(Checking());
            if(ImGui::Checkbox(T("손발 이동 시 길이 유지 (IK)","Keep limb length (IK)"),&settings_.limbIK))SavePreferences();
            Tip(T("이동 도구(W)로 손이나 발을 끌면 팔꿈치나 무릎이 굽혀집니다. 숫자 입력은 로컬 위치를 직접 바꿉니다.",
                  "Drag a hand or foot with Move (W) to bend the chain. Numeric fields edit the local transform directly."));
            ImGui::EndDisabled();
        }
        if(options_.weights||!compact){
            const size_t count=renderer_.WeightedVertices(selectedBone_);
            char summary[32];std::snprintf(summary,sizeof(summary),"%zu",count);
            RowTitle(T("영향을 받는 정점","Affected vertices"),summary);
            if(options_.weights){
                const auto p=ImGui::GetCursorScreenPos();const float w=ImGui::GetContentRegionAvail().x;
                const ImU32 stops[]={IM_COL32(103,114,126,255),IM_COL32(41,184,201,255),IM_COL32(252,212,77,255),IM_COL32(255,92,51,255)};
                const float values[]={0,.4f,.735f,1};
                for(int i=0;i<3;++i)ImGui::GetWindowDrawList()->AddRectFilledMultiColor(
                    {p.x+w*values[i],p.y},{p.x+w*values[i+1],p.y+UiScale(5)},stops[i],stops[i+1],stops[i+1],stops[i]);
                ImGui::Dummy({w,UiScale(5)});RowTitle("0%","100%");
            }
        }
    }
    ImGui::PopStyleColor();ImGui::PopStyleVar(2);
    ImGui::BeginDisabled(Checking());
    const int objectIndex=ObjectForBone(model_,static_cast<uint32_t>(selectedBone_));
    if(objectIndex>=0&&model_.objects.size()>1){
        ImGui::SeparatorText(T("오브젝트 부착","Object attachment"));
        attachmentTarget_=std::clamp(attachmentTarget_,0,static_cast<int>(model_.skeleton.bones.size()-1));
        ImGui::SetNextItemWidth(-1);
        if(const int next=JointPicker("##attach-target",attachmentTarget_,objectIndex);next>=0)attachmentTarget_=next;
        bool valid=true;
        for(int i=attachmentTarget_;i>=0;i=model_.skeleton.bones[i].parent)
            if(i==static_cast<int>(model_.objects[objectIndex].root))valid=false;
        auto attach=[&](int parent,bool keep){Try([&]{
            ModelAsset next=model_;
            const auto id=model_.objects[objectIndex].id;
            AttachObject(next,id,parent,&Clip(),time_,keep);
            CommitScene(std::move(next));
            for(const auto& o:model_.objects)if(o.id==id)selectedBone_=static_cast<int>(o.root);
            revealSelected_=true;pose_=EvaluatePose(model_.skeleton,&Clip(),time_);
        });};
        ImGui::BeginDisabled(!valid);
        if(ImGui::Button(T("선택한 뼈에 부착","Attach to joint"),{-1,0}))attach(attachmentTarget_,false);
        ImGui::EndDisabled();
        if(ImGui::Button(T("부착 해제 (위치 유지)","Detach (keep world pose)"),{-1,0}))attach(-1,true);
    }
    ImGui::EndDisabled();
}
}

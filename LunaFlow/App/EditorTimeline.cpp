#include "App/EditorApp.h"
#include "App/UiKit.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace LunaFlow {
namespace {
int TickStep(double frames,float width){
    const double required=frames*UiScale(54)/std::max(width,1.f);
    for(int step:{1,2,5,10,15,20,30,60,120,240,300,600,1200,1800,3600,7200})
        if(step>=required)return step;
    return std::max(1,static_cast<int>(std::ceil(required/3600))*3600);
}

void Diamond(ImDrawList* draw,float x,float y,float radius,ImU32 color){
    draw->AddQuadFilled({x,y-radius},{x+radius,y},{x,y+radius},{x-radius,y},color);
}
}

void EditorApp::MoveKey(double time) {
    if(!std::isfinite(time)||time<0||time>PlaybackDuration(Clip())||selectedKeyTime_<0)return;
    const double to=time*Clip().speed;
    if(std::abs(to-selectedKeyTime_)<1e-5)return;
    const auto occupied=[&](const auto& keys){
        return std::any_of(keys.begin(),keys.end(),[&](const auto& k){return std::abs(k.time-to)<1e-5;});
    };
    for(const auto& track:Clip().tracks){
        if(track.bone==static_cast<uint32_t>(selectedBone_)&&
           (occupied(track.positions)||occupied(track.rotations)||occupied(track.scales))){
            status_=T("같은 관절에 이미 키가 있습니다. 다른 프레임을 선택하세요.",
                      "This joint already has a key here. Choose another frame.");
            error_=true;SetTime(selectedKeyTime_/Clip().speed);return;
        }
    }
    Dispatch("move_key",{{"bonePath",model_.skeleton.bones.at(selectedBone_).path},{"from",selectedKeyTime_},{"to",to}});
    if(!error_){selectedKeyTime_=to;SetTime(time);}
}

float EditorApp::TimelineMinimumHeight(float width) const {
    const bool twoRows=width<UiScale(462);
    return (twoRows?2.f:1.f)*ImGui::GetFrameHeightWithSpacing()+UiScale(83);
}

// Draw a temporary frame-snapped range while dragging. Store one undo
// record on release. Cancelling never rewrites the effect or the pose.
bool EditorApp::EffectRange(float first,float span,float y,float row,double duration,int fps,bool over) {
    using namespace UI;
    auto& drag=rangeDrag_;
    using Drag=EffectRangeDrag;
    if(target_!=Target::Effect||selectedEffect_<0||static_cast<size_t>(selectedEffect_)>=model_.effects.size()||
       duration<=0||Checking()){
        drag={};return false;
    }
    auto& effect=model_.effects[selectedEffect_];
    if((!effect.clipId.empty()&&effect.clipId!=Clip().id)||effect.start>duration){
        drag={};return false;
    }
    const auto mouse=ImGui::GetIO().MousePos;
    auto pixel=[&](double t){return first+span*static_cast<float>(std::clamp(t/duration,0.,1.));};
    const double time=std::clamp(double(mouse.x-first)/span,0.,1.)*duration;
    auto snap=[&](double value){return value>=duration?duration:std::clamp(std::round(value*fps)/fps,0.,duration);};
    const float thickness=std::min(row*.31f,UiScale(11)),grip=UiScale(8);
    double begin=effect.start,end=effect.end;
    const float a=pixel(begin),b=pixel(end);
    Drag::Part part=Drag::None;
    if(over&&!mocap_.active&&!assistantActive_&&std::abs(mouse.y-y)<=thickness+UiScale(2)){
        if(std::min(std::abs(mouse.x-a),std::abs(mouse.x-b))<=grip)part=mouse.x<=(a+b)*.5f?Drag::Start:Drag::End;
        else if(mouse.x>a&&mouse.x<b&&end-begin<duration-1.e-6)part=Drag::Body;
    }
    if(part!=Drag::None&&ImGui::IsMouseClicked(0)&&ImGui::IsItemActive())
        drag={part,selectedEffect_,begin,end,time,false,effect.id,effect.clipId};
    const bool held=drag.part!=Drag::None;
    if(held){
        const bool same=drag.effect==selectedEffect_&&drag.id==effect.id&&drag.clipId==effect.clipId&&
                        begin==drag.start&&end==drag.end;
        if(!same||ImGui::GetIO().AppFocusLost||ImGui::IsKeyPressed(ImGuiKey_Escape,false)||
           ImGui::IsMouseClicked(1)||assistantActive_||mocap_.active){
            drag={};
            if(ImGui::IsItemActive())ImGui::ClearActiveID();
        }else{
            part=drag.part;
            drag.moving|=ImGui::IsMouseDragging(0,UiScale(3));
            if(drag.moving){
                const double step=std::min(1./fps,duration);
                if(part==Drag::Start)begin=std::min(snap(time),std::max(0.,std::min(duration,end)-step));
                else if(part==Drag::End)end=std::max(snap(time),std::min(duration,begin+step));
                else{
                    const double length=end-begin;
                    begin=std::clamp(snap(begin+time-drag.anchor),0.,duration-length);
                    end=begin+length;
                }
                ImGui::SetTooltip(T("%.3f – %.3f 초   ·   Esc 취소","%.3f – %.3f s   ·   Esc to cancel"),begin,end);
            }
            if(ImGui::IsMouseReleased(0)){
                if(!drag.moving)SeekDisplay(snap(time));
                else if(begin!=effect.start||end!=effect.end){
                    RememberEffectEdit();effect.start=begin;effect.end=end;
                    dirty_=true;error_=false;
                    status_=T("효과 구간을 변경했습니다. Ctrl+Z로 취소할 수 있습니다.","Effect range changed. Press Ctrl+Z to undo.");
                }
                drag={};
            }else if(!ImGui::IsMouseDown(0))drag={};
        }
    }else if(part!=Drag::None&&ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)){
        ImGui::SetTooltip("%s",part==Drag::Body?T("드래그해 효과 구간 이동","Drag to move the effect"):
            part==Drag::Start?T("드래그해 효과 시작 조절","Drag to trim the start"):T("드래그해 효과 끝 조절","Drag to trim the end"));
    }
    if(part!=Drag::None)ImGui::SetMouseCursor(part==Drag::Body?ImGuiMouseCursor_ResizeAll:ImGuiMouseCursor_ResizeEW);
    auto* draw=ImGui::GetWindowDrawList();
    const float x=pixel(begin),to=pixel(end),r=thickness;
    const ImU32 fill=effect.enabled?IM_COL32(46,100,91,255):IM_COL32(64,68,72,255);
    draw->AddRectFilled({x,y-r},{to,y+r},fill,UiScale(1));
    for(float edge:{x,to}){
        const bool hot=(edge==x&&part==Drag::Start)||(edge==to&&part==Drag::End);
        draw->AddLine({edge,y-r},{edge,y+r},ImGui::GetColorU32(hot?Gold:Mint),UiScale(hot?4.f:2.f));
    }
    char range[56];std::snprintf(range,sizeof(range),"%.2f – %.2f s",begin,end);
    if(to-x>ImGui::CalcTextSize(range).x+UiScale(18))
        DrawLabel(draw,{x+UiScale(9),y-r},{to,y+r},range,ImGui::GetColorU32(ImGuiCol_Text));
    return held||part!=Drag::None;
}

void EditorApp::Timeline(float height) {
    using namespace UI;
    ImGui::BeginChild("timeline",{0,height},0,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::SetScrollY(0);
    const float w=ImGui::GetContentRegionAvail().x,h=ImGui::GetFrameHeight();
    const float gap=UiScale(2),padding=UiScale(6);
    const bool wide=w>=UiScale(618),tiny=w<UiScale(462);
    const int fps=std::max(1,settings_.timelineFps);
    const auto durationNow=[&]{return PlaybackDuration(DisplayClip());};
    auto seek=[&](double t){SeekDisplay(t);};
    auto now=[&]{return DisplayTime();};
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{gap,UiScale(5)});
    ImGui::SetCursorPos({padding,padding});
    if(Checking()){
        const float width=tiny?w-2*padding-UiScale(142):std::min(UiScale(162),w*.23f);
        auto p=ImGui::GetCursorScreenPos();
        ImGui::Dummy({std::max(1.f,width),h});
        DrawLabel(ImGui::GetWindowDrawList(),p,{p.x+width,p.y+h},check_.clip.name.c_str(),ImGui::GetColorU32(Mint),true);
        if(!review_.active){
        ImGui::SameLine();
        if(IconButton("##keep",Icon::Add,T("현재 미리보기를 새 동작으로 추가","Keep preview as a new clip"),false,
                      T("클립 추가","Add clip"),UiScale(108),Button::Surface))FinishCheck(true);
        ImGui::SameLine();
        if(IconButton("##cancel-check",Icon::Close,T("미리보기 닫기  Esc","Close preview  Esc")))FinishCheck(false);
        }
    }else{
        const float combo=wide?std::clamp(w*.24f,UiScale(128),UiScale(246)):tiny?w-UiScale(148):UiScale(103);
        ImGui::SetNextItemWidth(std::max(1.f,combo));
        if(ImGui::BeginCombo("##clip",ClipLabel(DisplayClip()))){
            for(size_t i=0;i<model_.clips.size();++i){
                ImGui::PushID(static_cast<int>(i));
                if(ImGui::Selectable(ClipLabel(model_.clips[i]),static_cast<int>(i)==(review_.active?review_.clip:selectedClip_))){
                    if(review_.active)SelectReviewClip(static_cast<int>(i));else PickClip(static_cast<int>(i));
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        if(!review_.active){
        if(hasMocap_){
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button,Clear);
            if(ImGui::Button("##record",{h,h}))OpenMocap();
            ImGui::PopStyleColor();
            const auto a=ImGui::GetItemRectMin();
            ImGui::GetWindowDrawList()->AddCircleFilled({a.x+h*.5f,a.y+h*.5f},UiScale(5),ImGui::GetColorU32(IM_COL32(229,107,100,255)));
            Tip(T("웹캠 모션캡처 열기","Open webcam motion capture"));
        }
        if(target_!=Target::Effect){
            ImGui::SameLine();
            if(selectedKeyTime_>=0){
                if(IconButton("##key-edit",Icon::Edit,T("선택한 키 편집","Edit selected key"),true)){
                    keyTimeDraft_=selectedKeyTime_/Clip().speed;
                    ImGui::OpenPopup("Keyframe###KeyTime");
                }
            }else{
                ImGui::BeginDisabled(bindPose_);
                if(IconButton("##key-add",Icon::Key,T("현재 프레임에 키 추가  K","Insert key  K")))InsertKey();
                ImGui::EndDisabled();
            }
        }
        }
    }
    const float strip=6*h+5*gap;
    if(!tiny){
        const float left=ImGui::GetItemRectMax().x-ImGui::GetWindowPos().x+gap;
        ImGui::SameLine(std::max(left,(w-strip)*.5f));
    }else ImGui::SetCursorPosX(padding);
    if(IconButton("##first",Icon::Start,T("처음  Home","Start  Home")))seek(0);
    ImGui::SameLine();
    if(IconButton("##previous",Icon::Previous,T("이전 프레임  ←","Previous frame  Left")))seek(now()-1./fps);
    ImGui::SameLine();
    const bool running=IsPlaying();
    if(IconButton("##play",running?Icon::Pause:Icon::Play,running?T("일시 정지  Space","Pause  Space"):T("재생  Space","Play  Space"),true)){
        PlayPause();
    }
    ImGui::SameLine();
    if(IconButton("##next",Icon::Next,T("다음 프레임  →","Next frame  Right")))seek(now()+1./fps);
    ImGui::SameLine();
    if(IconButton("##last",Icon::End,T("끝  End","End")))seek(durationNow());
    ImGui::SameLine();
    ImGui::BeginDisabled(Checking()&&!review_.active);
    if(IconButton("##loop",Icon::Loop,T("반복 재생","Loop playback"),review_.active?review_.loop:Checking()||Clip().loop)){
        if(review_.active)review_.loop=!review_.loop;
        else Dispatch("set_loop",{{"loop",!Clip().loop}});
    }
    ImGui::EndDisabled();

    const auto& clip=DisplayClip();
    const double duration=durationNow(),frames=duration*fps;
    const auto total=static_cast<int>(std::ceil(frames-1e-8));
    int frame=static_cast<int>(std::lround(now()*fps));
    char length[40],frequency[36];
    std::snprintf(length,sizeof(length),"/ %d",total);
    std::snprintf(frequency,sizeof(frequency),"%d fps",fps);
    const float position=ImGui::GetItemRectMax().x-ImGui::GetWindowPos().x+gap;
    const float remain=w-position-padding;
    const float field=UiScale(52),len=ImGui::CalcTextSize(length).x,rate=ImGui::CalcTextSize(frequency).x;
    if(remain>field+gap){
        const bool showLen=remain>=field+len+3*gap;
        const bool showRate=remain>=field+len+rate+10*gap;
        ImGui::SameLine(w-padding-field-(showLen?len+3*gap:0)-(showRate?rate+7*gap:0));
        if(showRate){ImGui::AlignTextToFramePadding();Caption(frequency);ImGui::SameLine(0,7*gap);}
        ImGui::SetNextItemWidth(field);
        if(ImGui::DragInt("##frame-number",&frame,1,0,total,"%d",ImGuiSliderFlags_AlwaysClamp))seek(double(frame)/fps);
        Tip(T("현재 프레임 · 드래그하거나 두 번 클릭해 입력","Current frame. Drag or double-click to enter a value."));
        if(showLen){ImGui::SameLine(0,3*gap);Caption(length);}
    }
    ImGui::PopStyleVar();

    if(review_.active){
        ImGui::SetCursorPosX(padding);
        ImGui::SetNextItemWidth(w-2*padding);
        const double min=0;
        double t=now();
        if(ImGui::SliderScalar("##review-time",ImGuiDataType_Double,&t,&min,&duration,"%.3f s",ImGuiSliderFlags_AlwaysClamp))
            seek(std::round(t*fps)/fps);
        ImGui::EndChild();
        return;
    }

    const ImVec2 p=ImGui::GetCursorScreenPos();
    const float area=std::max(1.f,ImGui::GetContentRegionAvail().y-UiScale(2));
    const float gutter=std::min(w*.24f,UiScale(119)),inset=std::min(w*.055f,UiScale(19));
    const float start=p.x+gutter+inset,end=p.x+w-inset,span=std::max(1.f,end-start);
    const float ruler=std::min(UiScale(26),area*.37f);
    const float row=(area-ruler)*.5f;
    const float allY=p.y+ruler+row*.5f,jointY=allY+row;
    const float bottom=p.y+area;
    auto* draw=ImGui::GetWindowDrawList();
    auto pixel=[&](double t){return start+span*static_cast<float>(std::clamp(t/std::max(duration,1.e-8),0.,1.));};
    const auto U=[](int r,int g,int b){return ImGui::GetColorU32(ImVec4{r/255.f,g/255.f,b/255.f,1});};
    ImGui::InvisibleButton("time-track",{w,area});
    const auto mouse=ImGui::GetIO().MousePos;
    const bool over=ImGui::IsItemHovered()&&mouse.x>=p.x+gutter;
    const bool clicked=over&&ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    draw->AddRectFilled(p,{p.x+w,bottom},U(26,29,32));
    draw->AddRectFilled({p.x,p.y+ruler},{p.x+w,p.y+ruler+row},U(33,37,41));
    draw->AddRectFilled(p,{p.x+gutter,bottom},U(38,42,46));
    draw->AddLine({p.x+gutter,p.y},{p.x+gutter,bottom},U(16,18,20));
    for(float y:{p.y,p.y+ruler,p.y+ruler+row})
        draw->AddLine({p.x,y},{p.x+w,y},U(53,58,63));
    auto label=[&](float center,float height,const char* title,ImU32 color){
        DrawLabel(draw,{p.x+UiScale(9),center-height*.5f},{p.x+gutter-UiScale(4),center+height*.5f},title,color);
    };
    char time[32];std::snprintf(time,sizeof(time),"%.3f s",now());
    label(p.y+ruler*.5f,ruler,time,ImGui::GetColorU32(Mint));
    label(allY,row,T("전체 키","All keys"),ImGui::GetColorU32(Quiet));
    const bool effects=target_==Target::Effect;
    const auto* effect=effects&&selectedEffect_>=0&&static_cast<size_t>(selectedEffect_)<model_.effects.size()?
        &model_.effects[selectedEffect_]:nullptr;
    label(jointY,row,effects?(effect?effect->name.c_str():T("효과","Effects")):JointLabel(selectedBone_),ImGui::GetColorU32(ImGuiCol_Text));
    const int step=TickStep(frames,span);
    const int minor=step%5==0?step/5:step%2==0?step/2:step;
    ImGui::PushFont(nullptr,14);
    for(int f=0;f<=total;f+=minor){
        const float x=std::round(pixel(double(f)/fps));
        if(f%step!=0){
            draw->AddLine({x,p.y+ruler-UiScale(5)},{x,p.y+ruler},U(78,85,92));continue;
        }
        draw->AddLine({x,p.y+ruler-UiScale(6)},{x,bottom},U(54,60,65));
        char number[24];std::snprintf(number,sizeof(number),"%d",f);
        const float t=ImGui::CalcTextSize(number).x;
        draw->AddText({std::clamp(x-t*.5f,p.x+gutter,p.x+w-t),p.y+UiScale(2)},U(172,181,189),number);
    }
    ImGui::PopFont();

    // Draw at most one marker per pixel, even for baked multi-track takes.
    const auto columns=static_cast<size_t>(std::ceil(span))+1;
    std::vector<unsigned char> marks(columns);
    double nearest=-1;float best=UiScale(9);
    const bool editing=!Checking()&&target_!=Target::Effect;
    for(const auto& track:clip.tracks){
        const bool selected=track.bone==static_cast<uint32_t>(selectedBone_);
        auto mark=[&](const auto& keys){
            for(const auto& k:keys){
                const float x=pixel(k.time/clip.speed);
                const auto i=std::min(columns-1,static_cast<size_t>(std::round(x-start)));
                marks[i]|=selected?3:1;
                if(selected&&editing&&over){
                    const float d=std::hypot(mouse.x-x,mouse.y-jointY);
                    if(d<best){best=d;nearest=k.time;}
                }
            }
        };
        mark(track.positions);mark(track.rotations);mark(track.scales);
    }
    for(size_t i=0;i<columns;++i)if(marks[i]){
        const float x=start+static_cast<float>(i);
        Diamond(draw,x,allY,UiScale(3.6f),U(145,163,169));
        if(!effects&&(marks[i]&2))Diamond(draw,x,jointY,UiScale(4.5f),ImGui::GetColorU32(Gold));
    }
    if(editing&&clip.tracks.empty()&&target_==Target::Joint&&row>=ImGui::GetTextLineHeight()){
        const auto hint=T("포즈를 바꾸거나 K로 첫 키 추가","Pose a joint or press K for the first key");
        const float size=ImGui::CalcTextSize(hint).x;
        if(size+UiScale(16)<span)
            draw->AddText({start+(span-size)*.5f,jointY-ImGui::GetTextLineHeight()*.5f},ImGui::GetColorU32(Quiet),hint);
    }
    const bool onRange=EffectRange(start,span,jointY,row,duration,fps,over);
    if(over&&!onRange){
        ImGui::SetMouseCursor(nearest>=0?ImGuiMouseCursor_Hand:ImGuiMouseCursor_ResizeEW);
        const float x=std::clamp(mouse.x,start,end);
        draw->AddLine({x,p.y+ruler},{x,bottom},IM_COL32(220,235,228,74));
    }
    if(clicked&&editing){
        keyDrag_={};
        selectedKeyTime_=nearest;
        if(nearest>=0){
            keyTimeDraft_=nearest/clip.speed;seek(keyTimeDraft_);
            if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))ImGui::OpenPopup("Keyframe###KeyTime");
            else keyDrag_={selectedClip_,selectedBone_,nearest,keyTimeDraft_,false,clip.revision};
        }
    }
    const auto snap=[&](){
        const double t=std::clamp(double(mouse.x-start)/span,0.,1.);
        return t==1?duration:std::clamp(std::round(t*frames)/fps,0.,duration);
    };
    if(keyDrag_.from>=0){
        const bool same=editing&&keyDrag_.clip==selectedClip_&&keyDrag_.bone==selectedBone_&&
            keyDrag_.revision==clip.revision&&selectedKeyTime_==keyDrag_.from;
        if(!same||ImGui::GetIO().AppFocusLost||ImGui::IsKeyPressed(ImGuiKey_Escape,false)||
           ImGui::IsMouseClicked(ImGuiMouseButton_Right)){
            if(same)seek(keyDrag_.from/clip.speed);
            keyDrag_={};if(ImGui::IsItemActive())ImGui::ClearActiveID();
        }else if(ImGui::IsMouseReleased(ImGuiMouseButton_Left)){
            const bool move=keyDrag_.moving;keyDrag_={};
            if(move)MoveKey(snap());
        }else if(!ImGui::IsMouseDown(ImGuiMouseButton_Left))keyDrag_={};
        else if(ImGui::IsMouseDragging(ImGuiMouseButton_Left,UiScale(3))){
            keyDrag_.moving=true;keyDrag_.time=snap();
            seek(keyDrag_.time);
            Diamond(draw,pixel(keyDrag_.time),jointY,UiScale(7),ImGui::GetColorU32(Mint));
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            ImGui::SetTooltip(T("%d 프레임  ·  Esc 취소","Frame %d  ·  Esc to cancel"),static_cast<int>(std::lround(keyDrag_.time*fps)));
        }
    }else if(!onRange&&ImGui::IsItemActive()&&ImGui::GetIO().MouseClickedPos[0].x>=p.x+gutter&&
             (clicked?nearest<0:ImGui::IsMouseDragging(ImGuiMouseButton_Left,1.f)))seek(snap());
    const float head=std::round(pixel(now()));
    draw->AddLine({head,p.y+ruler-UiScale(3)},{head,bottom},ImGui::GetColorU32(Mint),UiScale(1.75f));
    const float top=p.y+ruler-UiScale(7),r=UiScale(5);
    draw->AddTriangleFilled({head-r,top},{head+r,top},{head,top+r},ImGui::GetColorU32(Mint));
    if(editing&&selectedKeyTime_>=0){
        const float x=pixel(selectedKeyTime_/clip.speed);
        Diamond(draw,x,jointY,UiScale(7),ImGui::GetColorU32(ImGuiCol_Text));
        Diamond(draw,x,jointY,UiScale(5),ImGui::GetColorU32(Gold));
    }
    if(ImGui::BeginPopupModal(T("키프레임###KeyTime","Keyframe###KeyTime"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::InputDouble(T("시간 (초)","Time (seconds)"),&keyTimeDraft_,1.0/settings_.timelineFps,.1,"%.4f");
        ImGui::BeginDisabled(!std::isfinite(keyTimeDraft_)||keyTimeDraft_<0||keyTimeDraft_>PlaybackDuration(Clip()));
        if(ImGui::Button(T("시간 변경","Move key"))){MoveKey(keyTimeDraft_);if(!error_)ImGui::CloseCurrentPopup();}
        ImGui::EndDisabled();
        ImGui::SameLine();if(ImGui::Button(T("키 삭제","Delete key"))){DeleteSelectedKey();if(!error_)ImGui::CloseCurrentPopup();}
        ImGui::SameLine();if(ImGui::Button(T("닫기","Close"))||ImGui::IsKeyPressed(ImGuiKey_Escape,false))ImGui::CloseCurrentPopup();ImGui::EndPopup();
    }
    ImGui::EndChild();
}
}

#include "App/EditorApp.h"
#include "App/UiKit.h"
#include "imgui_internal.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace LunaFlow {
namespace {
using Components=std::array<float,3>;
constexpr ImVec4 axisColors[]={{.97f,.43f,.39f,1},{.52f,.84f,.42f,1},{.40f,.68f,.99f,1}};
Components Values(const Transform& t,int channel){
    const auto v=channel==0?DegreesFromQuaternion(t.rotation):channel==1?t.translation:t.scale;
    return {v.x,v.y,v.z};
}
}
void EditorApp::Curves(float height){
    using namespace UI;
    ImGui::BeginChild("motion-curves",{0,height},ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    const auto& style=ImGui::GetStyle();
    const float w=ImGui::GetContentRegionAvail().x,h=ImGui::GetFrameHeight();
    const float right=ImGui::GetCursorPosX()+w;
    const bool wide=w>=UiScale(233),narrow=w<UiScale(163);
    const float action=wide?UiScale(105):h;
    if(w<2*h+style.ItemSpacing.x||selectedBone_<0||static_cast<size_t>(selectedBone_)>=model_.skeleton.bones.size()){
        ImGui::TextDisabled("%s",T("곡선","Curves"));ImGui::EndChild();return;
    }
    if(!narrow){
        ImGui::AlignTextToFramePadding();Heading(T("동작 곡선","Curves"));
        ImGui::SameLine(right-action-h-style.ItemSpacing.x);
    }
    ImGui::BeginDisabled(Checking());
    if(IconButton("##assistant",Icon::Edit,T("동작 요청 작성","Open motion assistant"),false,
                  wide?T("동작 요청","Assistant"):nullptr,action,Button::Surface))showCurves_=false;
    ImGui::EndDisabled();
    ImGui::SameLine(right-h);
    if(IconButton("##collapse-curves",Icon::Down,T("패널 접기","Collapse panel")))ChatVisible()=false;
    ImGui::Separator();
    if(ImGui::GetContentRegionAvail().y<h+UiScale(39)){ImGui::EndChild();return;}
    const auto& clip=DisplayClip();
    const auto& bone=model_.skeleton.bones.at(selectedBone_);
    const auto it=std::find_if(clip.tracks.begin(),clip.tracks.end(),[&](const auto& tr){return static_cast<int>(tr.bone)==selectedBone_;});
    const BoneTrack* track=it==clip.tracks.end()?nullptr:&*it;
    const char* channels[]={T("회전","Rotation"),T("위치","Position"),T("크기","Scale")};
    const float buttons=3*(h+style.ItemSpacing.x);
    ImGui::SetNextItemWidth(wide?w-buttons:w);
    ImGui::Combo("##channel",&curveChannel_,channels,3);
    if(wide){
        for(int i=0;i<3;++i){
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Text,curveAxes_[i]?axisColors[i]:Quiet);
            ImGui::PushStyleColor(ImGuiCol_Button,curveAxes_[i]?ImVec4{.195f,.215f,.233f,1}:Field);
            const char* axis=i==0?"X":i==1?"Y":"Z";
            if(ImGui::Button(axis,{h,h})){
                if(ImGui::GetIO().KeyCtrl){
                    const bool solo=curveAxes_[i]&&!curveAxes_[(i+1)%3]&&!curveAxes_[(i+2)%3];
                    for(int j=0;j<3;++j)curveAxes_[j]=solo||j==i;
                }else if(!curveAxes_[i]||curveAxes_[(i+1)%3]||curveAxes_[(i+2)%3])curveAxes_[i]=!curveAxes_[i];
            }
            ImGui::PopStyleColor(2);
            Tip(T("축 표시 전환 · Ctrl+클릭으로 단독 보기","Toggle axis · Ctrl+click to isolate"));
        }
    }
    const auto enabled=[&](int j){return !wide||curveAxes_[j];};
    const int channel=curveChannel_;
    const size_t keys=!track?0:channel==0?track->rotations.size():channel==1?track->positions.size():track->scales.size();
    const auto keyTime=[&](size_t k){return channel==0?track->rotations[k].time:channel==1?track->positions[k].time:track->scales[k].time;};
    const auto sample=[&](double sourceTime){return Values(track?SampleTrack(*track,sourceTime,bone.bindLocal):bone.bindLocal,channel);};
    const double duration=PlaybackDuration(clip);
    const bool labels=ImGui::GetContentRegionAvail().y>UiScale(111);
    if(labels){
        char detail[64];std::snprintf(detail,sizeof(detail),T("%zu개 키","%zu keys"),keys);
        RowTitle(JointLabel(selectedBone_),detail);
    }
    if(!keys||duration<=0){
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text,Quiet);
        ImGui::TextWrapped("%s",Checking()?T("이 채널에는 키가 없습니다.","No keys on this channel."):
             T("이 채널에는 키가 없습니다. 관절을 조작하거나 K를 눌러 키를 추가하세요.",
               "No keys on this channel. Pose this joint or press K to add a key."));
        ImGui::PopStyleColor();ImGui::EndChild();return;
    }
    const ImVec2 origin=ImGui::GetCursorScreenPos();
    const float textHeight=ImGui::GetTextLineHeight();
    const float available=ImGui::GetContentRegionAvail().y;
    const bool footer=available>UiScale(105)&&!narrow;
    const float areaHeight=available-(footer?textHeight+style.ItemSpacing.y:0);
    const float margin=labels&&!narrow?UiScale(43):UiScale(6);
    const ImVec2 lo={origin.x+margin,origin.y+UiScale(11)},hi={origin.x+w-UiScale(9),origin.y+areaHeight-UiScale(12)};
    const float width=hi.x-lo.x;
    if(width<UiScale(38)||hi.y<=lo.y){ImGui::EndChild();return;}
    const int n=std::clamp(static_cast<int>(width*.7f),60,420);
    std::array<Components,421> samples;
    float low=FLT_MAX,high=-FLT_MAX;
    for(int k=0;k<=n;++k){
        auto& p=samples[k];p=sample(clip.duration*k/n);
        for(int j=0;j<3;++j){
            // Keep equivalent angles on the same branch at ±180 degrees.
            if(k&&channel==0)p[j]=samples[k-1][j]+std::remainder(p[j]-samples[k-1][j],360.f);
            if(enabled(j)){low=std::min(low,p[j]);high=std::max(high,p[j]);}
        }
    }
    const float padding=std::max((high-low)*.095f,channel==0?1.f:.01f);
    low-=padding;high+=padding;
    const auto x=[&](double t){return lo.x+static_cast<float>(t/duration)*width;};
    const auto y=[&](float value){return hi.y-(hi.y-lo.y)*(value-low)/(high-low);};
    ImGui::InvisibleButton("##curve-scrub",{w,areaHeight});
    const bool hover=ImGui::IsItemHovered(),active=ImGui::IsItemActive();
    auto* draw=ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin,{origin.x+w,origin.y+areaHeight},ImGui::GetColorU32(Field),UiScale(3));
    auto grid=IM_COL32(48,54,60,215);
    for(int k=0;k<=4;++k){
        const float value=low+(high-low)*k*.25f,py=y(value),px=x(duration*k*.25);
        draw->AddLine({lo.x,py},{hi.x,py},grid);
        draw->AddLine({px,lo.y},{px,hi.y},grid);
        if(labels&&!narrow&&k%2==0){
            char label[32];std::snprintf(label,sizeof(label),channel==0?"%.0f":"%.2g",value);
            DrawLabel(draw,{origin.x+UiScale(4),py-textHeight*.5f},{lo.x-UiScale(3),py+textHeight*.5f},label,ImGui::GetColorU32(Quiet));
        }
    }
    if(low<0&&high>0)draw->AddLine({lo.x,y(0)},{hi.x,y(0)},IM_COL32(83,93,103,255));
    const auto cursor=ImGui::GetIO().MousePos.x;
    double probe=duration*std::clamp((cursor-lo.x)/width,0.f,1.f);
    if(hover||active){
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        if(active){
            probe=std::clamp(std::round(probe*settings_.timelineFps)/settings_.timelineFps,0.,duration);
            double snap=-1,nearest=UiScale(4);
            if(!ImGui::GetIO().KeyAlt&&keys<1024){
                for(size_t i=0;i<keys;++i){
                    const auto d=std::abs(x(keyTime(i)/clip.speed)-cursor);
                    if(d<nearest){nearest=d;snap=keyTime(i);}
                }
            }
            if(snap>=0)probe=snap/clip.speed;
            if(!Checking()){bindPose_=false;selectedKeyTime_=snap;}
            SeekDisplay(probe);
        }
        const auto p=sample(probe*clip.speed);
        ImGui::SetTooltip("%.3f s     X %.3g    Y %.3g    Z %.3g",probe,p[0],p[1],p[2]);
        draw->AddLine({x(probe),lo.y},{x(probe),hi.y},ImGui::GetColorU32(Quiet));
    }
    const auto progress=std::clamp(DisplayTime()/duration,0.,1.);
    const float now=x(progress*duration);
    draw->PushClipRect(origin,{origin.x+w,origin.y+areaHeight},true);
    for(int j=0;j<3;++j){
        if(!enabled(j))continue;
        const auto color=ImGui::GetColorU32(axisColors[j]);
        std::array<ImVec2,421> points;
        for(int i=0;i<=n;++i)points[i]={lo.x+width*i/n,y(samples[i][j])};
        draw->AddPolyline(points.data(),n+1,color,UiScale(1.6f));
        if(keys*UiScale(7)<width){
            for(size_t i=0;i<keys;++i){
                const double when=keyTime(i);
                const auto k=std::clamp(static_cast<int>(std::round(n*when/clip.duration)),0,n);
                float value=sample(when)[j];
                if(channel==0)value=samples[k][j]+std::remainder(value-samples[k][j],360.f);
                draw->AddCircleFilled({x(when/clip.speed),y(value)},UiScale(2.35f),color);
            }
        }
    }
    draw->AddLine({now,origin.y},{now,origin.y+areaHeight},ImGui::GetColorU32(Mint),UiScale(1.4f));
    draw->AddTriangleFilled({now-UiScale(5),origin.y},{now+UiScale(5),origin.y},{now,origin.y+UiScale(7)},ImGui::GetColorU32(Mint));
    draw->PopClipRect();
    if(footer){
        char end[36],middle[36];
        std::snprintf(end,sizeof(end),"%.2f s",duration);std::snprintf(middle,sizeof(middle),"%.2f s",duration*.5);
        const float py=origin.y+areaHeight+style.ItemSpacing.y;
        draw->AddText({lo.x-UiScale(2),py},ImGui::GetColorU32(Quiet),"0");
        if(wide)draw->AddText({lo.x+.5f*width-.5f*ImGui::CalcTextSize(middle).x,py},ImGui::GetColorU32(Quiet),middle);
        draw->AddText({hi.x-ImGui::CalcTextSize(end).x,py},ImGui::GetColorU32(Quiet),end);
        ImGui::Dummy({w,textHeight});
    }
    ImGui::EndChild();
}
}

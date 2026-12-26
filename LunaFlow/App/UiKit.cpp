#include "App/UiKit.h"
#include "App/UiFonts.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace LunaFlow::UI {
namespace Glyphs {
#include "../../third_party/lucide/Strokes.inl"
static_assert(std::size(Paths)==static_cast<size_t>(Icon::Count));
}

void DrawIcon(ImDrawList* draw,Icon icon,ImVec2 center,float size,ImU32 color) {
    const auto* p=Glyphs::Paths[static_cast<size_t>(icon)];
    const float scale=size/96,thickness=std::max(1.f,size*.084f);
    while(*p) {
        int count=*p++;
        ImVec2 points[64];
        IM_ASSERT(count<=static_cast<int>(std::size(points)));
        for(int i=0;i<count;++i) {
            points[i]={center.x+(p[0]-48)*scale,center.y+(p[1]-48)*scale};
            p+=2;
        }
        if(count==1){draw->AddCircleFilled(points[0],thickness*.66f,color);continue;}
        const bool closed=points[0].x==points[count-1].x&&points[0].y==points[count-1].y;
        draw->AddPolyline(points,count-closed,color,thickness,closed?ImDrawFlags_Closed:ImDrawFlags_None);
    }
}

void Tip(const char* text){
    if(text&&*text&&ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort|ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",text);
}

void DrawLabel(ImDrawList* draw,ImVec2 min,ImVec2 max,const char* text,ImU32 color,bool bold){
    if(max.x<=min.x||max.y<=min.y)return;
    const auto font=bold?UiFonts::semibold:ImGui::GetFont();
    const float h=ImGui::GetFontSize();
    const ImVec4 clip{min.x,min.y,max.x,max.y};
    draw->AddText(font,h,{std::round(min.x),std::round((min.y+max.y-h)*.5f)},color,text,nullptr,0,&clip);
}

bool IconButton(const char* id,Icon icon,const char* tip,bool selected,const char* label,float width,Button style) {
    const bool accent=style==Button::Accent;
    const float h=ImGui::GetFrameHeight(),s=std::min(h-UiScale(3),UiScale(17));
    const float gap=UiScale(6);
    float w=label?ImGui::CalcTextSize(label).x+s+gap:h;
    const float buttonWidth=width!=0?width:label?w+UiScale(16):h;
    if(accent){
        ImGui::PushStyleColor(ImGuiCol_Button,Mint);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,{.59f,.91f,.83f,1});
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,{.41f,.78f,.69f,1});
    }else if(selected||style==Button::Plain){
        ImGui::PushStyleColor(ImGuiCol_Button,selected?Selected:Clear);
    }
    const bool pressed=ImGui::Button(id,{buttonWidth,h});
    if(accent)ImGui::PopStyleColor(3);
    else if(selected||style==Button::Plain)ImGui::PopStyleColor();
    const auto min=ImGui::GetItemRectMin(),max=ImGui::GetItemRectMax();
    const ImU32 color=ImGui::GetColorU32(accent?Field:selected?Mint:ImGui::GetStyleColorVec4(ImGuiCol_Text));
    if(w>max.x-min.x-UiScale(4))label=nullptr;
    const float x=std::round(label?min.x+(max.x-min.x-w+s)*.5f:(min.x+max.x)*.5f);
    DrawIcon(ImGui::GetWindowDrawList(),icon,{x,std::round((min.y+max.y)*.5f)},s,color);
    if(label)DrawLabel(ImGui::GetWindowDrawList(),{x+s*.5f+gap,min.y},max,label,color);
    Tip(tip);
    return pressed;
}

void Heading(const char* title){
    ImGui::PushFont(UiFonts::semibold,16);ImGui::TextUnformatted(title);ImGui::PopFont();
}
void Caption(const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text,Quiet);ImGui::TextUnformatted(text);ImGui::PopStyleColor();
}
void RowTitle(const char* title,const char* value){
    const auto p=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x,h=ImGui::GetTextLineHeight(),right=p.x+width;
    const float w=ImGui::CalcTextSize(value).x;
    ImGui::Dummy({width,h});
    DrawLabel(ImGui::GetWindowDrawList(),p,{right-w-UiScale(5),p.y+h},title,ImGui::GetColorU32(Quiet));
    DrawLabel(ImGui::GetWindowDrawList(),{right-w,p.y},{right,p.y+h},value,ImGui::GetColorU32(ImGuiCol_Text));
}
void LineGap(){
    ImGui::Dummy({0,UiScale(2)});ImGui::Separator();ImGui::Dummy({0,UiScale(2)});
}
}

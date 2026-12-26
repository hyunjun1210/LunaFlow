#pragma once
#include "App/UiTheme.h"
#include "imgui.h"

namespace LunaFlow::UI {
enum class Icon {
    Move, Rotate, Scale, Frame, Grid, Bone, Box, Save, Import, Export, Undo, Redo, Search,
    Tuning, Down, Eye, Film, Curve, Add, Copy, Loop, Play, Pause, Start, End, Previous, Next,
    Key, Edit, Send, Close, Keyboard, Layers, Trash, Open, Reset, Check, Right, Focus, Count
};

enum class Button { Plain, Surface, Accent };
inline constexpr ImVec4 Mint{.477f,.844f,.752f,1};
inline constexpr ImVec4 Gold{.975f,.74f,.39f,1};
inline constexpr ImVec4 Warning{1,.55f,.49f,1};
inline constexpr ImVec4 Quiet{.644f,.682f,.718f,1};
inline constexpr ImVec4 Panel{.126f,.139f,.155f,1};
inline constexpr ImVec4 Field{.092f,.104f,.117f,1};
inline constexpr ImVec4 Selected{.155f,.284f,.272f,1};
inline constexpr ImVec4 Clear{0,0,0,0};

void DrawIcon(ImDrawList*,Icon,ImVec2 center,float size,ImU32 color);
void Tip(const char* text);
bool IconButton(const char* id,Icon,const char* tip,bool selected=false,
                const char* label=nullptr,float width=0,Button style=Button::Plain);
void Heading(const char* title);
void RowTitle(const char* title,const char* value);
void LineGap();
void Caption(const char* text);
void DrawLabel(ImDrawList*,ImVec2 min,ImVec2 max,const char* text,ImU32 color,bool bold=false);
}

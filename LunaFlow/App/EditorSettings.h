#pragma once
#include <filesystem>

namespace LunaFlow {
struct EditorSettings {
    bool korean=false,vsync=true,showFps=true;
    int frameLimit=120,timelineFps=60,bakeFps=60;
    bool limbIK=true;
};
EditorSettings LoadSettings(const std::filesystem::path&);
void SaveSettings(const std::filesystem::path&,const EditorSettings&);
}

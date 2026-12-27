#pragma once
#include <filesystem>
namespace LunaFlow {
enum class UnityImporter { Missing, Embedded, Declared };
UnityImporter InspectUnityProject(const std::filesystem::path& root);
UnityImporter InstallUnityImporter(const std::filesystem::path& package,const std::filesystem::path& root);
std::filesystem::path CopyUnitySample(const std::filesystem::path& package,const std::filesystem::path& root);
}

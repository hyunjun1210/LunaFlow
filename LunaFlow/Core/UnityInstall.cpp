#include "Core/UnityInstall.h"
#include "Core/EditorCommands.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <stdexcept>

namespace LunaFlow {
namespace {
namespace fs=std::filesystem;
constexpr auto PackageId="com.lunaflow.unity-importer";
nlohmann::json ReadManifest(const fs::path& path){
    if(!fs::is_regular_file(path)||fs::file_size(path)>4*1024*1024)
        throw std::runtime_error("Select a Unity project containing Packages/manifest.json.");
    std::ifstream input(path,std::ios::binary);
    const auto data=nlohmann::json::parse(input,nullptr,false);
    if(!data.is_object())throw std::runtime_error("Invalid Unity manifest. Check this project in Unity.");
    return data;
}
void VerifyImporter(const fs::path& path){
    if(ReadManifest(path/"package.json").value("name","")!=PackageId||
       !fs::is_regular_file(path/"Editor"/"LunaFlowProjectImporter.cs")||
       !fs::is_regular_file(path/"Runtime"/"LunaFlowPlayer.cs"))
        throw std::runtime_error("The importer folder is incomplete or already in use. Check it in Package Manager.");
}
}
UnityImporter InspectUnityProject(const fs::path& root){
    if(root.empty()||!fs::is_directory(root/"Assets")||!fs::is_regular_file(root/"ProjectSettings"/"ProjectVersion.txt"))
        throw std::runtime_error("Choose the Unity project folder containing Assets, Packages and ProjectSettings.");
    std::ifstream file(root/"ProjectSettings"/"ProjectVersion.txt");
    std::string version;
    std::getline(file,version);
    if(version.find("m_EditorVersion: 6000.")==std::string::npos)
        throw std::runtime_error("This importer targets Unity 6. Choose a Unity 6 project or use the FBX bundle.");
    const auto manifest=ReadManifest(root/"Packages"/"manifest.json");
    if(!manifest.contains("dependencies")||!manifest.at("dependencies").is_object())
        throw std::runtime_error("Open the project in Unity to check its package manifest.");
    const auto target=root/"Packages"/PackageId;
    if(fs::exists(target)){VerifyImporter(target);return UnityImporter::Embedded;}
    // Never replace a Package Manager dependency, including file:, Git and registry installs.
    if(manifest.at("dependencies").contains(PackageId))return UnityImporter::Declared;
    return UnityImporter::Missing;
}
UnityImporter InstallUnityImporter(const fs::path& package,const fs::path& root){
    const auto state=InspectUnityProject(root);
    if(state!=UnityImporter::Missing)return state;
    VerifyImporter(package);
    // Publish the directory in one rename. Unity must never see half a package.
    const auto staging=root/(".lunaflow-install-"+NewClipId());
    if(!fs::create_directory(staging))throw std::runtime_error("Could not stage the Unity importer.");
    try{
        for(auto name:{"package.json","Editor.meta","Runtime.meta","README.md","README.md.meta"})
            fs::copy_file(package/name,staging/name);
        for(auto tree:{"Runtime","Editor","Samples~"}){
            for(const auto& file:fs::recursive_directory_iterator(package/tree)){
                if(file.is_symlink())throw std::runtime_error("Unexpected link inside the importer folder.");
                if(!file.is_regular_file())continue;
                const auto ext=file.path().extension();
                if(ext!=".cs"&&ext!=".meta"&&ext!=".asmdef"&&ext!=".shader"&&ext!=".lunaflow")continue;
                const auto dest=staging/file.path().lexically_relative(package);
                fs::create_directories(dest.parent_path());
                fs::copy_file(file.path(),dest);
            }
        }
        VerifyImporter(staging);
        if(InspectUnityProject(root)!=UnityImporter::Missing)
            throw std::runtime_error("The Unity project changed. Select the project again.");
        fs::rename(staging,root/"Packages"/PackageId);
    }catch(...){
        std::error_code ignored;fs::remove_all(staging,ignored);throw;
    }
    return UnityImporter::Embedded;
}
fs::path CopyUnitySample(const fs::path& package,const fs::path& root){
    if(InspectUnityProject(root)==UnityImporter::Missing)throw std::runtime_error("Install the Unity importer first.");
    const auto sample=package/"Samples~"/"AnimatedSample"/"Courier.lunaflow";
    const auto dest=root/"Assets"/"Courier.lunaflow";
    if(!fs::is_regular_file(sample))throw std::runtime_error("The included sample could not be found.");
    if(!fs::copy_file(sample,dest,fs::copy_options::skip_existing))
        throw std::runtime_error("Assets/Courier.lunaflow already exists. Your file was left untouched.");
    return dest;
}
}

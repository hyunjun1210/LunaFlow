#include "Core/AutoRig.h"
#include "Core/EditorCommands.h"
#include "Core/Particles.h"
#include "Core/ProjectIO.h"
#include "Core/UnityInstall.h"
#include "Rendering/RendererDX11.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace LunaFlow;
namespace fs=std::filesystem;
namespace {
void Expect(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void Reject(F fn){try{fn();}catch(const std::exception&){return;}throw std::runtime_error("Expected refusal");}

void WriteSample(const fs::path& dest){
    fs::create_directories(dest.parent_path());
    SaveProject(dest,MakeCourierProject());
}

void TestHandoff(const fs::path& package,const fs::path& root){
    const auto project=root/"Unity project";
    fs::create_directories(project/"Assets");fs::create_directories(project/"Packages");fs::create_directories(project/"ProjectSettings");
    const auto version=project/"ProjectSettings"/"ProjectVersion.txt",manifest=project/"Packages"/"manifest.json";
    Reject([&]{InstallUnityImporter(package,root);});
    std::ofstream(version)<<"m_EditorVersion: 2022.3.0f1\n";
    const std::string external=R"({"dependencies":{"com.lunaflow.unity-importer":"file:../Elsewhere"}})";
    std::ofstream(manifest)<<external;
    Reject([&]{InstallUnityImporter(package,project);});
    std::ofstream(version)<<"m_EditorVersion: 6000.3.19f1\n";
    Expect(InstallUnityImporter(package,project)==UnityImporter::Declared,"Respect existing external package");
    Expect(!fs::exists(project/"Packages"/"com.lunaflow.unity-importer"),"Do not shadow an existing dependency");
    std::ofstream(manifest)<<R"({"dependencies":{}})";
    const auto modified=fs::last_write_time(manifest);
    Expect(InspectUnityProject(project)==UnityImporter::Missing,"New project has no importer");
    Reject([&]{CopyUnitySample(package,project);});
    Expect(InstallUnityImporter(package,project)==UnityImporter::Embedded,"Install embedded importer");
    const auto script=project/"Packages"/"com.lunaflow.unity-importer"/"Runtime"/"LunaFlowPlayer.cs";
    Expect(fs::is_regular_file(script)&&fs::is_regular_file(script.wstring()+L".meta"),"Installed player preserves GUID");
    std::ofstream(script)<<"// a user's changes";
    InstallUnityImporter(package,project);
    Expect(fs::file_size(script)==19&&fs::last_write_time(manifest)==modified,"No overwrite on repeat installation");
    const auto sample=CopyUnitySample(package,project);
    Expect(LoadProject(sample).model.clips.size()==4,"Installed sample imports");
    Reject([&]{CopyUnitySample(package,project);});
}

void Inspect(const fs::path& sample,const fs::path& root){
    const auto project=LoadProject(sample);
    const auto& m=project.model;
    Expect(m.clips.size()==4&&m.skeleton.bones.size()==19&&m.effects.size()==2,"Sample data");
    Expect(!NeedsAutoRig(m)&&SupportsRigChecks(m,0),"Humanoid rig compatibility");
    for(auto check:{RigCheck::Arms,RigCheck::Legs,RigCheck::Torso,RigCheck::Wave}){
        const auto clip=RigCheckClip(m,0,check,"Test");Expect(!clip.tracks.empty(),"Rig diagnostics animate the sample");
    }
    size_t vertices=0,triangles=0;
    for(const auto& mesh:m.meshes){
        vertices+=mesh.vertices.size();triangles+=mesh.indices.size()/3;
        for(const auto& v:mesh.vertices){
            Expect(v.weights[0]==1&&v.joints[0]<mesh.skin.size(),"Every hard surface follows exactly one joint");
            Expect(std::abs(XMVectorGetX(XMVector3Length(XMLoadFloat3(&v.normal)))-1)<.001f,"Unit normals");
        }
        for(size_t i=0;i<mesh.indices.size();i+=3){
            const auto& a=mesh.vertices.at(mesh.indices[i]);
            const auto& b=mesh.vertices.at(mesh.indices[i+1]);const auto& c=mesh.vertices.at(mesh.indices[i+2]);
            const auto face=XMVector3Cross(XMLoadFloat3(&b.position)-XMLoadFloat3(&a.position),XMLoadFloat3(&c.position)-XMLoadFloat3(&a.position));
            Expect(XMVectorGetX(XMVector3Dot(face,XMLoadFloat3(&a.normal)+XMLoadFloat3(&b.normal)+XMLoadFloat3(&c.normal)))>0,"Outward triangle winding for Unity");
        }
    }
    PreviewCamera startup;startup.target=project.cameraTarget;startup.distance=project.cameraDistance;
    startup.yaw=project.cameraYaw;startup.pitch=project.cameraPitch;
    const auto vp=startup.View()*startup.Projection(.86f);
    for(const auto& clip:m.clips){
        auto start=EvaluatePose(m.skeleton,&clip,0),end=EvaluatePose(m.skeleton,&clip,clip.duration);
        for(size_t i=0;i<start.global.size();++i){
            const auto& a=start.global[i];const auto& b=end.global[i];
            Expect(std::abs(a._42-b._42)+std::abs(a._43-b._43)+std::abs(a._41-b._41)<.0001f,"Loop seam");
        }
        for(int frame=0;frame<=120;++frame){
            const auto pose=EvaluatePose(m.skeleton,&clip,clip.duration*frame/120.);
            if(frame%3==0)for(const auto& mesh:m.meshes){
                std::vector<XMFLOAT4X4> projectSkin;
                for(const auto& b:mesh.skin){
                    XMFLOAT4X4 matrix;XMStoreFloat4x4(&matrix,XMLoadFloat4x4(&b.inverseBind)*XMLoadFloat4x4(&pose.global.at(b.bone))*vp);
                    projectSkin.push_back(matrix);
                }
                for(const auto& v:mesh.vertices){
                    const auto point=XMVector3TransformCoord(XMLoadFloat3(&v.position),XMLoadFloat4x4(&projectSkin.at(v.joints[0])));
                    if(std::abs(XMVectorGetX(point))>.995f||std::abs(XMVectorGetY(point))>.995f)
                        throw std::runtime_error("Startup framing clips the sample at "+clip.id+" frame "+std::to_string(frame));
                }
            }
            for(int joint:{15,18})Expect(pose.global[joint]._42>=.152f,"A foot sank below the floor");
        }
    }
    auto privateScene=project;privateScene.model.source=root/"private-directory"/"Local.fbx";
    auto& mat=privateScene.model.materials.front();
    mat.texturePath=root/"private-directory"/"diffuse.png";mat.textureBytes={1,2,3,4};
    const auto share=root/"shareable.lunaflow";
    SaveProject(share,privateScene);
    const auto shared=LoadProject(share);
    Expect(shared.model.source=="Local.fbx"&&shared.model.materials[0].texturePath.empty()&&
           shared.model.materials[0].textureBytes==mat.textureBytes,"Embedded data survives without local folders");
    Expect(SampleParticles(m.effects.front(),.72).size()>10,"Jump thruster emission");
    std::cout<<"Courier: "<<vertices<<" vertices, "<<triangles<<" triangles; 4 motions, 2 emitters\n";
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
    Expect(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)),"DX11");
    RendererDX11 r;r.Initialize(device.Get(),context.Get(),fs::path(LUNAFLOW_SOURCE_DIR)/"Rendering"/"Shaders");
    r.SetModel(m);r.Resize(744,824);
    PreviewCamera camera;r.FitCamera(camera);camera.distance=3.58f;camera.pitch=.093f;
    camera.target={-.04f,1.12f,0};
    RenderOptions options;
    for(size_t i=0;i<4;++i){
        auto& clip=m.clips.at(i);options.activeClip=&clip;options.time=i==2?1.0:i==1?.043:.09;
        camera.yaw=i==2?-.9f:i==1?.72f:i==3?0:-.25f;
        camera.distance=i==2?4.1f:3.58f;
        camera.target.y=i==2?1.33f:1.12f;
        r.Render(m,EvaluatePose(m.skeleton,&clip,options.time),camera,options);
        r.SaveScreenshot(root/(clip.id+".png"));
    }
}
}
int wmain(int argc,wchar_t** argv){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    try{
        if(argc!=3&&argc!=4)throw std::runtime_error("Pass --write or --test and the package path.");
        const fs::path package=argv[2],sample=package/"Samples~"/"AnimatedSample"/"Courier.lunaflow";
        const std::wstring mode=argv[1];
        if(mode==L"--write")WriteSample(sample);
        else if(mode==L"--test"){
            const auto root=fs::current_path()/"test-output"/"courier";fs::create_directories(root);
            Inspect(sample,root);
            const auto fixture=root/NewClipId();
            TestHandoff(package,fixture);
            fs::remove_all(fixture);
            std::cout<<"Courier rig and Unity 6 handoff passed\n";
        }else if(mode==L"--verify-install"&&argc==4){
            const fs::path root=argv[3];
            Expect(fs::is_regular_file(root/".lunaflow-test-project"),"Requires a dedicated test project");
            InstallUnityImporter(package,root);CopyUnitySample(package,root);
        }else throw std::runtime_error("Invalid operation.");
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
    CoUninitialize();return 0;
}

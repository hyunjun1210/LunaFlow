// Optional, read-only sweep for local, metre-scale humanoid test fixtures.
// See Docs/RigEditor.ko.md for sample data and the exact procedure.
#include "Core/AutoRig.h"
#include "Core/EditorCommands.h"
#include "Core/HumanoidMap.h"
#include "Core/LimbIK.h"
#include "Core/MotionRetarget.h"
#include "Core/ProjectIO.h"
#include "Core/RigFit.h"
#include "SkinChecks.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <windows.h>

using namespace LunaFlow;
using namespace LunaFlow::Tests;
namespace fs=std::filesystem;
namespace {
struct Results {int files=0,clips=0,previews=0,targets=0,failures=0;};
XMVECTOR Point(const Pose& p,int i){
    const auto& m=p.global.at(i);
    return XMVectorSet(m._41,m._42,m._43,0);
}
float Length(FXMVECTOR v){return XMVectorGetX(XMVector3Length(v));}

void Exercise(const ModelAsset& model,Results& stats){
    Require(SupportsRigChecks(model,0),"Incomplete or ambiguous check rig");
    const auto& s=model.skeleton;
    const RigFit::HumanoidMap joints(s);
    const auto bind=EvaluatePose(s,nullptr,0);
    for(auto type:{RigCheck::Arms,RigCheck::Legs,RigCheck::Torso,RigCheck::Wave}){
        const auto clip=RigCheckClip(model,0,type,"Check");
        for(int step=0;step<=16;++step){
            const auto p=EvaluatePose(s,&clip,step*clip.duration/16.);
            Skinned(model,p);
            auto drift=[&](const char* name){
                int i=joints.Find(name);
                return Length(Point(bind,i)-Point(p,i));
            };
            Require(drift("hips")<1.e-4f,"Hips drifted");
            if(step==4&&type==RigCheck::Arms){
                Require(drift("lefthand")<1.e-4f&&drift("chest")<1.e-4f&&drift("leftfoot")<1.e-4f,
                        "An unrelated joint moved during a right arm lift");
                Require(drift("righthand")>.045f,"Arm frozen");
            }
            if(step==4&&type==RigCheck::Legs)Require(drift("rightfoot")>.04f,"Foot frozen");
            if(step==7&&type==RigCheck::Wave)Require(drift("righthand")>.04f,"Wave frozen");
            if(step==16)Require(drift("righthand")<1.e-4f&&drift("rightfoot")<1.e-4f,"Loop jumps");
        }
        ++stats.previews;
    }
    for(const char* name:{"lefthand","righthand","leftfoot","rightfoot"}){
        const int i=joints.Find(name);
        Require(IsLimbTip(s,i),"Missing direct two-bone IK chain");
        const int mid=s.bones[i].parent,root=s.bones[mid].parent;
        const auto a=Point(bind,root),b=Point(bind,mid),c=Point(bind,i);
        const float upper=Length(a-b),lower=Length(b-c),total=upper+lower;
        auto dir=XMVector3Normalize(c-a+.15f*XMVectorSet(1,0,-1,0)*total);
        for(float fraction:{.85f,1.40f}){
            XMFLOAT3 goal;
            XMStoreFloat3(&goal,a+dir*(fraction*total));
            auto clip=NewClip("IK",1);
            const bool limited=KeyLimbTarget(clip,s,bind,i,goal,.3);
            Require(limited==(fraction>1),"Bad reach limit");
            const auto p=EvaluatePose(s,&clip,.3);
            Require(Length(Point(p,i)-(a+dir*(std::min(1.f,fraction)*total)))<.0004f*total,"IK goal missed");
            Require(std::abs(Length(Point(p,root)-Point(p,mid))-upper)<.0001f*total&&
                    std::abs(Length(Point(p,mid)-Point(p,i))-lower)<.0001f*total,"IK stretches a limb");
            for(int j=0;j<3;++j)for(int k=0;k<3;++k)
                Require(std::abs(p.global.at(i).m[j][k]-bind.global.at(i).m[j][k])<.0004f,"Wrist or sole rotated");
            Skinned(model,p);
            ++stats.targets;
        }
    }
}

void CheckMotion(const ModelAsset& original,const ModelAsset& target,Results& stats){
    const auto& s=original.skeleton;
    const auto rest=Skinned(original,EvaluatePose(s,nullptr,0));
    const auto& dst=target.skeleton;
    const RigFit::HumanoidMap joints(dst);
    const auto bind=EvaluatePose(dst,nullptr,0);
    for(const auto& c:original.clips){
        if(c.tracks.empty())continue;
        for(int step=0;step<=8;++step){
            auto surface=Skinned(original,EvaluatePose(s,&c,PlaybackDuration(c)*step/8.0));
            for(size_t i=0;i<rest.size();++i)
                Require(Distance(surface[i],rest[i])<7,"Excessive motion in the source clip");
        }
        auto result=AdaptMotion(s,c,dst,{24});
        Require(result.report.mappedBones>=12,"Too few matching bones");
        for(int step=0;step<=10;++step){
            const auto p=EvaluatePose(dst,&result.clip,PlaybackDuration(result.clip)*step/10.);
            for(int i:{joints.Find("lefthand"),joints.Find("righthand")})
                Require(Length(Point(p,i)-Point(bind,i))<4,"Invalid wrist after retargeting");
        }
        ++stats.clips;
    }
}

// The middle of the torso, the other side and the feet must not follow an
// isolated arm rotation. Also catch a bridge made from stretched triangles
// even when all individual vertex weights look plausible.
float CheckSleeves(const ModelAsset& model,const AutoRigReport& rig,const std::vector<XMFLOAT3>& rest){
    const auto hips=rig.joints[RigFit::JHips].position;
    float stretch=1,drift=0;
    for(const bool right:{true,false}){
        const auto upper=right?RigFit::JRightUpperArm:RigFit::JLeftUpperArm;
        const auto arm=rig.joints[upper].position;
        const auto side=[&](const XMFLOAT3& p){
            return ((p.x-hips.x)*rig.forward.z-(p.z-hips.z)*rig.forward.x)*(right?1.f:-1.f);
        };
        auto clip=NewClip("Raise",1);
        SetRotationKey(clip,rig.bones[upper],0,QuaternionFromDegrees({0,0,right?-68.f:68.f}));
        const auto pose=EvaluatePose(model.skeleton,&clip,0);
        const auto moved=Skinned(model,pose);
        float reach=0,leak=0;
        size_t worst=0;
        for(size_t i=0;i<rest.size();++i){
            const auto p=rest[i];
            const float delta=Distance(p,moved[i]);
            if((side(p)<.68f*side(arm)&&p.y<arm.y-.02f*rig.height)||p.y<hips.y-.20f*rig.height){
                if(delta>leak){leak=delta;worst=i;}
            }
            if(side(p)>side(arm))reach=std::max(reach,delta);
        }
        Require(reach>.07f*rig.height,"Arm cannot reach");
        drift=std::max(leak,drift);
        if(leak>=.015f*rig.height){
            const auto& p=rest.at(worst);
            std::cout<<(right?"right":"left")<<" displacement="<<leak<<" at #"<<worst<<" ("
                     <<p.x<<","<<p.y<<","<<p.z<<") upper=("<<arm.x<<","<<arm.y<<","<<arm.z
                     <<") contact="<<rig.separatedContacts<<" height="<<rig.height<<" ";
            throw std::runtime_error("Arm moves the torso or legs");
        }
        size_t offset=0;
        for(const auto& mesh:model.meshes){
            stretch=std::max(stretch,CheckDeformation(mesh,pose,moved,offset));
            offset+=mesh.vertices.size();
        }
    }
    std::cout<<"torso_mm="<<drift*1000.f<<" ";
    return stretch;
}

// Optional local test output only. Keep private character data out of the repository,
// the shipping importer and customer projects. Compare the exact same poses in Unity.
void WriteUnityCase(ModelAsset model,const fs::path& root,int number){
    const auto name="Case-"+std::to_string(number);
    model.clips.clear();model.effects.clear();
    auto add=[&](RigCheck check,const char* id){
        auto clip=RigCheckClip(model,0,check,id);clip.id=id;clip.loop=false;
        model.clips.push_back(std::move(clip));
    };
    add(RigCheck::Arms,"arms");add(RigCheck::Legs,"legs");
    add(RigCheck::Torso,"torso");add(RigCheck::Wave,"wave");
    ProjectData project;project.model=std::move(model);
    project.selectedClipId="arms";project.selectedBonePath=project.model.skeleton.bones.front().path;
    SaveProject(root/"Assets"/"RigCases"/(name+".lunaflow"),project);
    std::ofstream reference(root/"RigReference"/(name+".bin"),std::ios::binary);
    reference.exceptions(std::ios::badbit|std::ios::failbit);
    static_assert(sizeof(XMFLOAT3)==12);
    for(const auto& clip:project.model.clips)for(int i=0;i<=16;++i){
        const auto pose=EvaluatePose(project.model.skeleton,&clip,clip.duration*i/16.);
        const auto positions=Skinned(project.model,pose);
        reference.write(reinterpret_cast<const char*>(positions.data()),
                        static_cast<std::streamsize>(positions.size()*sizeof(XMFLOAT3)));
    }
    reference.close();
}
void Check(const fs::path& path,const ModelAsset& target,Results& stats,const fs::path& unity){
    auto model=ImportScene(path);
    const auto rest=Skinned(model,EvaluatePose(model.skeleton,nullptr,0));
    if(!NeedsAutoRig(model)){
        Exercise(model,stats);
        CheckMotion(model,target,stats);
        // Make a second, unskinned input from the original bind-world surface.
        // Never write the user's files, and don't reuse any joint hints.
        model.skeleton.bones={{"Root","/Root",-1,{}}};
        model.clips={NewClip("Rest",1)};
        model.objects={{"asset","Single",0}};
        size_t index=0;
        for(auto& mesh:model.meshes){
            SkinBinding rigid;
            rigid.bone=0;
            XMStoreFloat4x4(&rigid.inverseBind,XMMatrixIdentity());
            mesh.skin={rigid};
            for(auto& v:mesh.vertices){
                v.position=rest.at(index++);
                v.joints={};
                v.weights={1,0,0,0};
            }
        }
    }
    const auto rig=AutoRig(model);
    const auto fitted=Skinned(model,EvaluatePose(model.skeleton,nullptr,0));
    Require(fitted.size()==rest.size(),"Unexpected change in vertex count");
    for(size_t i=0;i<rest.size();++i)Require(Distance(rest[i],fitted[i])<.00002f,"Bind drift");
    Exercise(model,stats);
    const float stretch=CheckSleeves(model,rig,fitted);
    if(!unity.empty())WriteUnityCase(std::move(model),unity,stats.files);
    std::cout<<"stretch="<<stretch<<" contacts="<<rig.separatedContacts<<" notes="<<rig.warnings.size()<<" ";
    Require(stretch<4.f,"Excessive edge stretch during an arm lift");
    std::cout<<"PASS\n";
}
}

int wmain(int argc,wchar_t** argv){
    try{
        Require(argc>1,"Usage: LunaFlowRigSamples [--unity-fixtures <test project>] <FBX or GLB directory> ...");
        fs::path unity;
        int first=1;
        if(std::wstring(argv[1])==L"--unity-fixtures"){
            Require(argc>3,"Specify a test project and at least one input folder.");
            unity=fs::canonical(argv[2]);first=3;
            Require(fs::is_regular_file(unity/".lunaflow-test-project")&&fs::is_directory(unity/"Assets"),
                    "Unity comparison requires a marked disposable project.");
            Require(!fs::exists(unity/"RigReference")&&!fs::exists(unity/"Assets"/"RigCases"),
                    "Use a fresh test project so no fixtures get overwritten.");
            Require(fs::create_directory(unity/"RigReference")&&fs::create_directory(unity/"Assets"/"RigCases"),
                    "Could not create test output folders.");
        }
        auto target=ImportScene(fs::path(LUNAFLOW_SOURCE_DIR)/"Assets"/"Characters"/"DefaultCharacter.fbx");
        RemoveReferenceImagePlanes(target);
        AutoRig(target);
        Results stats;
        if(!unity.empty())WriteUnityCase(target,unity,0);
        for(int arg=first;arg<argc;++arg){
            int count=0;
            for(const auto& item:fs::recursive_directory_iterator(argv[arg])){
                const auto& path=item.path();
                if(!item.is_regular_file()||(_wcsicmp(path.extension().c_str(),L".glb")&&
                                           _wcsicmp(path.extension().c_str(),L".fbx")))continue;
                ++stats.files;
                ++count;
                std::cout<<path.filename().u8string()<<" ";
                try{Check(path,target,stats,unity);}
                catch(const std::exception& e){++stats.failures;std::cout<<"FAIL "<<e.what()<<"\n";}
            }
            Require(count>0,"No FBX / GLB fixtures in the specified directory");
        }
        std::cout<<"Files "<<stats.files<<", clips "<<stats.clips<<", previews "<<stats.previews
                 <<", IK "<<stats.targets<<", failures "<<stats.failures<<"\n";
        return stats.failures?1:0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}

#include "Core/Scene.h"
#include "SkinChecks.h"
#include "Core/EditorCommands.h"
#include "Core/AutoRig.h"
#include "Core/RigFit.h"
#include "Core/ProjectIO.h"
#include "Core/SceneExporter.h"
#include "Core/SceneAssembly.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <set>
#include <stdexcept>
#include <windows.h>

using namespace LunaFlow;

using namespace LunaFlow::Tests;
static void CheckSuit(const ModelAsset& model,const Pose& pose,const std::vector<XMFLOAT3>& moved) {
    size_t offset=0;
    for(const auto& m:model.meshes){
        if(m.name!="Plane003"){offset+=m.vertices.size();continue;}
        const float stretch=CheckDeformation(m,pose,moved,offset);
        Require(stretch>0 && stretch<3.1f,"No garment edge stretches more than 3.1 times its rest length.");
        return;
    }
    throw std::runtime_error("Missing costume mesh.");
}

// Measure the actual outline, not just a handful of vertices. A triangle
// between sleeve and waist can fill the whole gap with no inverted faces.
static void TestTorsoOutline(const ModelAsset& model,const AutoRigReport& rig){
    using namespace RigFit;
    const auto body=std::find_if(model.meshes.begin(),model.meshes.end(),[](const auto& m){return m.name=="Plane003";});
    Require(body!=model.meshes.end(),"Suit mesh is present.");
    size_t first=0;
    for(auto m=model.meshes.begin();m!=body;++m)first+=m->vertices.size();
    float peak=0;
    auto measure=[&](float right,float left,float elbow,float other){
        auto clip=NewClip("Armpit clearance",1);
        const auto turn=[&](Joint joint,XMFLOAT3 degrees){
            const auto id=rig.bones[joint];
            auto transform=model.skeleton.bones[id].bindLocal;
            transform.rotation=QuaternionFromDegrees(degrees);
            SetTransformKey(clip,id,0,transform);
        };
        turn(JRightUpperArm,{0,0,-right});turn(JLeftUpperArm,{0,0,left});
        turn(JRightForeArm,{0,-elbow,0});turn(JLeftForeArm,{0,other,0});
        const auto vertices=Skinned(model,EvaluatePose(model.skeleton,&clip,0));
        for(int cm=98;cm<=120;++cm){
            const float y=cm*.01f;
            float lo=0,hi=0;
            for(size_t i=0;i<body->indices.size();i+=3)for(size_t j=0;j<3;++j){
                const auto& a=vertices[first+body->indices[i+j]];
                const auto& b=vertices[first+body->indices[i+(j+1)%3]];
                if((a.y<y)==(b.y<y))continue;
                const float x=a.x+(b.x-a.x)*(y-a.y)/(b.y-a.y);
                lo=std::min(lo,x);hi=std::max(hi,x);
            }
            Require(hi>.24f&&lo<-.24f,"Torso stays continuous below both armpits.");
            Require(hi<.32f&&lo>-.32f,"No fabric follows the raised sleeves across the armpit gap.");
            peak=std::max(peak,std::max(hi,-lo));
        }
    };
    measure(105,65,60,0);
    measure(65,105,0,60);
    for(int degrees=55;degrees<=115;degrees+=5)
        for(float elbow:{0.f,18.f,35.f,65.f})measure(float(degrees),float(degrees),elbow,elbow);
    std::cout<<"PASS torso silhouette: 54 poses, 23 cross-sections per pose, max half-width "<<peak<<" m\n";
}

static void TestSkinRepair(const ModelAsset& model,const AutoRigReport& rig){
    using namespace RigFit;
    Require(HasDefaultRig(model),"Recognize stored auto-rigged character.");
    auto saved=model;
    Require(!RefitDefaultSkin(saved),"Freshly fitted skin needs no repair.");
    auto& clip=saved.clips.front();
    clip.name="Rig test";
    const uint32_t arm=rig.bones[JRightUpperArm];
    auto key=saved.skeleton.bones[arm].bindLocal;
    SetTransformKey(clip,arm,0,key);SetTransformKey(clip,arm,clip.duration,key);
    key.rotation=QuaternionFromDegrees({0,0,-100});SetTransformKey(clip,arm,clip.duration*.5,key);
    const auto before=Skinned(saved,EvaluatePose(saved.skeleton,&clip,clip.duration*.5));
    const auto revision=clip.revision;
    // Deliberately corrupt a pocket weight in an old-style saved project.
    auto pocket=std::find_if(saved.meshes.begin(),saved.meshes.end(),[](const auto& m){return m.name=="Plane004";});
    Require(pocket!=saved.meshes.end(),"Has pocket.");
    auto& v=pocket->vertices.front();
    v.joints[0]=static_cast<uint32_t>(pocket->skin.size());v.weights={1,0,0,0};
    const auto bind=EvaluatePose(saved.skeleton,nullptr,0);
    SkinBinding s;s.bone=arm;XMStoreFloat4x4(&s.inverseBind,XMMatrixInverse(nullptr,XMLoadFloat4x4(&bind.global[arm])));
    pocket->skin.push_back(s);
    const auto dir=std::filesystem::path("test-output")/"costume";
    std::filesystem::create_directories(dir);
    ProjectData data;data.selectedClipId=clip.id;data.selectedBonePath=saved.skeleton.bones[arm].path;
    data.time=clip.duration*.5;data.model=std::move(saved);
    SaveProject(dir/"old.lunaflow",data);
    auto reopened=LoadProject(dir/"old.lunaflow");auto& scene=reopened.model;
    Require(HasStrayCostumeWeights(scene),"Old wrist weights in a pocket trigger the repair offer.");
    {
        auto moved=scene;
        Transform placement;placement.translation={1,2,-4};placement.rotation=QuaternionFromDegrees({0,30,0});
        SetObjectTransform(moved,moved.objects.front().root,placement);
        Require(RefitDefaultSkin(moved),"Refit a placed character.");
        const auto placed=Skinned(moved,EvaluatePose(moved.skeleton,&moved.clips.front(),reopened.time));
        for(size_t i=0;i<placed.size();++i){
            XMFLOAT3 goal;
            XMStoreFloat3(&goal,XMVector3TransformCoord(XMLoadFloat3(&before[i]),Matrix(placement)));
            Require(Distance(goal,placed[i])<1e-4f,"Repair preserves object placement in scene space.");
        }
    }
    Require(RefitDefaultSkin(scene)&&!RefitDefaultSkin(scene)&&!HasStrayCostumeWeights(scene),"Stored weights can be repaired exactly once.");
    Require(reopened.selectedBonePath==scene.skeleton.bones[arm].path&&scene.clips.front().revision==revision,"Repair preserves original clip and selection.");
    const auto after=Skinned(scene,EvaluatePose(scene.skeleton,&scene.clips.front(),reopened.time));
    Require(before.size()==after.size(),"Repair preserves vertex count.");
    for(size_t i=0;i<before.size();++i)Require(Distance(before[i],after[i])<1e-4f,"Repaired project preserves all pose samples.");
    ExportFbx(dir/"costume.fbx",scene,30);
    {
        // Assimp 6.0.4 emits a single, uncompressed int32 flag per baked
        // curve. Unity evaluates even flat translation curves as NaN with 0.
        std::ifstream file(dir/"costume.fbx",std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>{file},std::istreambuf_iterator<char>{}};
        const std::string tag="KeyAttrFlags";
        size_t curves=0;
        for(size_t i=bytes.find(tag);i!=std::string::npos;i=bytes.find(tag,i+tag.size())){
            const size_t type=i+tag.size();
            Require(type+17<=bytes.size()&&bytes[type]=='i'&&bytes[type+13]==4,"Baked FBX curves specify linear interpolation.");
            ++curves;
        }
        Require(curves>=scene.skeleton.bones.size()*3,"FBX contains baked key interpolation.");
    }
    const auto imported=ImportScene(dir/"costume.fbx");
    const auto motion=ImportMotion(dir/"costume.fbx");
    Require(motion.meshes.empty()&&motion.clips.size()==1&&!motion.clips.front().tracks.empty(),"Animation-only import skips the character geometry.");
    Require(std::none_of(imported.warnings.begin(),imported.warnings.end(),[](const auto& w){
        return w.find("unweighted vertices")!=std::string::npos;
    }),"Every exported garment piece retains its weights.");
    Require(!NeedsAutoRig(imported)&&!imported.clips.empty(),"Rigged character exports its skin and motion.");
    ExportFbx(dir/"second-pass.fbx",imported,30);
    const auto second=ImportScene(dir/"second-pass.fbx");
    for(const auto* pass:{&imported,&second}){
        Require(pass->skeleton.bones.size()==scene.skeleton.bones.size(),"FBX geometry holders never accumulate as joints.");
        Require(pass->meshes.size()==scene.meshes.size(),"All costume pieces survive both passes.");
        for(size_t i=0;i<scene.meshes.size();++i)
            Require(pass->meshes[i].name==scene.meshes[i].name,"Original mesh names survive re-export.");
        for(size_t i=0;i<scene.skeleton.bones.size();++i)
            Require(pass->skeleton.bones[i].path==scene.skeleton.bones[i].path,"Original joint paths survive re-export.");
    }
    const auto posed=Skinned(imported,EvaluatePose(imported.skeleton,&imported.clips.front(),reopened.time));
    // Importers reorder and split vertices. Compare actual surface extents.
    auto bounds=[](const auto& vertices){
        Require(!vertices.empty(),"Skin has vertices.");
        XMVECTOR lo=XMLoadFloat3(&vertices.front()),hi=lo;
        for(const auto& p:vertices){lo=XMVectorMin(lo,XMLoadFloat3(&p));hi=XMVectorMax(hi,XMLoadFloat3(&p));}
        std::array<XMFLOAT3,2> box;XMStoreFloat3(&box[0],lo);XMStoreFloat3(&box[1],hi);return box;
    };
    const auto a=bounds(before),b=bounds(posed);
    Require(Distance(a[0],b[0])<.002f&&Distance(a[1],b[1])<.002f,"FBX round-trip of the raised mitten stays within 2 mm.");
    std::cout<<"PASS project skin repair and FBX round-trip\n";
}

static void TestRigChecks(const ModelAsset& model,const AutoRigReport& rig,const std::vector<XMFLOAT3>& rest){
    const auto head=rig.bones[RigFit::JHead];
    const auto bind=EvaluatePose(model.skeleton,nullptr,0);const auto headBind=XMLoadFloat4x4(&bind.global.at(head));
    for(const auto check:{RigCheck::Arms,RigCheck::Legs,RigCheck::Torso,RigCheck::Wave}){
        const auto clip=RigCheckClip(model,0,check,"Preview");
        Require(!clip.tracks.empty()&&clip.id.empty(),"A preview is an uncommitted take.");
        float peak=0,glovePeak=0;
        for(int f=0;f<=64;++f){
            const auto pose=EvaluatePose(model.skeleton,&clip,clip.duration*f/64.);
            const auto moved=Skinned(model,pose);
            CheckSuit(model,pose,moved);
            const auto local=XMMatrixInverse(nullptr,XMLoadFloat4x4(&pose.global[head]))*headBind;
            size_t i=0;
            for(const auto& mesh:model.meshes)for(size_t j=0;j<mesh.vertices.size();++j,++i){
                const float d=Distance(moved[i],rest[i]);
                peak=std::max(peak,d);
                if(f==0||f==64)Require(d<1e-4f,"Every example loops back to the exact bind pose.");
                if((check==RigCheck::Arms||check==RigCheck::Wave)&&mesh.name=="Box005"){
                    XMFLOAT3 p;XMStoreFloat3(&p,XMVector3TransformCoord(XMLoadFloat3(&moved[i]),local));
                    Require(p.y<1.56f||std::abs(p.x)>.61f||p.z<-.1f,"No mitten enters the hood during the supplied motions.");
                    glovePeak=std::max(glovePeak,d);
                }
            }
        }
        Require(peak>.1f,"An inspection take exercises the mesh.");
        if(check==RigCheck::Arms||check==RigCheck::Wave)Require(glovePeak>.45f,"Hand rises away from the torso.");
    }
    std::cout<<"PASS editable preview cycles on the real costume\n";
}

// Test the actual garment. A wrist moving in the right direction says
// nothing about whether its sleeve also pulled a strip of belly along.
static void TestCostume(const ModelAsset& model,const AutoRigReport& rig,const std::vector<XMFLOAT3>& bind){
    Require(rig.fittedCostume&&rig.warnings.empty(),"The bundled topology uses fitted landmarks, not the shoulder fallback.");
    for(int side:{-1,1}){
        using namespace RigFit;
        const int arm=side>0?JLeftUpperArm:JRightUpperArm,leg=side>0?JLeftUpperLeg:JRightUpperLeg;
        AnimationClip clip;clip.id="isolation";clip.name="Isolation";clip.duration=1;
        auto key=[&](int joint,XMFLOAT3 degrees){
            const auto bone=rig.bones[joint];auto value=model.skeleton.bones[bone].bindLocal;
            SetTransformKey(clip,bone,0,value);
            value.rotation=QuaternionFromDegrees(degrees);SetTransformKey(clip,bone,1,value);
        };
        key(arm,{0,0,side*100.f});key(arm+1,{0,side*55.f,0});key(arm+2,{0,0,side*20.f});
        auto check=[&](){
            const auto pose=EvaluatePose(model.skeleton,&clip,1);
            CheckSuit(model,pose,Skinned(model,pose));
        };
        check();
        float waist=0,gear=0,hand=0,opposite=0,boot=0,tail=0;
        size_t tested=0;
        for(double t:{.25,.5,.75,1.}){
            const auto raised=Skinned(model,EvaluatePose(model.skeleton,&clip,t));
            size_t i=0;
            for(const auto& m:model.meshes)for(size_t v=0;v<m.vertices.size();++v,++i){
                const auto& p=bind[i];const float d=Distance(p,raised[i]);
                if(m.name=="Plane003"&&p.y>.98f&&p.y<1.18f&&std::abs(p.x)<.25f){
                    waist=std::max(waist,d);++tested;
                }
                if(m.name=="Box004"||m.name=="Plane004"||m.name=="Box014"||m.name=="Box011"||m.name=="Object004")
                    gear=std::max(gear,d);
                if(m.name=="Box005"&&p.x*side>.5f)hand=std::max(hand,d);
                if(p.x*side<-.1f||p.y<.85f)opposite=std::max(opposite,d);
            }
        }
        Require(tested>100&&waist<.0001f&&gear<.0001f,"Raising a sleeve keeps belly, zipper, pocket, cords, hood and tail still.");
        Require(hand>.4f&&opposite<.0001f,"Arm carries its own mitten only.");
        clip.tracks.clear();key(leg,{60,0,side*12.f});key(leg+1,{-85,0,0});key(leg+2,{28,0,0});
        check();
        const auto step=Skinned(model,EvaluatePose(model.skeleton,&clip,1));
        size_t i=0;
        for(const auto& m:model.meshes)for(size_t v=0;v<m.vertices.size();++v,++i){
            const auto& p=bind[i];const float d=Distance(p,step[i]);
            if(m.name=="Box004"||m.name=="Box013")tail=std::max(tail,d);
            if(m.name=="Box003"&&p.x*side>0)boot=std::max(boot,d);
            if(p.x*side<-.01f||p.y>1.02f||m.name=="Box005")Require(d<.0001f,"Knee bend leaves the far leg, torso and both mittens still.");
        }
        Require(tail<.0001f&&boot>.12f,"Leg carries the shoe without dragging the tail.");
        clip.tracks.clear();key(leg,{60,0,0});check();
        clip.tracks.clear();key(leg+1,{-88,0,0});check();
        clip.tracks.clear();key(JChest,{22,side*28.f,side*12.f});key(JSpine,{18,side*10.f,side*8.f});check();
        std::cout<<"PASS costume side="<<side<<" waist="<<waist<<" gear="<<gear<<" hand="<<hand<<" boot="<<boot<<" tail="<<tail<<"\n";
    }
}
// The editor auto-rigs the unskinned default character at startup; check the generated rig on the real asset.
static void TestAutoRig(const ModelAsset& model,const std::vector<XMFLOAT3>& rest){
    Require(NeedsAutoRig(model),"Packaged default character is an unskinned mesh that is offered auto-rig.");
    auto rigged=model;const auto report=AutoRig(rigged);
    Require(!NeedsAutoRig(rigged)&&report.joints.size()==26&&report.bones.size()==26,"Auto rig builds a complete humanoid skeleton.");
    auto joint=[&](const std::string& name){
        for(const auto& j:report.joints)if(j.name==name)return j.position;
        throw std::runtime_error("Missing auto-rig joint "+name);
    };
    Require(report.forward.z<-.99f,"Auto rig finds that the default character faces -Z.");
    const auto hips=joint("Hips"),neck=joint("Neck"),head=joint("Head");
    Require(hips.y>.8f&&hips.y<.95f&&neck.y>1.42f&&neck.y<1.56f&&head.y>neck.y,"Spine joints sit at the pelvis, neck and skull base.");
    for(const float side:{1.f,-1.f}){
        const std::string prefix=side>0?"Left":"Right";
        const auto arm=joint(prefix+"UpperArm"),fore=joint(prefix+"ForeArm"),hand=joint(prefix+"Hand");
        const auto foot=joint(prefix+"Foot"),toes=joint(prefix+"Toes"),toesEnd=joint(prefix+"Toes_End");
        Require(side*arm.x>.18f&&side*arm.x<.32f&&arm.y>1.3f&&arm.y<1.5f,"Shoulders sit at the top of the torso on the anatomical side.");
        Require(side*hand.x>.45f&&side*hand.x<.6f&&hand.y<fore.y&&fore.y<arm.y,"Elbows and wrists follow the A-pose arms.");
        Require(foot.y>toes.y&&toesEnd.z<toes.z-.1f,"Feet point toward the character's front.");
    }
    for(const auto& j:report.joints)if(j.name.rfind("Left",0)==0){
        const auto mirror=joint("Right"+j.name.substr(4));
        Require(std::abs(j.position.x+mirror.x)<.02f&&std::abs(j.position.y-mirror.y)<.02f&&std::abs(j.position.z-mirror.z)<.02f,"Left and right joints mirror each other.");
    }
    std::vector<uint32_t> owners;
    const auto bind=Skinned(rigged,EvaluatePose(rigged.skeleton,nullptr,0),&owners);
    Require(bind.size()==rest.size(),"Auto rig keeps every vertex.");
    float drift=0;size_t above=0,headOwned=0;
    for(size_t i=0;i<bind.size();++i){
        drift=std::max(drift,Distance(bind[i],rest[i]));
        if(rest[i].y>head.y+.05f){++above;if(owners[i]==report.bones[3]||owners[i]==report.bones[4]||owners[i]==report.bones[5])++headOwned;}
    }
    Require(drift<1e-4f,"Auto rig reproduces the modeled bind pose exactly.");
    Require(above>0&&headOwned*1000>=above*995,"The head is weighted to the neck and head bones.");
    TestCostume(rigged,report,bind);
    TestSkinRepair(rigged,report);
    TestTorsoOutline(rigged,report);
    TestRigChecks(rigged,report,bind);
    {
        auto pair=rigged;
        AppendModel(pair,model,"Second");
        Require(NeedsAutoRig(pair,1)&&!NeedsAutoRig(pair,0),"The selected second model needs its own skeleton.");
        const auto second=AutoRig(pair,1);
        Require(second.fittedCostume&&HasDefaultRig(pair,0)&&HasDefaultRig(pair,1),"Both costume fittings remain independently addressable.");
        std::set<std::string> names;
        for(const auto& b:pair.skeleton.bones)Require(names.insert(b.name).second,"Unique FBX bone names for multiple rigs.");
        const auto preview=RigCheckClip(pair,1,RigCheck::Arms,"Second character");
        const auto raised=Skinned(pair,EvaluatePose(pair.skeleton,&preview,.8));
        for(size_t i=0;i<bind.size();++i)Require(Distance(raised[i],bind[i])<1e-4f,"A second rig does not move the first character.");
    }
    // Raising the right upper arm moves the right hand but never the head, legs or left arm.
    auto& rotation=rigged.skeleton.bones[report.bones[12]].bindLocal.rotation;const auto turn=QuaternionFromDegrees({0,0,-50});
    XMStoreFloat4(&rotation,XMQuaternionMultiply(XMLoadFloat4(&rotation),XMLoadFloat4(&turn)));
    const auto posed=Skinned(rigged,EvaluatePose(rigged.skeleton,nullptr,0));
    const auto rightHand=joint("RightHand"),leftArm=joint("LeftUpperArm");
    float handShift=0,stillShift=0;
    for(size_t i=0;i<bind.size();++i){
        const float shift=Distance(bind[i],posed[i]);
        if(Distance(bind[i],rightHand)<.08f)handShift=std::max(handShift,shift);
        if(bind[i].y>head.y+.05f||bind[i].y<hips.y-.1f||bind[i].x>leftArm.x)stillShift=std::max(stillShift,shift);
    }
    Require(handShift>.2f,"Rotating the upper arm carries the hand.");
    Require(stillShift<1e-4f,"Posing one arm leaves the head, legs and other arm in place.");
    std::cout<<"PASS auto-rigged default character: bones="<<report.bones.size()<<", forward=("<<report.forward.x<<", "<<report.forward.y<<", "<<report.forward.z<<"), height="<<report.height
        <<", headVertices="<<headOwned<<"/"<<above<<", maxBindDrift="<<drift<<"\n";
    for(const auto& warning:report.warnings)std::cout<<"Auto rig note: "<<warning<<"\n";
}

int main(){
    try{
        wchar_t executable[32768]{};
        Require(GetModuleFileNameW(nullptr,executable,32768)>0,"Cannot locate packaged character.");
        const auto path=std::filesystem::path(executable).parent_path()/"Characters"/"DefaultCharacter.fbx";
        Require(std::filesystem::is_regular_file(path),"Default character must be packaged beside the application.");
        auto model=ImportScene(path);
        {
            auto raw=model;raw.source="renamed.fbx";
            const auto rig=AutoRig(raw);
            Require(rig.fittedCostume&&rig.meshes==46&&raw.meshes.size()==model.meshes.size(),"Manual auto-rig ignores the reference sheet without discarding the mesh.");
            Require(rig.vertices==45106&&rig.joints.size()==26,"Raw import fits exactly the character, without the reference sheet.");
        }
        const auto references=RemoveReferenceImagePlanes(model);
        Require(!model.meshes.empty()&&!model.skeleton.bones.empty(),"Default character has renderable geometry and a valid hierarchy.");
        Require(!model.clips.empty(),"Default character has an editable motion slot.");
        const auto pose=EvaluatePose(model.skeleton,nullptr,0);
        const float infinity=std::numeric_limits<float>::infinity();
        XMFLOAT3 lower{infinity,infinity,infinity},upper{-infinity,-infinity,-infinity};
        size_t vertices=0,triangles=0,deformableMeshes=0,textures=0;
        for(const auto& mesh:model.meshes){
            Require(!mesh.vertices.empty()&&!mesh.indices.empty(),"Packaged mesh must be nonempty.");
            Require(mesh.material<model.materials.size(),"Packaged mesh material exists.");
            vertices+=mesh.vertices.size();triangles+=mesh.indices.size()/3;
            if(mesh.skin.size()>1)++deformableMeshes;
        }
        const auto rest=Skinned(model,pose);
        for(const auto& world:rest){
            lower={std::min(lower.x,world.x),std::min(lower.y,world.y),std::min(lower.z,world.z)};
            upper={std::max(upper.x,world.x),std::max(upper.y,world.y),std::max(upper.z,world.z)};
        }
        Require(std::max({upper.x-lower.x,upper.y-lower.y,upper.z-lower.z})>1e-6f,"Default character has visible extent.");
        const float height=upper.y-lower.y;
        Require(height>=upper.x-lower.x&&height>=upper.z-lower.z,"Default character stands upright without reference sheets widening its bounds.");
        Require(std::abs(lower.y)<=height*.1f,"Default character stands on the ground plane.");
        for(const auto& material:model.materials){
            if(!material.texturePath.empty()&&material.textureBytes.empty()&&material.textureRGBA.empty()&&!std::filesystem::is_regular_file(material.texturePath))
                throw std::runtime_error("Default character external texture is missing: "+material.texturePath.u8string());
            if(!material.texturePath.empty()||!material.textureBytes.empty()||!material.textureRGBA.empty())++textures;
        }
        std::cout<<"PASS packaged default character: meshes="<<model.meshes.size()<<", vertices="<<vertices<<", triangles="<<triangles
            <<", nodes="<<model.skeleton.bones.size()<<", deformableMeshes="<<deformableMeshes<<", clips="<<model.clips.size()<<", textures="<<textures<<"\n";
        std::cout<<"Bind bounds: ("<<lower.x<<", "<<lower.y<<", "<<lower.z<<") to ("<<upper.x<<", "<<upper.y<<", "<<upper.z<<") meters\n";
        for(size_t i=0;i<model.skeleton.bones.size();++i){const auto& bone=model.skeleton.bones[i];std::cout<<"Node "<<i<<" parent="<<bone.parent<<" "<<bone.path<<"\n";}
        for(const auto& warning:model.warnings)std::cout<<"Import warning: "<<warning<<"\n";
        for(const auto& reference:references)std::cout<<"Hidden modeling reference plane: "<<reference<<"\n";
        TestAutoRig(model,rest);
        return 0;
    }catch(const std::exception& error){std::cerr<<"FAIL: "<<error.what()<<"\n";return 1;}
}

#include "Core/Scene.h"
#include "Core/Particles.h"
#include <algorithm>
#include <cmath>

// Original articulated demo rig. All geometry, skin weights and clips are
// constructed here, with no dependency on imported files or external art.
namespace LunaFlow {
namespace {
enum Joint : uint32_t {
    Root,Hips,Spine,Chest,Neck,Head,Antenna,
    LeftArm,LeftElbow,LeftHand,RightArm,RightElbow,RightHand,
    LeftThigh,LeftKnee,LeftFoot,RightThigh,RightKnee,RightFoot,JointCount
};
enum Finish : uint32_t { Pearl,Slate,Rubber,Amber,Tangerine,Glass,Signal,Chrome,White,Shadow,Count };
constexpr float Thigh=.37f,Shin=.365f,Ankle=.155f,Hip=.875f;
float Power(float x,float e){return std::copysign(std::pow(std::abs(x),e),x);}
struct Builder {
    ModelAsset model;
    Pose bind;
    void joint(const char* name,int parent,float x,float y,float z){
        Transform t;t.translation={x,y,z};
        const auto path=(parent<0?std::string{}:model.skeleton.bones[parent].path)+"/"+name;
        model.skeleton.bones.push_back({name,path,parent,t});
    }
    void finish(const char* name,float r,float g,float b){
        Material mat;mat.name=name;mat.baseColor={r,g,b,1};
        MeshData mesh;mesh.name="Courier "+mat.name;mesh.material=static_cast<uint32_t>(model.materials.size());
        model.materials.push_back(std::move(mat));model.meshes.push_back(std::move(mesh));
    }
    Builder(){
        model.source="Courier";model.objects.push_back({"courier","Courier",Root});
        joint("Root",-1,0,0,0);
        joint("Hips",Root,0,Hip+.085f,0);joint("Spine",Hips,0,.105f,0);
        joint("Chest",Spine,0,.275f,0);joint("Neck",Chest,0,.183f,0);
        joint("Head",Neck,0,.328f,-.018f);joint("Antenna",Head,.235f,.224f,.052f);
        for(float s:{1.f,-1.f}){
            joint(s>0?"LeftUpperArm":"RightUpperArm",Chest,.402f*s,.073f,0);
            const auto arm=s>0?LeftArm:RightArm;
            joint(s>0?"LeftForeArm":"RightForeArm",arm,0,-.321f,0);
            joint(s>0?"LeftHand":"RightHand",arm+1,0,-.286f,0);
        }
        for(float s:{1.f,-1.f}){
            joint(s>0?"LeftUpperLeg":"RightUpperLeg",Hips,.174f*s,-.085f,0);
            const auto leg=s>0?LeftThigh:RightThigh;
            joint(s>0?"LeftLowerLeg":"RightLowerLeg",leg,0,-Thigh,0);
            joint(s>0?"LeftFoot":"RightFoot",leg+1,0,-Shin,0);
        }
        bind=EvaluatePose(model.skeleton,nullptr,0);
        finish("Ceramic",.953f,.948f,.897f);finish("Carbon",.164f,.209f,.264f);
        finish("Joints",.075f,.111f,.159f);finish("Apricot",1.f,.618f,.133f);
        finish("Vermilion",.982f,.301f,.115f);finish("Visor",.035f,.091f,.143f);
        finish("Lights",.301f,1.f,.938f);finish("Alloy",.562f,.671f,.735f);
        finish("Highlights",.997f,1.f,.994f);finish("Seams",.302f,.386f,.45f);
    }
    // Signed superellipsoid. The normal comes from the implicit surface
    // gradient. A single vertex at each pole avoids sliver triangles there.
    void shell(uint32_t bone,Finish material,XMFLOAT3 center,XMFLOAT3 radius,float exponent=.6f,
               int detail=3,XMFLOAT3 angle={},float taper=0){
        auto& mesh=model.meshes[material];
        auto entry=std::find_if(mesh.skin.begin(),mesh.skin.end(),[bone](const SkinBinding& b){return b.bone==bone;});
        const auto palette=static_cast<uint32_t>(entry-mesh.skin.begin());
        const auto transform=XMLoadFloat4x4(&bind.global[bone]);
        if(entry==mesh.skin.end()){
            SkinBinding skin;skin.bone=bone;
            XMStoreFloat4x4(&skin.inverseBind,XMMatrixInverse(nullptr,transform));mesh.skin.push_back(skin);
        }
        const auto q=QuaternionFromDegrees(angle);
        const auto world=XMMatrixRotationQuaternion(XMLoadFloat4(&q))*XMMatrixTranslationFromVector(XMLoadFloat3(&center))*transform;
        const auto first=static_cast<uint32_t>(mesh.vertices.size());
        const int around=detail*4,rows=detail*2;
        const float inverse=2-exponent;
        auto snap=[](float x){return std::abs(x)<1.e-6f?0.f:x;};
        for(int j=0;j<=rows;++j){
            const float v=static_cast<float>(j)/rows;
            const float y=snap(std::sin(XM_PI*(v-.5f))),ring=snap(std::cos(XM_PI*(v-.5f)));
            const float ty=Power(y,exponent),k=1+ty*taper;
            for(int i=0;i<(j==0||j==rows?1:around);++i){
                const float u=static_cast<float>(i)/around;
                const float x=ring*snap(std::cos(XM_2PI*u)),z=ring*snap(std::sin(XM_2PI*u));
                const auto p=XMVectorSet(radius.x*k*Power(x,exponent),radius.y*ty,radius.z*k*Power(z,exponent),1);
                const auto n=XMVectorSet(Power(x,inverse)/(radius.x*k),(Power(y,inverse)-taper*ring*ring/k)/radius.y,
                                         Power(z,inverse)/(radius.z*k),0);
                Vertex vertex;vertex.uv={u,1-v};vertex.joints[0]=palette;vertex.weights[0]=1;
                XMStoreFloat3(&vertex.position,XMVector3TransformCoord(p,world));
                XMStoreFloat3(&vertex.normal,XMVector3Normalize(XMVector3TransformNormal(n,world)));
                mesh.vertices.push_back(vertex);
            }
        }
        const auto last=static_cast<uint32_t>(mesh.vertices.size()-1);
        for(int i=0;i<around;++i){
            const int next=(i+1)%around;
            auto a=first+1+i,b=first+1+next;
            mesh.indices.insert(mesh.indices.end(),{first,a,b});
            for(int j=1;j<rows-1;++j){
                const auto c=a+around,d=b+around;
                mesh.indices.insert(mesh.indices.end(),{a,c,b,b,c,d});a=c;b=d;
            }
            mesh.indices.insert(mesh.indices.end(),{a,last,b});
        }
    }
    void helmet(){
        shell(Head,Pearl,{0,0,0},{.379f,.285f,.297f},.69f,9);
        shell(Head,Shadow,{0,-.024f,-.121f},{.365f,.224f,.218f},.63f,7);
        shell(Head,Rubber,{0,-.018f,-.15f},{.359f,.218f,.207f},.6f,8);
        shell(Head,Glass,{0,-.016f,-.177f},{.337f,.194f,.199f},.61f,9);
        for(float s:{-1.f,1.f}){
            shell(Head,Slate,{.365f*s,-.008f,.014f},{.048f,.148f,.149f},.83f,5);
            shell(Head,Amber,{.4f*s,-.008f,.014f},{.038f,.13f,.13f},.86f,5);
            shell(Head,Tangerine,{.432f*s,-.008f,.014f},{.013f,.091f,.091f},.95f,4);
            shell(Head,Pearl,{.442f*s,-.008f,.014f},{.015f,.073f,.073f},.94f,5);
            shell(Head,Slate,{.456f*s,-.008f,.014f},{.006f,.024f,.024f},1,3);
            // Glass eye wells, illuminated vertical pupils, small cheek dashes.
            shell(Head,Slate,{.125f*s,.006f,-.37f},{.049f,.081f,.009f},.82f,4,{0,-5*s,0});
            shell(Head,Signal,{.125f*s,.008f,-.379f},{.032f,.065f,.012f},.81f,5,{0,-5*s,-4*s});
            shell(Head,White,{.126f*s,.038f,-.39f},{.011f,.019f,.003f},1,3);
            for(int i=0;i<2;++i)shell(Head,Amber,{(.204f+.033f*i)*s,-.057f,-.359f+.009f*i},
                  {.008f,.019f,.005f},.7f,2,{0,-17*s,-22});
            for(int i=0;i<3;++i)shell(Head,Slate,{.265f*s,.149f,.176f-i*.046f},
                  {.013f,.083f,.012f},.65f,2,{0,0,-34*s});
        }
        // Three individual strokes follow the curve of the visor.
        shell(Head,Signal,{0,-.069f,-.377f},{.036f,.007f,.005f},.56f,3);
        for(float s:{-1.f,1.f})shell(Head,Signal,{.044f*s,-.061f,-.377f},{.016f,.007f,.005f},.6f,3,{0,0,31*s});
        shell(Head,Chrome,{-.208f,.118f,-.325f},{.069f,.007f,.015f},.8f,3,{-10,16,10});
        shell(Head,Slate,{.235f,.23f,.052f},{.059f,.044f,.063f},.6f,3);
        shell(Antenna,Amber,{0,.035f,0},{.039f,.029f,.04f},.66f,3);
        shell(Antenna,Slate,{0,.116f,0},{.013f,.089f,.013f},.8f,3);
        shell(Antenna,Tangerine,{0,.207f,0},{.053f,.053f,.053f},1,4);
        shell(Antenna,Amber,{0,.22f,-.009f},{.048f,.046f,.049f},1,4);
        shell(Antenna,White,{-.014f,.239f,-.051f},{.013f,.011f,.007f},1,2);
    }
    void torso(){
        shell(Hips,Rubber,{0,-.018f,0},{.258f,.129f,.169f},.62f,5);
        shell(Hips,Slate,{0,.022f,0},{.278f,.074f,.19f},.49f,5);
        shell(Hips,Chrome,{0,.017f,-.189f},{.086f,.052f,.016f},.44f);
        shell(Hips,Amber,{0,.017f,-.204f},{.062f,.032f,.009f},.46f);
        shell(Spine,Rubber,{0,.044f,0},{.212f,.128f,.147f},.72f,4);
        for(int i=0;i<3;++i)shell(Spine,Shadow,{0,.018f+.039f*i,0},{.22f,.016f,.154f},.55f,4);
        shell(Chest,Chrome,{0,-.061f,0},{.267f,.184f,.18f},.59f,5,{},.13f);
        shell(Chest,Pearl,{0,-.032f,-.008f},{.287f,.19f,.199f},.59f,6,{},.13f);
        // Back-mounted capsule with two thrusters.
        shell(Chest,Slate,{0,-.017f,.192f},{.268f,.238f,.107f},.49f,4);
        shell(Chest,Amber,{0,-.017f,.261f},{.241f,.21f,.09f},.46f,4);
        shell(Chest,Tangerine,{0,-.011f,.341f},{.194f,.14f,.018f},.49f,4);
        for(int i=0;i<4;++i)shell(Chest,Slate,{0,-.072f+i*.042f,.36f},{.117f,.009f,.008f},.47f,2);
        for(float s:{-1.f,1.f}){
            shell(Chest,Slate,{s*.307f,.071f,0},{.086f,.083f,.084f},1,4);
            shell(Chest,Slate,{s*.177f,-.222f,.247f},{.064f,.056f,.063f},.66f,4);
            shell(Chest,Signal,{s*.177f,-.273f,.247f},{.049f,.013f,.046f},.8f,3);
            shell(Chest,Tangerine,{s*.202f,.074f,-.151f},{.044f,.079f,.032f},.42f,3,{0,-12*s,-17*s});
            shell(Chest,Amber,{s*.214f,.09f,-.168f},{.043f,.059f,.019f},.42f,3,{0,-12*s,-17*s});
        }
        shell(Neck,Rubber,{0,.011f,0},{.134f,.128f,.134f},.78f,4);
        shell(Chest,Tangerine,{0,.14f,0},{.25f,.051f,.218f},.7f,5);
        shell(Chest,Amber,{0,.165f,-.018f},{.261f,.046f,.216f},.67f,5,{0,0,-4});
        shell(Chest,Slate,{0,-.042f,-.2f},{.105f,.105f,.029f},.95f,5);
        shell(Chest,Amber,{0,-.042f,-.229f},{.073f,.073f,.01f},1,5);
        shell(Chest,Slate,{.026f,-.023f,-.238f},{.061f,.061f,.008f},1,5);
        shell(Chest,Signal,{.036f,-.025f,-.246f},{.016f,.016f,.004f},1,3);
        for(int i=0;i<3;++i)shell(Chest,i==2?Tangerine:Slate,{.137f+i*.027f,-.104f,-.195f+i*.003f},
                 {.007f,.022f,.008f},.52f,2,{0,-8,-20});
    }
    void limbs(float s){
        const auto arm=s>0?LeftArm:RightArm,leg=s>0?LeftThigh:RightThigh;
        const uint32_t elbow=arm+1,hand=arm+2,knee=leg+1,foot=leg+2;
        shell(arm,Rubber,{0,-.022f,0},{.099f,.092f,.094f},1,4);
        shell(arm,Slate,{0,-.165f,0},{.078f,.144f,.078f},.65f,3);
        shell(arm,Amber,{s*.009f,-.021f,0},{.125f,.107f,.138f},.65f,5);
        shell(arm,Tangerine,{s*.01f,-.09f,0},{.119f,.038f,.128f},.5f,4);
        shell(arm,Pearl,{0,-.177f,0},{.096f,.084f,.103f},.52f,4);
        shell(arm,Chrome,{0,-.245f,0},{.091f,.026f,.096f},.53f);
        shell(elbow,Rubber,{0,0,0},{.083f,.085f,.085f},1,4);
        shell(elbow,Shadow,{s*.077f,0,0},{.015f,.049f,.049f},.92f);
        shell(elbow,Slate,{0,-.143f,0},{.08f,.15f,.081f},.58f,4);
        shell(elbow,Pearl,{0,-.138f,0},{.107f,.112f,.121f},.57f,4,{},-.071f);
        shell(elbow,Amber,{0,-.219f,0},{.113f,.034f,.124f},.53f,4);
        shell(elbow,Slate,{0,-.25f,0},{.097f,.022f,.112f},.54f,4);
        shell(elbow,Slate,{s*.098f,-.137f,0},{.018f,.047f,.059f},.42f,3);
        shell(elbow,Signal,{s*.116f,-.137f,0},{.004f,.013f,.038f},.5f,2);
        // A soft four-finger glove. The palm faces the camera in the wave.
        shell(hand,Slate,{0,-.056f,0},{.093f,.085f,.068f},.72f,4);
        shell(hand,Shadow,{0,-.07f,-.064f},{.052f,.039f,.01f},.8f,3);
        shell(hand,Pearl,{0,-.057f,.043f},{.093f,.058f,.036f},.58f,4);
        for(int i=0;i<3;++i){
            const float extent=i==1?.061f:.048f;
            shell(hand,Slate,{s*(i-1)*.057f,-.132f,0},{.027f,extent,.043f},.58f,3,{0,0,s*(i-1)*6});
        }
        shell(hand,Rubber,{-s*.098f,-.078f,-.023f},{.035f,.058f,.045f},.74f,3,{0,0,-s*30});
        shell(leg,Rubber,{0,0,0},{.109f,.103f,.112f},1,4);
        shell(leg,Slate,{0,-.18f,0},{.098f,.16f,.104f},.67f,4);
        shell(leg,Pearl,{0,-.166f,0},{.124f,.123f,.129f},.54f,4,{},.062f);
        shell(leg,Chrome,{0,-.268f,0},{.116f,.028f,.124f},.55f,4);
        shell(leg,Shadow,{s*.118f,-.16f,0},{.016f,.061f,.054f},.5f,3);
        shell(knee,Rubber,{0,0,0},{.104f,.111f,.101f},1,4);
        shell(knee,Slate,{0,-.011f,-.085f},{.091f,.086f,.047f},.67f,4);
        shell(knee,Amber,{0,-.009f,-.109f},{.076f,.065f,.031f},.7f,4);
        shell(knee,Pearl,{0,-.18f,0},{.121f,.147f,.133f},.58f,4,{},-.08f);
        shell(knee,Shadow,{0,-.291f,0},{.128f,.028f,.138f},.5f,4);
        shell(knee,Rubber,{0,-.336f,0},{.094f,.049f,.104f},.72f,4);
        shell(foot,Rubber,{0,-.121f,-.055f},{.151f,.034f,.243f},.46f,4);
        shell(foot,Chrome,{0,-.092f,-.055f},{.153f,.021f,.246f},.49f,4);
        shell(foot,Amber,{0,-.032f,-.051f},{.15f,.086f,.242f},.58f,5);
        shell(foot,Tangerine,{0,-.029f,.12f},{.151f,.071f,.077f},.48f,4);
        shell(foot,Pearl,{0,-.033f,-.188f},{.147f,.068f,.116f},.55f,4);
        for(int i=0;i<2;++i)shell(foot,Slate,{0,.033f,-.077f+i*.063f},{.113f,.026f,.021f},.53f,3);
        shell(foot,Signal,{s*.149f,-.037f,.063f},{.007f,.015f,.048f},.44f,2);
    }
};

float ease(float x){
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}
float pulse(float t,float start,float peak,float end){
    return t<peak?ease((t-start)/(peak-start)):1-ease((t-peak)/(end-peak));
}

void animate(ModelAsset& m,int action){
    constexpr auto greet=0,walk=1,jump=2;
    const char* ids[]={"courier-wave","courier-walk","courier-jump","courier-idle"};
    const char* names[]={"Signal wave","Walk cycle","Jet jump","Idle"};
    const double duration[]={3.2,1.2,2.4,3.6};
    const int count[]={48,32,48,36};
    AnimationClip clip{ids[action],names[action],duration[action],1,{}};
    for(int i=0;i<=count[action];++i){
        const double t=static_cast<double>(i)*clip.duration/count[action];
        const float u=i==count[action]?0.f:static_cast<float>(i)/count[action];
        const float phase=XM_2PI*u;
        auto key=[&](uint32_t bone,float x,float y=0,float z=0,float height=0){
            auto tr=m.skeleton.bones[bone].bindLocal;
            tr.rotation=QuaternionFromDegrees({x,y,z});tr.translation.y+=height;
            SetTransformKey(clip,bone,t,tr);
        };
        const float breath=std::sin(phase),stride=action==walk?std::cos(phase):0;
        const float signal=action==greet?1-ease((std::min(u,1-u)-.165f)/.195f):0;
        const float sweep=signal*std::sin(phase*4);
        const float squash=action==jump?pulse(u,.01f,.14f,.25f)+.86f*pulse(u,.59f,.675f,.81f):0;
        const float flight=action==jump?std::max(0.f,1.f-std::pow((u-.42f)/.17f,2.f)):0;
        const float thrust=action==jump?pulse(u,.155f,.26f,.65f):0;
        const float settle=action==jump?pulse(u,.66f,.76f,.91f):0;
        const float bounce=action==walk?.008f-.029f*stride*stride:0;
        const float lift=bounce-.19f*squash+.42f*flight+.007f*settle;
        const float sway=action==walk?0.f:breath;
        key(Hips,0,0,0,lift);
        key(Spine,-3-17*squash+3*thrust-2*stride,4*stride,4*signal,.004f*sway);
        key(Chest,2+1.8f*sway-9*squash+5*thrust,-13*stride+7*signal,3*signal+sway,.006f*sway);
        key(Neck,0);
        key(Head,2.f*sway+9*squash-5*thrust,7*stride-12*signal+4*sway,-12*signal+2*sway+3*sweep);
        key(Antenna,4*sway+19*thrust-18*squash,0,-13+6*std::sin(phase*2)+6*sweep);
        for(float s:{1.f,-1.f}){
            const auto arm=s>0?LeftArm:RightArm,leg=s>0?LeftThigh:RightThigh;
            const auto raised=s<0?signal:0;
            const float turn=s*stride;
            key(arm,-8-29*turn-42*squash+57*thrust-9*settle-6*raised+1.6f*sway,
                -s*(5+8*raised),s*(10+2*sway+79*raised+22*thrust+16*flight+7*squash));
            key(arm+1,18-12*turn+6*thrust+9*flight-15*raised,0,s*(2+80*raised+19*sweep));
            key(arm+2,3+3*turn+8*raised,5*s,s*(5*raised+10*sweep-3));
            // Solve the two sagittal joints against an explicit foot target.
            // The stance moves at constant velocity and the recovery arcs up.
            const float cycle=std::fmod(u+(s>0?0.f:.5f),1.f);
            const float recovery=(cycle-.5f)*2;
            const float swing=action==walk&&recovery>0?std::sin(recovery*XM_PI):0.f;
            const float z=action==walk?.194f*(cycle<.5f?4*cycle-1:1-2*ease(recovery)):s*.097f*flight;
            const float height=Hip+lift-Ankle-.141f*swing-(s>0?.538f:.477f)*flight;
            const float d=std::clamp(std::hypot(height,z),.015f,Thigh+Shin);
            auto acosSafe=[](float x){return std::acos(std::clamp(x,-1.f,1.f));};
            const float thigh=XMConvertToDegrees(std::atan2(-z,height)+acosSafe((Thigh*Thigh+d*d-Shin*Shin)/(2*Thigh*d)));
            const float knee=-XMConvertToDegrees(acosSafe((d*d-Thigh*Thigh-Shin*Shin)/(2*Thigh*Shin)));
            key(leg,thigh);key(leg+1,knee);
            key(leg+2,-thigh-knee+swing*(recovery*36-24)-21*flight,-4*s);
        }
    }
    m.clips.push_back(std::move(clip));
}
} // namespace
ModelAsset MakeCourierScene(){
    Builder b;b.helmet();b.torso();b.limbs(1);b.limbs(-1);
    auto& m=b.model;
    for(int i=0;i<4;++i)animate(m,i);
    for(float s:{-1.f,1.f}){
        auto jet=MakeParticleEffect(ParticlePreset::Magic,Chest,"courier-jump",2.4);
        jet.name=s>0?"Port thruster":"Starboard thruster";
        jet.id=s>0?"courier-port":"courier-starboard";
        jet.local.translation={s*.177f,-.274f,.247f};
        jet.local.rotation=QuaternionFromDegrees({180,0,0});
        jet.start=.45;jet.end=1.54;jet.color={.34f,1,.94f,.94f};
        auto& p=jet.particles;
        p.rate=145;p.radius=.038f;p.angle=12;p.startSize=.09f;p.endSize=.008f;
        p.shape=ParticleShape::Cone;p.speed=2.21f;p.lifetime=.31f;p.duration=.74f;p.loop=false;
        p.endColor={.1f,.41f,1,0};p.worldSpace=true;p.seed=s>0?19:23;
        m.effects.push_back(std::move(jet));
    }
    return std::move(m);
}
} // namespace LunaFlow

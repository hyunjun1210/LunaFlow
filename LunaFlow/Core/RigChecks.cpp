#include "Core/RigFit.h"
#include "Core/MotionRetarget.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace LunaFlow::RigFit {
AnimationClip MakeCheck(const SkeletonData& skeleton,const std::array<uint32_t,JointCount>& ids,
                        RigCheck check,std::string name,bool costume) {
    AnimationClip clip;
    clip.name=std::move(name);
    clip.duration=check==RigCheck::Wave?2.4:3.2;
    const auto bind=EvaluatePose(skeleton,nullptr,0);
    const auto point=[&](Joint j){
        const auto& p=bind.global.at(ids[j]);return XMVectorSet(p._41,p._42,p._43,1);
    };
    // Anatomical +X is left. +Y is up. Use the pelvis as the stable reference
    // even if the model arrived looking down +Z or has a rotated root.
    auto across=XMVectorSetY(point(JLeftUpperLeg)-point(JRightUpperLeg),0);
    if(XMVectorGetX(XMVector3LengthSq(across))<1.e-10f)
        across=XMVectorSetY(point(JLeftUpperArm)-point(JRightUpperArm),0);
    if(XMVectorGetX(XMVector3LengthSq(across))<1.e-10f)
        throw std::runtime_error("The rig has no measurable left/right axis.");
    const auto x=XMVector3Normalize(across),up=XMVectorSet(0,1,0,0);
    const XMMATRIX body(x,up,XMVector3Cross(x,up),XMVectorSet(0,0,0,1));
    std::array<XMMATRIX,JointCount> toBody;
    for(int j=0;j<JointCount;++j){
        if(ids[j]==UINT32_MAX)continue;
        const int parent=skeleton.bones.at(ids[j]).parent;
        XMMATRIX parentRotation=XMMatrixIdentity();
        if(parent>=0){
            const auto transform=Decompose(XMLoadFloat4x4(&bind.global.at(parent)));
            parentRotation=XMMatrixRotationQuaternion(XMLoadFloat4(&transform.rotation));
        }
        toBody[j]=parentRotation*XMMatrixTranspose(body);
    }
    // Store rotation channels only. Conjugating by the bind parent axes
    // preserves the original bone rolls, joint offsets and lengths.
    auto key=[&](Joint j,double t,FXMVECTOR delta){
        const auto bone=ids[j];
        if(bone==UINT32_MAX)return;
        auto local=skeleton.bones.at(bone).bindLocal;
        const auto r=XMLoadFloat4(&local.rotation);
        if(costume)XMStoreFloat4(&local.rotation,XMQuaternionNormalize(XMQuaternionMultiply(delta,r)));
        else if(!XMQuaternionIsIdentity(delta)){
            const auto m=XMMatrixRotationQuaternion(r)*toBody[j]*XMMatrixRotationQuaternion(delta)*XMMatrixTranspose(toBody[j]);
            auto q=XMQuaternionNormalize(XMQuaternionRotationMatrix(m));
            if(XMVectorGetX(XMQuaternionDot(r,q))<0)q=-q;
            XMStoreFloat4(&local.rotation,q);
        }
        SetRotationKey(clip,bone,t,local.rotation);
    };
    auto turn=[&](Joint j,double t,XMFLOAT3 degrees) {
        const auto delta=QuaternionFromDegrees(degrees);
        key(j,t,XMLoadFloat4(&delta));
    };
    auto aimSegment=[](FXMVECTOR from,FXMVECTOR to){
        // Preserve the forward axis of a grip. The shortest arc alone has
        // arbitrary roll when a hanging forearm turns nearly 180 degrees.
        const auto forward=XMVectorSet(0,0,-1,0);
        const auto basis=[&](FXMVECTOR segment){
            const auto y=XMVector3Normalize(segment);
            const auto x=XMVector3Normalize(XMVector3Cross(y,forward));
            return XMMATRIX(x,y,XMVector3Cross(x,y),XMVectorSet(0,0,0,1));
        };
        if(XMVectorGetX(XMVector3LengthSq(from))<1.e-12f||
           std::abs(XMVectorGetZ(XMVector3Normalize(from)))>.9f)return ShortestArcRotation(from,to);
        return XMQuaternionNormalize(XMQuaternionRotationMatrix(XMMatrixTranspose(basis(from))*basis(to)));
    };
    auto arm=[&](bool left,bool wave,double t,float lift,float bend,float sway){
        const Joint upper=left?JLeftUpperArm:JRightUpperArm,lower=left?JLeftForeArm:JRightForeArm;
        const Joint hand=left?JLeftHand:JRightHand;
        const float side=left?1.f:-1.f;
        const auto from=XMVector3TransformNormal(point(lower)-point(upper),XMMatrixTranspose(body));
        const auto forearm=XMVector3TransformNormal(point(hand)-point(lower),XMMatrixTranspose(body));
        // A T-pose already has level arms. Reach forward in that case.
        const bool level=XMVectorGetY(XMVector3Normalize(from))>-.32f;
        const auto target=wave?XMVectorSet(side,-.22f,-.34f,0):
            level?XMVectorSet(side,.04f,-.85f,0):XMVectorSet(side,-.12f,-.22f,0);
        const auto raise=aimSegment(from,target);
        const auto aim=wave?XMVectorSet(side*(.34f+.18f*sway),1,-.18f,0):
            level?XMVectorSet(side,-.05f,-1.30f,0):XMVectorSet(side,-.02f,-.43f,0);
        const auto elbow=XMQuaternionMultiply(aimSegment(forearm,aim),XMQuaternionConjugate(raise));
        key(upper,t,XMQuaternionSlerp(XMQuaternionIdentity(),raise,lift));
        key(lower,t,XMQuaternionSlerp(XMQuaternionIdentity(),elbow,bend));
    };
    for(int i=0;i<=32;++i) {
        const double t=i*clip.duration/32;
        const auto ease=[&](float start,float end){
            const float f=std::clamp((static_cast<float>(t)-start)/(end-start),0.f,1.f);
            return f*f*(3-2*f);
        };
        const float right=ease(0,.72f)*(1-ease(.88f,1.6f));
        const float left=ease(1.6f,2.32f)*(1-ease(2.48f,3.2f));
        switch(check) {
        case RigCheck::Arms:
            if(!costume){arm(false,false,t,right,right,0);arm(true,false,t,left,left,0);break;}
            // In this A-pose a 65-degree abduction already reaches shoulder
            // level. Keep the test clear of the oversized dinosaur hood.
            turn(JRightUpperArm,t,{14*right,-12*right,-65*right});turn(JRightForeArm,t,{0,-30*right,15*right});
            turn(JLeftUpperArm,t,{14*left,12*left,65*left});turn(JLeftForeArm,t,{0,30*left,-15*left});
            break;
        case RigCheck::Legs:
            turn(JRightUpperLeg,t,{60*right,0,-10*right});turn(JRightLowerLeg,t,{-85*right,0,0});
            turn(JRightFoot,t,{26*right,0,0});
            turn(JLeftUpperLeg,t,{60*left,0,10*left});turn(JLeftLowerLeg,t,{-85*left,0,0});
            turn(JLeftFoot,t,{26*left,0,0});
            break;
        case RigCheck::Torso: {
            const float yaw=right-left;
            turn(JSpine,t,{3*(right+left),15*yaw,-7*yaw});
            turn(JChest,t,{6*(right+left),24*yaw,-10*yaw});
            turn(JNeck,t,{0,-12*yaw,5*yaw});
            break;
        }
        case RigCheck::Wave: {
            const float lift=ease(0,.62f)*(1-ease(1.66f,2.4f));
            const float bend=ease(.12f,.7f)*(1-ease(1.78f,2.4f));
            const float sway=ease(.42f,.8f)*(1-ease(1.56f,1.91f))*
                std::sin((static_cast<float>(t)-.52f)*XM_2PI/.55f);
            if(costume){
                turn(JRightShoulder,t,{0,0,-4*lift});
                turn(JRightUpperArm,t,{10*lift,-18*lift,-56*lift});
                turn(JRightForeArm,t,{0,-5*bend,-26*bend+3*sway});
            }else arm(false,true,t,lift,bend,sway);
            turn(JRightHand,t,{0,0,-10*bend+15*sway});
            turn(JSpine,t,{0,3*lift,3*lift});
            turn(JNeck,t,{0,-3*bend,(costume?-10.f:-5.f)*bend});
            turn(JLeftUpperArm,t,{0,0,5*lift});
            break;
        }
        }
    }
    for(auto& track:clip.tracks){
        // Preserve the two endpoints of each hold. Removing only its interior
        // avoids dozens of identical keys while the opposite arm is moving.
        auto same=[](const auto& a,const auto& b){
            return XMVector4Equal(XMLoadFloat4(&a.value),XMLoadFloat4(&b.value));
        };
        auto& keys=track.rotations;
        for(size_t i=keys.size()-1;i>1;--i)
            if(same(keys[i-2],keys[i-1])&&same(keys[i-1],keys[i]))keys.erase(keys.begin()+(i-1));
    }
    clip.revision=0;
    return clip;
}
}

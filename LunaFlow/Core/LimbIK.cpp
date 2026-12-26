#include "Core/LimbIK.h"
#include "Core/MotionRetarget.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace LunaFlow {
namespace {
struct Chain {int upper,middle,tip;bool foot,left;};
bool Resolve(const SkeletonData& skeleton,int tip,Chain& chain){
    const auto& bones=skeleton.bones;
    if(tip<0||static_cast<size_t>(tip)>=bones.size())return false;
    const int middle=bones[tip].parent;
    if(middle<0||middle>=tip)return false;
    const int upper=bones[middle].parent;
    if(upper<0||upper>=middle)return false;
    const auto name=HumanoidName(skeleton,tip);
    const bool left=name=="lefthand"||name=="leftfoot";
    const bool foot=name=="leftfoot"||name=="rightfoot";
    if(!left&&!foot&&name!="righthand")return false;
    const std::string side=left?"left":"right";
    if(HumanoidName(skeleton,middle)!=side+(foot?"lowerleg":"forearm")||
       HumanoidName(skeleton,upper)!=side+(foot?"upperleg":"upperarm"))return false;
    chain={upper,middle,tip,foot,left};
    return true;
}
float Length(FXMVECTOR v){return XMVectorGetX(XMVector3Length(v));}
float Dot(FXMVECTOR a,FXMVECTOR b){return XMVectorGetX(XMVector3Dot(a,b));}
XMVECTOR Point(const Pose& pose,int bone){
    const auto& m=pose.global.at(bone);return XMVectorSet(m._41,m._42,m._43,0);
}
XMVECTOR Orthogonal(FXMVECTOR v,FXMVECTOR axis){return v-axis*Dot(v,axis);}
XMMATRIX Rotation(const Pose& pose,int index){
    if(index<0)return XMMatrixIdentity();
    const auto t=Decompose(XMLoadFloat4x4(&pose.global.at(index)));
    const auto& s=t.scale;
    const auto largest=std::max({s.x,s.y,s.z});
    if(largest<1.e-7f||std::min({s.x,s.y,s.z})<largest*.999f)
        throw std::runtime_error("The IK chain requires a uniform positive scale. Turn off IK to edit translations.");
    return XMMatrixRotationQuaternion(XMLoadFloat4(&t.rotation));
}
XMVECTOR BendDirection(const SkeletonData& s,const Pose& p,const Chain& chain,
                        FXMVECTOR along,FXMVECTOR upper,FXMVECTOR reach){
    const auto rest=XMVector3Normalize(reach);
    const auto offset=Orthogonal(upper,rest);
    if(Length(offset)>.025f*Length(upper))
        return XMVector3Normalize(XMVector3Rotate(offset,ShortestArcRotation(rest,along)));

    // A straight chain has no preferred plane. Derive one from this body's
    // own torso so the knee bends forward and the elbow bends backward.
    XMVECTOR side=XMVectorSet(1,0,0,0);
    for(int i=s.bones[chain.upper].parent;i>=0;){
        const auto name=HumanoidName(s,i);
        if(name=="chest"||name=="hips"||name=="spine"){
            const auto axis=XMVectorSetY(Point(p,chain.upper)-Point(p,i),0);
            if(Length(axis)>1.e-6f)side=XMVector3Normalize(axis)*(chain.left?1.f:-1.f);
            break;
        }
        const int next=s.bones[i].parent;
        if(next>=i)throw std::runtime_error("Invalid IK hierarchy.");
        i=next;
    }
    const auto up=XMVectorSet(0,1,0,0);
    auto bend=Orthogonal(XMVector3Cross(side,up)*(chain.foot?-1.f:1.f),along);
    if(Length(bend)<.01f)bend=Orthogonal(-up,along);
    return XMVector3Normalize(bend);
}
}
bool IsLimbTip(const SkeletonData& skeleton,int tip){
    Chain chain{};
    return Resolve(skeleton,tip,chain);
}
bool KeyLimbTarget(AnimationClip& clip,const SkeletonData& s,const Pose& pose,int tip,
                   const XMFLOAT3& goal,double time){
    Chain ids{};
    if(!Resolve(s,tip,ids))throw std::runtime_error("Select a hand or foot with a two-bone chain.");
    if(!std::isfinite(time)||time<0||!std::isfinite(goal.x)||!std::isfinite(goal.y)||!std::isfinite(goal.z))
        throw std::runtime_error("Invalid IK target or key time.");
    const auto start=Point(pose,ids.upper),mid=Point(pose,ids.middle),end=Point(pose,tip);
    const float a=Length(mid-start),b=Length(end-mid);
    const auto aim=XMLoadFloat3(&goal)-start;
    const float d=Length(aim);
    if(!std::isfinite(a+b+d)||std::min(a,b)<1.e-6f)throw std::runtime_error("Invalid IK limb length.");
    const auto fallback=Length(end-start)>1.e-6f?end-start:mid-start;
    const auto axis=XMVector3Normalize(d>1.e-6f?aim:fallback);
    const float distance=std::clamp(d,std::abs(a-b),a+b);
    // Evaluate the singular limits explicitly. At the root an equal-length
    // limb folds onto itself, and at full reach both segments are collinear.
    const bool folded=distance<=1.e-6f*(a+b);
    const float projected=folded?0.f:distance>=a+b?a:distance<=std::abs(a-b)?
        (a<b?-a:a):.5f*(distance+(a-b)*(a+b)/distance);
    const float height=std::sqrt(std::max(0.f,(a-projected)*(a+projected)));
    const auto pole=BendDirection(s,pose,ids,axis,mid-start,fallback);
    const auto joint=start+axis*projected+pole*height;
    const auto clamped=start+axis*distance;

    // DirectX uses row vectors. Aim the upper bone first, then bend the
    // lower one relative to its new parent, keeping the grip/sole level.
    const auto parent=Rotation(pose,s.bones[ids.upper].parent);
    const auto swing=ShortestArcRotation(mid-start,joint-start);
    const auto swingMatrix=XMMatrixRotationQuaternion(swing);
    const auto upper=Rotation(pose,ids.upper)*swingMatrix;
    const auto bend=ShortestArcRotation(XMVector3Rotate(end-mid,swing),clamped-joint);
    const auto lower=Rotation(pose,ids.middle)*swingMatrix*XMMatrixRotationQuaternion(bend);
    const auto hand=XMMatrixRotationQuaternion(XMLoadFloat4(&pose.local.at(tip).rotation))*Rotation(pose,ids.middle);
    const XMMATRIX local[]{upper*XMMatrixTranspose(parent),lower*XMMatrixTranspose(upper),hand*XMMatrixTranspose(lower)};
    const int bones[]{ids.upper,ids.middle,tip};
    XMFLOAT4 keys[3];
    for(int i=0;i<3;++i){
        auto q=XMQuaternionNormalize(XMQuaternionRotationMatrix(local[i]));
        if(XMQuaternionIsNaN(q)||XMQuaternionIsInfinite(q))throw std::runtime_error("Invalid IK rotation.");
        if(XMVectorGetX(XMQuaternionDot(q,XMLoadFloat4(&pose.local.at(bones[i]).rotation)))<0)q=-q;
        XMStoreFloat4(&keys[i],q);
    }
    for(int k=0;k<3;++k)SetRotationKey(clip,bones[k],time,keys[k]);
    return folded||std::abs(d-distance)>1.e-5f*(a+b);
}
}

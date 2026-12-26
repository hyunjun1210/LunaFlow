#pragma once
#include "Core/Scene.h"
#include <string_view>

namespace LunaFlow {
// Shared by retargeting, the rig checks and the editor. Original node names
// and paths are left intact for export and for exact track matching.
std::string HumanoidName(std::string_view node);
std::string HumanoidName(const SkeletonData&,size_t bone);
XMVECTOR ShortestArcRotation(FXMVECTOR from,FXMVECTOR to);
struct ProportionSettings {
    int fps=30;
    bool handIK=true,footIK=true,balance=true;
};
struct ProportionReport {
    float sourceHeight=0,targetHeight=0,heightRatio=1;
    int mappedBones=0,totalBones=0,reachCorrections=0,groundCorrections=0,bodyCorrections=0,balanceCorrections=0;
    int groundWarnings=0,bodyWarnings=0,poseWarnings=0;
    std::vector<std::string> unmatchedBones;
};
struct ProportionResult {AnimationClip clip;ProportionReport report;};
ProportionResult AdaptMotion(const SkeletonData& source,const AnimationClip&,const SkeletonData& target,const ProportionSettings& settings={});
// Checks use joint positions and a torso capsule, not mesh-level collision tests.
ProportionReport InspectMotion(const SkeletonData&,const AnimationClip&,int fps=30);
}

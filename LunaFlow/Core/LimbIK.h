#pragma once
#include "Core/Scene.h"

namespace LunaFlow {
// Only a direct upper/lower/hand or thigh/shin/foot chain can use this tool.
bool IsLimbTip(const SkeletonData&,int tip);
// Aim at a world-space target, preserving both lengths and tip orientation.
// Returns true if the target was clamped to the reachable interval.
bool KeyLimbTarget(AnimationClip&,const SkeletonData&,const Pose&,int tip,
                   const XMFLOAT3& goal,double sourceTime);
}

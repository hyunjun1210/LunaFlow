#pragma once
#include "Core/AutoRig.h"
#include <string_view>

namespace LunaFlow::RigFit {
enum Joint {
    JHips, JSpine, JChest, JNeck, JHead, JHeadTop,
    JLeftShoulder, JLeftUpperArm, JLeftForeArm, JLeftHand, JLeftHandEnd,
    JRightShoulder, JRightUpperArm, JRightForeArm, JRightHand, JRightHandEnd,
    JLeftUpperLeg, JLeftLowerLeg, JLeftFoot, JLeftToes, JLeftToesEnd,
    JRightUpperLeg, JRightLowerLeg, JRightFoot, JRightToes, JRightToesEnd,
    JointCount
};
struct Influence { std::array<uint8_t, 4> joints{}; std::array<float, 4> weights{}; };
using Landmarks = std::array<XMFLOAT3, JointCount>;
bool FitSegmented(const std::vector<XMFLOAT3>& points,const std::vector<uint32_t>& triangles,
                  const std::vector<uint32_t>& weld,size_t count,Landmarks& joints,
                  std::vector<Influence>& skin,bool& reverse);
void RefineHumanoidSkin(const Landmarks&, const std::vector<XMFLOAT3>& points,
                        const std::vector<uint32_t>& triangles, const std::vector<uint32_t>& weld,
                        std::vector<Influence>&,std::vector<int8_t>& contactLabels);
int SeparateWristContacts(MeshData&,size_t first,const std::vector<uint32_t>& weld,
                          const std::vector<int8_t>& labels,const XMFLOAT3& forward,float maxWidth);

inline std::string_view PartName(std::string_view name) {
    if (name.substr(0,7) == "Object_") {
        // SceneAssembly prefixes a numeric object ID. Keep any suffix such
        // as _End in the actual joint name.
        const auto end=name.find_first_not_of("0123456789",7);
        if(end!=name.npos&&end>7&&name[end]=='_')name.remove_prefix(end+1);
    }
    return name;
}
bool CostumeBody(const ModelAsset&, const std::vector<size_t>& meshes, size_t& index);
AnimationClip MakeCheck(const SkeletonData&,const std::array<uint32_t,JointCount>&,RigCheck,std::string,bool costume);

// Asset-specific fit. False leaves unrelated geometry on the general voxel solver.
bool FitCostume(const ModelAsset&, const std::vector<size_t>& meshes, const std::vector<size_t>& offsets,
                const std::vector<XMFLOAT3>& positions, Landmarks&, std::vector<Influence>&);
}

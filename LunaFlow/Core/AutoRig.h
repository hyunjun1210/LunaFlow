#pragma once
#include "Core/Scene.h"

namespace LunaFlow {
struct AutoRigJoint { std::string name; XMFLOAT3 position{}; };
struct AutoRigReport {
    int object = -1;
    std::vector<uint32_t> bones;      // New skeleton indices, in AutoRig joint order.
    std::vector<AutoRigJoint> joints; // Bone names and bind-pose world positions.
    std::vector<std::string> warnings;
    std::vector<size_t> references; // Original indices of modeling sheets excluded from the fit.
    size_t vertices = 0, meshes = 0;
    float height = 0;
    int separatedContacts = 0; // Tiny closed wrist/hip bridges removed from the generated mesh.
    bool fittedCostume = false; // The shipped character's topology and tailored skin matched.
    XMFLOAT3 forward{0, 0, -1};
};
// The requested object, or the object owning the most mesh vertices; -1 when there is nothing to rig.
int AutoRigObject(const ModelAsset&, int object = -1);
// True for an unskinned mesh object that has no hips/head/hand hierarchy.
bool NeedsAutoRig(const ModelAsset&, int object = -1);
// Fits a humanoid skeleton to the bind-pose surface and skins the object's meshes with geodesic voxel weights.
// The model is left unchanged when this throws.
struct AutoRigOptions {
    bool separateContacts=true; // Disable to preserve the original triangle indices.
    bool removeCostumeReference=false; // Only for a verified match to the packaged model.
};
AutoRigReport AutoRig(ModelAsset&, int object = -1, AutoRigOptions = {});
// Existing .lunaflow files contain baked skin weights. Keep all joint names,
// bind transforms, animation tracks, and attachments when replacing the weights.
bool HasDefaultRig(const ModelAsset&, int object = -1);
bool HasStrayCostumeWeights(const ModelAsset&, int object = -1);
bool RefitDefaultSkin(ModelAsset&, int object = -1);
enum class RigCheck { Arms, Legs, Torso, Wave };
// Checks are available for unambiguous humanoid chains on the chosen object.
bool SupportsRigChecks(const ModelAsset&, int object = -1);
// A transient take. Assign a project ID only when the user keeps it.
AnimationClip RigCheckClip(const ModelAsset&, int object, RigCheck, std::string name);
}

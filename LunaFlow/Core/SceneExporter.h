#pragma once
#include "Core/Scene.h"

namespace LunaFlow {
namespace FbxDetail {
// Each geometry needs a dedicated, unanimated owner node in the FBX file.
inline std::string MeshPrefix(unsigned index) {
    return "__LunaFlowMesh_" + std::to_string(index) + "_";
}
}
// Exports mesh, materials, skin, bind hierarchy, and edited clips as FBX takes.
void ExportFbx(const std::filesystem::path&,const ModelAsset&,double fps=60);
}

#pragma once
#include "Core/Scene.h"
#include <cmath>
#include <algorithm>
#include <stdexcept>

namespace LunaFlow::Tests {
inline void Require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
// World-space positions of every vertex, validating the skin palette on the way.
inline std::vector<XMFLOAT3> Skinned(const ModelAsset& model,const Pose& pose,std::vector<uint32_t>* owners=nullptr){
    std::vector<XMFLOAT3> positions;
    for(const auto& mesh:model.meshes)for(const auto& vertex:mesh.vertices){
        XMVECTOR position=XMVectorZero();float sum=0,best=0;uint32_t owner=0;
        for(size_t k=0;k<vertex.weights.size();++k){
            const float weight=vertex.weights[k];
            Require(std::isfinite(weight)&&weight>=0,"skin weights are finite and positive.");
            if(weight==0)continue;
            Require(vertex.joints[k]<mesh.skin.size(),"skin palette index exists.");
            const auto& binding=mesh.skin[vertex.joints[k]];
            Require(binding.bone<pose.global.size(),"skin bone exists.");
            position+=XMVector3TransformCoord(XMLoadFloat3(&vertex.position),XMLoadFloat4x4(&binding.inverseBind)*XMLoadFloat4x4(&pose.global[binding.bone]))*weight;
            sum+=weight;if(weight>best){best=weight;owner=binding.bone;}
        }
        Require(std::abs(sum-1)<.001f,"skin weights sum to one.");
        XMFLOAT3 world;XMStoreFloat3(&world,position);
        Require(std::isfinite(world.x)&&std::isfinite(world.y)&&std::isfinite(world.z),"character geometry is finite.");
        positions.push_back(world);if(owners)owners->push_back(owner);
    }
    return positions;
}
// Compare face normals with transported rest normals, so that a rotated
// sleeve is not mistaken for a fold. Return the worst edge stretch.
inline float CheckDeformation(const MeshData& m,const Pose& pose,const std::vector<XMFLOAT3>& moved,size_t offset){
    std::vector<XMFLOAT4X4> palette(m.skin.size());
    for(size_t i=0;i<m.skin.size();++i){
        const auto& s=m.skin[i];
        XMStoreFloat4x4(&palette[i],XMLoadFloat4x4(&s.inverseBind)*XMLoadFloat4x4(&pose.global.at(s.bone)));
    }
    float stretch=0;
    for(size_t i=0;i<m.indices.size();i+=3){
        uint32_t id[3];XMVECTOR p[3],q[3];
        for(int j=0;j<3;++j){
            id[j]=m.indices[i+j];p[j]=XMLoadFloat3(&m.vertices[id[j]].position);q[j]=XMLoadFloat3(&moved.at(offset+id[j]));
        }
        auto rest=XMVector3Cross(p[1]-p[0],p[2]-p[0]),actual=XMVector3Cross(q[1]-q[0],q[2]-q[0]);
        XMVECTOR expected=XMVectorZero();
        for(int j=0;j<3;++j){
            const auto& v=m.vertices[id[j]];
            for(int k=0;k<4;++k)if(v.weights[k]>0)
                expected+=XMVector3TransformNormal(rest,XMLoadFloat4x4(&palette.at(v.joints[k])))*v.weights[k];
            const float before=XMVectorGetX(XMVector3Length(p[j]-p[(j+1)%3]));
            if(before>1e-5f)stretch=std::max(stretch,XMVectorGetX(XMVector3Length(q[j]-q[(j+1)%3]))/before);
        }
        Require(XMVectorGetX(XMVector3Dot(actual,expected))>=0,"Moving a limb turned a triangle inside out.");
    }
    return stretch;
}
inline float Distance(const XMFLOAT3& a,const XMFLOAT3& b){return XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-XMLoadFloat3(&b)));}
}

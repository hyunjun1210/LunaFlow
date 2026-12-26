#include "Core/RigFit.h"
#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace LunaFlow::RigFit {
namespace {
using Edge=std::pair<uint32_t,uint32_t>;
using Faces=std::vector<uint32_t>;

// The two rims must be simple directed rings. A cap may only use the existing
// boundary vertices, with every triangle facing out of the corresponding side.
bool Cap(const MeshData& mesh,const std::vector<Edge>& edges,FXMVECTOR normal,float limit,Faces& caps){
    if(edges.size()<3||edges.size()>14)return false;
    Faces ring;
    auto id=edges.front().first;
    for(size_t i=0;i<edges.size();++i){
        if(std::find(ring.begin(),ring.end(),id)!=ring.end())return false;
        ring.push_back(id);
        auto next=std::find_if(edges.begin(),edges.end(),[&](auto e){return e.first==id;});
        if(next==edges.end())return false;
        id=next->second;
    }
    if(id!=ring.front())return false;
    auto vertex=[&](size_t i){return XMLoadFloat3(&mesh.vertices[ring[i]].position);};
    float best=limit*limit*1.e-5f;
    Faces result;
    for(size_t root=0;root<ring.size();++root){
        Faces candidate;
        float score=limit*limit;
        for(size_t k=1;k+1<ring.size();++k){
            const auto cross=XMVector3Cross(vertex(k)-vertex(0),vertex(k+1)-vertex(0));
            score=std::min(score,XMVectorGetX(XMVector3Dot(cross,normal)));
            candidate.insert(candidate.end(),{ring[0],ring[k],ring[k+1]});
        }
        if(score>best){best=score;result=std::move(candidate);}
        std::rotate(ring.begin(),ring.begin()+1,ring.end());
    }
    if(result.empty())return false;
    caps.insert(caps.end(),result.begin(),result.end());
    return true;
}

bool Separate(MeshData& mesh,size_t offset,const std::vector<uint32_t>& weld,
              const std::vector<int8_t>& labels,int side,FXMVECTOR outward,float limit){
    // Only examine triangles between confirmed wrist and hip cross-sections.
    // Ordinary seams, planes, shared materials and open boundaries are left alone.
    const auto& faces=mesh.indices;
    if(faces.size()%3)return false;
    std::vector<size_t> remove;
    std::vector<Edge> rim[2];
    std::set<uint32_t> touched;
    for(size_t i=0;i<faces.size();i+=3){
        int v[3];
        for(int k=0;k<3;++k)v[k]=labels[weld[offset+faces[i+k]]];
        if(std::abs(v[0])!=side||std::abs(v[1])!=side||std::abs(v[2])!=side)continue;
        if(v[0]==v[1]&&v[0]==v[2])continue;
        if(remove.size()>=28)return false;
        remove.push_back(i);
        for(int k=0;k<3;++k){
            const int next=(k+1)%3;
            if(v[k]==v[next])rim[v[k]>0].emplace_back(faces[i+k],faces[i+next]);
            touched.insert(faces[i+k]);
        }
    }
    if(remove.size()<6||touched.size()!=remove.size())return false;
    for(auto a:touched)for(auto b:touched){
        const auto d=XMLoadFloat3(&mesh.vertices[a].position)-XMLoadFloat3(&mesh.vertices[b].position);
        if(XMVectorGetX(XMVector3LengthSq(d))>limit*limit)return false;
    }
    Faces caps;
    if(!Cap(mesh,rim[0],outward,limit,caps)||!Cap(mesh,rim[1],-outward,limit,caps))return false;
    if(caps.size()+12!=remove.size()*3)return false;

    // A micro-contact is a tube. Require a closed manifold on both sides
    // before and after the change, including any preexisting cap diagonals.
    std::map<Edge,int> initial,closed;
    auto count=[&](auto& edges,const uint32_t* f){
        for(int i=0;i<3;++i){
            const auto a=f[i],b=f[(i+1)%3];
            if(touched.count(a)&&touched.count(b))++edges[{a,b}];
        }
    };
    size_t next=0;
    for(size_t i=0;i<faces.size();i+=3){
        count(initial,&faces[i]);
        if(next<remove.size()&&remove[next]==i){++next;continue;}
        count(closed,&faces[i]);
    }
    for(size_t i=0;i<caps.size();i+=3)count(closed,&caps[i]);
    for(const auto* edges:{&initial,&closed})
        for(const auto& [edge,uses]:*edges)
            if(edge.first==edge.second||uses!=1||!edges->count({edge.second,edge.first}))return false;

    Faces result;
    result.reserve(faces.size()-12);next=0;
    for(size_t i=0;i<faces.size();i+=3){
        if(next<remove.size()&&remove[next]==i){++next;continue;}
        result.insert(result.end(),&faces[i],&faces[i]+3);
    }
    result.insert(result.end(),caps.begin(),caps.end());
    mesh.indices=std::move(result);
    return true;
}
}

int SeparateWristContacts(MeshData& mesh,size_t offset,const std::vector<uint32_t>& weld,
                          const std::vector<int8_t>& labels,const XMFLOAT3& forward,float limit){
    if(labels.empty())return 0;
    const auto left=XMVectorSet(-forward.z,0,forward.x,0);
    int count=0;
    for(int side:{1,2})
        if(Separate(mesh,offset,weld,labels,side,side==1?left:-left,limit))++count;
    return count;
}
}

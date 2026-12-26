#include "Core/RigFit.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <numeric>

namespace LunaFlow::RigFit {
namespace {
// The voxel solver can join nearby surfaces across empty space. Each island
// here is connected by triangle edges in the welded *surface* instead.
struct Components {
    std::vector<uint32_t> parent;
    explicit Components(size_t n):parent(n){std::iota(parent.begin(),parent.end(),0u);}
    uint32_t Find(uint32_t i){
        while(i!=parent[i]){parent[i]=parent[parent[i]];i=parent[i];}
        return i;
    }
    void Join(uint32_t a,uint32_t b){
        a=Find(a);b=Find(b);
        if(a!=b)parent[std::max(a,b)]=std::min(a,b);
    }
};

float Smooth(float low,float high,float x) {
    const float t=std::clamp((x-low)/std::max(1.e-7f,high-low),0.f,1.f);
    return t*t*(3-2*t);
}
XMVECTOR Delta(const XMFLOAT3& p,const XMFLOAT3& o){return XMLoadFloat3(&p)-XMLoadFloat3(&o);}
float Length(FXMVECTOR v){return XMVectorGetX(XMVector3Length(v));}
float Dot(FXMVECTOR a,FXMVECTOR b){return XMVectorGetX(XMVector3Dot(a,b));}
float Distance(const XMFLOAT3& p,const XMFLOAT3& a,const XMFLOAT3& b) {
    const auto v=Delta(b,a),r=Delta(p,a);
    return Length(r-v*std::clamp(Dot(r,v)/std::max(Dot(v,v),1.e-12f),0.f,1.f));
}
float Bend(const XMFLOAT3& p,const XMFLOAT3& a,const XMFLOAT3& b,const XMFLOAT3& c,float radius) {
    const auto axis=XMVector3Normalize(XMVector3Normalize(Delta(b,a))+XMVector3Normalize(Delta(c,b)));
    return Smooth(-radius,radius,Dot(Delta(p,b),axis));
}

using Weights=std::array<float,JointCount>;
Influence Strongest(Weights weights){
    Influence out;
    float sum=0;
    for(size_t i=0;i<4;++i){
        auto joint=std::max_element(weights.begin(),weights.end());
        if(*joint<.001f)break;
        out.joints[i]=static_cast<uint8_t>(joint-weights.begin());
        out.weights[i]=*joint;sum+=*joint;*joint=0;
    }
    if(sum>0)for(float& w:out.weights)w/=sum;
    else out.weights[0]=1;
    return out;
}

struct Island {
    float lo=FLT_MAX,hi=-FLT_MAX,left=-FLT_MAX,right=-FLT_MAX;
    bool arm[2]{},forearm[2]{},middle=false;
};
struct Arm {
    int first;
    float width,cut,span;
};

// In a low A or I pose a single horizontal cut can leave the entire sleeve
// connected to the trunk. Follow the negative space between their silhouettes
// at a series of heights. Work in shoulder-width units with bounded storage.
struct ArmGap {
    static constexpr int rows=48,cols=176;
    float cut[rows]{};
    int first=rows,last=-1;
    float start=0,step=1;
    float Boundary(float y)const{
        if(last<0)return 0;
        const float index=std::clamp((start-y)/step,float(first),float(last));
        const auto i=static_cast<int>(index);
        return cut[i]+(cut[std::min(i+1,last)]-cut[i])*(index-i);
    }
    float Top()const{return start-step*first;}
    float Bottom()const{return start-step*last;}
};

ArmGap TraceGap(const XMFLOAT3* joints,float cx,float torso,const Arm& arm,
                const std::vector<XMFLOAT3>& points,const std::vector<uint32_t>& triangles){
    ArmGap gap;
    const auto& start=joints[1];
    const float r=arm.width,sign=start.x<cx?-1.f:1.f;
    if(start.y-joints[3].y<.60f*torso||std::abs(joints[3].x-cx)>2.35f*r)return gap;
    gap.start=start.y;gap.step=torso/32;
    constexpr int cols=ArmGap::cols,rows=ArmGap::rows;
    constexpr float bins=64;
    int coverage[rows][cols+1]{};
    for(size_t i=0;i+2<triangles.size();i+=3){
        float x[3],y[3];
        for(int k=0;k<3;++k){
            const auto& p=points[triangles[i+k]];
            x[k]=sign*(p.x-cx)/r*bins;
            y[k]=(start.y-p.y)/gap.step;
        }
        if(std::max({x[0],x[1],x[2]})<0)continue;
        const int low=std::max(1,int(std::ceil(std::min({y[0],y[1],y[2]}))));
        const int high=std::min(rows-1,int(std::floor(std::max({y[0],y[1],y[2]}))));
        for(int row=low;row<=high;++row){
            float a=FLT_MAX,b=-FLT_MAX;
            for(int k=0;k<3;++k){
                const int n=(k+1)%3;
                if((y[k]>row)==(y[n]>row))continue;
                const float t=(row-y[k])/(y[n]-y[k]);
                const float u=x[k]+(x[n]-x[k])*t;
                a=std::min(a,u);b=std::max(b,u);
            }
            if(a>b||a>=cols||b<0)continue;
            ++coverage[row][std::max(0,int(a))];
            --coverage[row][std::min(cols,int(b)+1)];
        }
    }
    int found=0;
    for(int row=1;row<rows;++row){
        const float y=start.y-row*gap.step;
        const int high=y>joints[2].y?1:y>joints[3].y?2:3;
        const auto& a=joints[high];const auto& b=joints[high+1];
        const float t=std::clamp((a.y-y)/std::max(.001f*torso,a.y-b.y),0.f,1.f);
        const float at=sign*(a.x+(b.x-a.x)*t-cx)/r;
        int depth=0,edge=-1;
        float best=FLT_MAX;
        for(int col=0;col<cols;++col){
            depth+=coverage[row][col];
            if(!depth)continue;
            const float inner=col/bins;
            if(edge>=int(.41f*bins)&&col>edge+2&&inner>.60f&&inner>at-.72f&&inner<at+.22f){
                const float cost=std::abs(inner-(at-.26f));
                if(cost<best){gap.cut[row]=(edge+col+1)*.5f/bins*r;best=cost;}
            }
            edge=col;
        }
        if(best==FLT_MAX)continue;
        if(gap.last>=0){
            if(row-gap.last>5){
                if(found>=8)break;
                found=0;
            }else{
                for(int k=gap.last+1;k<row;++k)
                    gap.cut[k]=gap.cut[gap.last]+(gap.cut[row]-gap.cut[gap.last])*(k-gap.last)/(row-gap.last);
            }
        }
        if(!found)gap.first=row;
        ++found;gap.last=row;
    }
    if(found<8||gap.first>21)return {};
    return gap;
}

}

void RefineHumanoidSkin(const Landmarks& j,const std::vector<XMFLOAT3>& points,
                        const std::vector<uint32_t>& triangles,const std::vector<uint32_t>& weld,
                        std::vector<Influence>& influences,std::vector<int8_t>& contacts) {
    const size_t count=influences.size();
    const float cx=j[JHips].x,hip=.5f*(j[JLeftUpperLeg].y+j[JRightUpperLeg].y);
    const float shoulder=.5f*(j[JLeftUpperArm].y+j[JRightUpperArm].y);
    const float torso=shoulder-hip;
    if(torso<=1.e-6f||count==0)return;
    const auto arm=[&](int first){
        const auto& start=j[first+1];
        const float width=std::max(.08f*torso,std::abs(start.x-cx));
        // Use local measurements, independent of mesh names, units, and yaw.
        return Arm{first,width,start.y-std::clamp(.83f*width,.13f*torso,.30f*torso),
                   Length(Delta(start,j[first+2]))};
    };
    const Arm arms[]{arm(JLeftShoulder),arm(JRightShoulder)};
    const ArmGap gaps[]{
        TraceGap(j.data()+JLeftShoulder,cx,torso,arms[0],points,triangles),
        TraceGap(j.data()+JRightShoulder,cx,torso,arms[1],points,triangles)
    };
    // On a low hanging arm the first visible gap can be almost at elbow
    // height. In that case the seam is inside the torso silhouette at the
    // shoulder. Pin the innermost chest vertices and distribute the transition
    // over a longer path on the surface, independently for each side.
    float fusion[2]{};
    int passes[2]{};
    for(int i=0;i<2;++i){
        if(gaps[i].last>=0)
            fusion[i]=Smooth(.30f,.38f,(gaps[i].start-gaps[i].Top())/torso);
        passes[i]=8+static_cast<int>(64*fusion[i]);
    }
    std::vector<XMFLOAT3> positions(count);
    for(size_t v=0;v<points.size();++v)positions[weld[v]]=points[v];
    Components all(count),below(count);
    auto belowArm=[&](uint32_t v){
        const auto& p=positions[v];return p.y<arms[p.x<cx].cut;
    };
    // Below the armpits a sleeve and the body should form different regions,
    // even on a single mesh, unless the artist actually welded them together.
    for(size_t t=0;t+2<triangles.size();t+=3)for(size_t e=0;e<3;++e){
        const auto a=weld[triangles[t+e]],b=weld[triangles[t+(e+1)%3]];
        all.Join(a,b);
        if(belowArm(a)&&belowArm(b))below.Join(a,b);
    }
    std::vector<Island> pieces(count),lobes(count);
    std::vector<float> drive(count),soft(count);
    std::vector<uint8_t> extended(count);
    for(uint32_t u=0;u<count;++u){
        const auto& p=positions[u];
        const int side=p.x<cx;
        const auto& a=arms[side];
        const auto* joints=j.data()+a.first;
        const float x=std::abs(p.x-cx),r=a.width;
        const float distance=std::min({Distance(p,joints[1],joints[2]),Distance(p,joints[2],joints[3]),
                                       Distance(p,joints[3],joints[4])});
        // Seed a branch only when the surface reaches past the shoulder or
        // follows the arm axis down to the elbow. Backpack straps, hair and
        // shirt pockets do not qualify just because they are near a clavicle.
        const bool distal=(x>1.24f*r&&distance<.76f*r)||
                          (x>.78f*r&&distance<.42f*r&&p.y<joints[1].y-.82f*a.span);
        auto include=[&](Island& s){
            s.lo=std::min(s.lo,p.y);s.hi=std::max(s.hi,p.y);
            s.left=std::max(s.left,p.x-cx);s.right=std::max(s.right,cx-p.x);
            s.arm[side]|=distal;
            s.forearm[side]|=distal&&p.y<joints[2].y-.15f*a.span;
            s.middle|=x<.63f*r&&p.y>hip-.16f*torso;
        };
        include(pieces[all.Find(u)]);
        if(belowArm(u))include(lobes[below.Find(u)]);
    }
    for(uint32_t u=0;u<count;++u){
        const auto& p=positions[u];
        const int side=p.x<cx;
        const auto& a=arms[side];
        const auto* joints=j.data()+a.first;
        const float x=std::abs(p.x-cx),r=a.width;
        const auto& piece=pieces[all.Find(u)];
        const auto& lower=lobes[below.Find(u)];
        const bool onHead=((piece.lo>shoulder-.09f*torso&&piece.hi>j[JHead].y+.04f*torso)||
                          (piece.lo>shoulder+.06f*torso&&piece.hi>j[JHead].y-.04f*torso))&&
                          std::max(piece.left,piece.right)<1.92f*r;
        if(onHead){
            influences[u]={{JHead,0,0,0},{1,0,0,0}};drive[u]=-1;
            continue;
        }
        const float drop=std::max(0.f,a.cut-p.y);
        const bool isolated=!piece.middle&&(side?piece.left:piece.right)<-.68f*r;
        float share=0;
        if(piece.arm[side]&&p.y>std::min(joints[3].y,joints[4].y)-.7f*r){
            float distance=x-r;
            if(lower.arm[side]!=lower.middle)distance+=(lower.arm[side]?1.4f:-1.4f)*drop;
            else if(lower.middle)distance-=.72f*drop;
            share=Smooth(-.56f*r,.56f*r,distance);
            // Protect the centerline even on very wide or disconnected clothing.
            share*=Smooth(.61f*r,.94f*r,x);
            const auto& gap=gaps[side];
            // The visible gap may belong to bare arms underneath a short
            // sleeve. Only use it on a surface that itself reaches the forearm.
            if(!isolated&&piece.middle&&piece.forearm[side]&&gap.last>=0&&p.y>gap.Bottom()-.065f*torso){
                const float top=gap.Top(),seam=gap.Boundary(p.y);
                const float mix=Smooth(top,joints[1].y,p.y);
                // Keep a soft band on the continuous armpit. Only isolated
                // cross-sections can make a hard transition across empty air.
                const float fused=fusion[side];
                const float band=Smooth(top-(.27f-.10f*fused)*torso,top+.04f*torso,p.y);
                const float width=.57f*r*std::max(mix,band);
                const float offset=x-(seam+(r-seam)*std::max(mix,.55f*fused*band));
                const float influence=width>1.e-6f?Smooth(-width,width,offset):float(offset>0);
                const float use=1-Smooth(joints[1].y,joints[1].y+.14f*r,p.y);
                share+=use*(influence-share);
                const float trunk=1-Smooth(.72f*r,1.14f*r,x);
                const float release=Smooth(.02f*torso,.50f*torso,top-p.y);
                share*=1-fused*trunk*(1-release);
                // A remesher can leave a tiny welded contact between wrist
                // and hip. Mark only an isolated, fully separated interval
                // bounded by visible air above and below the contact.
                if(width<=1.e-6f&&p.y>gap.Bottom()+.09f*torso&&
                   std::abs(p.y-hip)<.27f*torso&&std::abs(p.y-joints[3].y)<.27f*torso&&
                   std::abs(offset)<.25f*r&&lower.middle&&lower.arm[side]){
                    if(contacts.empty())contacts.resize(count);
                    contacts[u]=static_cast<int8_t>((side+1)*(offset>0?1:-1));
                }
            }
            if(isolated)share=1;
            const float top=std::max({joints[1].y,joints[2].y,joints[3].y,joints[4].y});
            share*=1-Smooth(top+.42f*r,top+.95f*r,p.y);
        }
        drive[u]=share;
        if(piece.middle&&piece.arm[side]&&(contacts.empty()||!contacts[u])){
            const float y=(joints[1].y-p.y)/torso;
            const float fused=piece.forearm[side]?fusion[side]:0;
            extended[u]=fused>0;
            const float blend=Smooth(.44f+.29f*fused,.71f+.22f*fused,x/r);
            soft[u]=blend*(1-Smooth(1.43f,1.85f,x/r))*
                    Smooth(-.30f,-.15f,y)*(1-Smooth(.54f,.70f,y));
        }
    }
    // Relax the shoulder transition along real surface edges. A nearby
    // disconnected strap or pocket never receives an arm contribution.
    struct Edge {uint32_t a,b;float weight;};
    std::vector<Edge> edges[2];
    std::vector<uint32_t> active[2];
    std::vector<float> neighborSum(count),total(count);
    for(size_t t=0;t+2<triangles.size();t+=3)for(int k=0;k<3;++k){
        const auto a=weld[triangles[t+k]],b=weld[triangles[t+(k+1)%3]];
        if(a==b||(!soft[a]&&!soft[b])||drive[a]<0||drive[b]<0||
           (positions[a].x<cx)!=(positions[b].x<cx))continue;
        const float weight=1/std::max(.003f*torso,Length(Delta(positions[a],positions[b])));
        edges[positions[a].x<cx].push_back({a,b,weight});
        total[a]+=weight;total[b]+=weight;
    }
    for(uint32_t u=0;u<count;++u)if(total[u]>0&&soft[u]>0)
        active[positions[u].x<cx].push_back(u);
    for(int side=0;side<2;++side)for(int pass=0;pass<passes[side];++pass){
        for(auto u:active[side])neighborSum[u]=0;
        for(const auto& e:edges[side]){
            if(soft[e.a]>0)neighborSum[e.a]+=e.weight*drive[e.b];
            if(soft[e.b]>0)neighborSum[e.b]+=e.weight*drive[e.a];
        }
        float change=0;
        for(auto u:active[side]){
            if(pass>=8&&!extended[u])continue;
            const float delta=.66f*soft[u]*(neighborSum[u]/total[u]-drive[u]);
            drive[u]+=delta;
            change=std::max(change,std::abs(delta));
        }
        if(change<1.e-5f)break;
    }
    for(uint32_t u=0;u<count;++u){
        const auto& p=positions[u];
        const float share=drive[u];
        if(share<0)continue;
        const auto& a=arms[p.x<cx];
        const auto* joints=j.data()+a.first;
        const float x=std::abs(p.x-cx),r=a.width;
        Weights w{};
        const float blend=Smooth(hip+.08f*torso,hip+.28f*torso,p.y);
        if(blend<1){
            // Keep geodesic leg separation and foot/toe weights. In a close
            // A-pose, an adjacent hand must never become a thigh influence.
            const auto& base=influences[u];
            float sum=0;
            for(size_t k=0;k<4;++k){
                const int bone=base.joints[k];
                if(bone>=JLeftShoulder&&bone<JLeftUpperLeg)continue;
                w[bone]+=base.weights[k];sum+=base.weights[k];
            }
            if(sum>1.e-6f)for(float& v:w)v*=(1-blend)/sum;
            else w[JHips]=1-blend;
        }
        const float s=Smooth(hip+.12f*torso,j[JSpine].y+.06f*torso,p.y);
        const float c=Smooth(j[JSpine].y,j[JChest].y+.04f*torso,p.y);
        // Only a narrow column rises through the collar. Turning the neck
        // must not drag the top of a broad shoulder along with the head.
        const float collarLine=1-Smooth(.42f*r,.97f*r,x)*(1-Smooth(shoulder+.25f*r,j[JHead].y,p.y));
        const float neck=Smooth(shoulder-.025f*torso,j[JNeck].y+.025f*torso,p.y)*collarLine;
        const float head=Smooth(j[JNeck].y-.015f*torso,j[JHead].y+.02f*torso,p.y);
        w[JHips]+=blend*(1-s);w[JSpine]+=blend*s*(1-c);w[JChest]+=blend*s*c*(1-neck);
        w[JNeck]+=blend*s*c*neck*(1-head);w[JHead]+=blend*s*c*neck*head;
        if(share>0){
            for(float& v:w)v*=1-share;
            const float forearm=Length(Delta(joints[3],joints[2]));
            const float elbow=Bend(p,joints[1],joints[2],joints[3],.30f*std::min(a.span,forearm));
            const float wrist=Bend(p,joints[2],joints[3],joints[4],.18f*forearm);
            const float collar=.34f*(1-Smooth(.58f*r,1.68f*r,x))*Smooth(a.cut-.05f*r,joints[1].y+.09f*r,p.y);
            w[a.first]=share*collar;
            w[a.first+1]=share*(1-collar)*(1-elbow);
            w[a.first+2]=share*(1-collar)*elbow*(1-wrist);
            w[a.first+3]=share*(1-collar)*elbow*wrist;
        }
        influences[u]=Strongest(w);
    }
}

namespace {
struct Part {
    XMFLOAT3 lo{FLT_MAX,FLT_MAX,FLT_MAX},hi{-FLT_MAX,-FLT_MAX,-FLT_MAX};
    XMFLOAT3 center{},size{};
    float volume=0;
    void Include(const XMFLOAT3& p){
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    void Measure(){
        XMStoreFloat3(&center,(XMLoadFloat3(&hi)+XMLoadFloat3(&lo))*.5f);
        XMStoreFloat3(&size,Delta(hi,lo));
        volume=size.x*size.y*size.z;
    }
};
XMFLOAT3 Between(const XMFLOAT3& a,const XMFLOAT3& b,float t){
    XMFLOAT3 p;XMStoreFloat3(&p,XMLoadFloat3(&a)+Delta(b,a)*t);return p;
}

struct Side {const Part *arm,*hand,*thigh,*shin,*foot;};
bool FindLimbs(const std::vector<Part>& parts,const Part& body,float floor,Side (&pair)[2]){
    const float w=body.size.x,h=body.size.y,base=body.lo.y,leg=base-floor;
    const auto& center=body.center;
    if(leg<.48f*h||leg>2.7f*h)return false;
    for(int i=0;i<2;++i){
        const float sign=i?-1.f:1.f;
        auto& a=pair[i];
        auto find=[&](float x,float y,bool upper,const Part* ignore=nullptr){
            const Part* chosen=nullptr;float closest=FLT_MAX;
            for(const auto& p:parts){
                const float dx=sign*(p.center.x-center.x)/w,dz=(p.center.z-center.z)/w;
                if(&p==ignore||&p==&body||p.size.x<.13f*w||p.size.x>.64f*w||
                   p.size.y<.15f*h||p.size.y>.88f*h||p.size.z<.14f*w||p.size.z>.69f*w)continue;
                if(upper){
                    if(dx<.515f||dx>1.17f||p.center.y<base-.12f*h||p.center.y>body.hi.y+.04f*h)continue;
                }else if(dx<.11f||dx>.48f||p.center.y>=base-.07f*h)continue;
                const float dy=(p.center.y-y)/h;
                const float dist=(dx-x)*(dx-x)+dy*dy+.30f*dz*dz;
                if(dist<closest){chosen=&p;closest=dist;}
            }
            return chosen;
        };
        a.arm=find(.66f,base+.67f*h,true);
        a.thigh=find(.26f,base-.28f*leg,false);
        a.shin=find(.27f,base-.63f*leg,false,a.thigh);
        a.foot=find(.28f,base-.87f*leg,false,a.shin);
        if(!a.arm||!a.thigh||!a.shin||!a.foot||a.thigh==a.foot||
           a.shin->center.y>=a.thigh->center.y-.14f*leg||a.foot->center.y>=a.shin->center.y-.04f*leg)return false;
        a.hand=nullptr;
        float distance=FLT_MAX;
        for(const auto& p:parts){
            if(&p==a.arm||sign*(p.center.x-center.x)<.515f*w||
               p.center.y<base-.15f*h||p.center.y>body.hi.y+.05f*h||
               p.size.x<.13f*w||p.size.x>.51f*w||p.size.z<.12f*w||p.size.z>.56f*w||
               p.size.y<.18f*h||p.size.y>.72f*h||p.volume>a.arm->volume*1.2f)continue;
            const float d=Length(Delta(p.center,a.arm->center));
            if(d<.17f*w||d>.67f*w||d>distance)continue;
            // At equal distance, prefer the distal part over a shoulder pad.
            if(p.center.y>a.arm->center.y+.11f*h&&sign*(p.center.x-a.arm->center.x)<.06f*w)continue;
            distance=d;a.hand=&p;
        }
        if(!a.hand)return false;
    }
    return true;
}
}

// Segmented toys, mannequins and mechanical rigs can have a large head, no
// visible neck and gaps between every joint. Look for matching solid parts
// on both sides before treating any of them as rigid. No file or bone names
// enter this test. A continuous body stays on the voxel/surface path.
bool FitSegmented(const std::vector<XMFLOAT3>& points,const std::vector<uint32_t>& triangles,
                  const std::vector<uint32_t>& weld,size_t count,Landmarks& joints,
                  std::vector<Influence>& skin,bool& reverse){
    Components islands(count);
    for(size_t i=0;i+2<triangles.size();i+=3){
        islands.Join(weld[triangles[i]],weld[triangles[i+1]]);
        islands.Join(weld[triangles[i]],weld[triangles[i+2]]);
    }
    std::vector<uint32_t> group(count,UINT32_MAX);
    std::vector<Part> parts;
    Part scene;
    for(size_t i=0;i<points.size();++i){
        auto& g=group[islands.Find(weld[i])];
        if(g==UINT32_MAX){
            if(parts.size()>=2048)return false;
            g=static_cast<uint32_t>(parts.size());
            parts.emplace_back();
        }
        parts[g].Include(points[i]);scene.Include(points[i]);
    }
    if(parts.size()<12)return false;
    scene.Measure();
    const float height=scene.size.y;
    for(auto& p:parts)p.Measure();
    const Part* body=nullptr;
    const Part* head=nullptr;
    Side pair[2]{};
    float best=0;
    for(const auto& b:parts){
        const auto w=b.size.x,h=b.size.y;
        if(h<.115f*height||h>.35f*height||w<.78f*h||w>2.f*h||b.size.z<.4f*w||
           b.size.z>1.2f*w||b.lo.y<scene.lo.y+.13f*height||b.hi.y>scene.lo.y+.72f*height||
           std::abs(b.center.x-scene.center.x)>.50f*w)continue;
        const Part* candidate=nullptr;
        for(const auto& skull:parts){
            if(skull.size.x<.86f*w||skull.size.x>1.9f*w||skull.size.y<.91f*h||
               skull.size.z<.75f*w||skull.size.z>1.8f*w||
               std::abs(skull.center.x-b.center.x)>.22f*w||std::abs(skull.center.z-b.center.z)>.35f*w||
               std::abs(skull.lo.y-b.hi.y)>.28f*h)continue;
            if(!candidate||candidate->volume<skull.volume)candidate=&skull;
        }
        // A tall hat can look like a head above a second torso. Score only
        // complete skeletons, so a misleading pair cannot hide a valid one.
        if(!candidate||b.volume*candidate->volume<=best)continue;
        Side limbs[2]{};
        if(!FindLimbs(parts,b,scene.lo.y,limbs))continue;
        pair[0]=limbs[0];pair[1]=limbs[1];
        best=b.volume*candidate->volume;head=candidate;body=&b;
    }
    if(!body)return false;
    const float w=body->size.x,h=body->size.y,base=body->lo.y;
    const auto& center=body->center;
    int front=0;
    for(const auto& p:parts){
        const auto v=Delta(p.center,head->center);
        const float x=std::abs(XMVectorGetX(v));
        if(p.size.x<.29f*head->size.x&&x<.43f*head->size.x&&std::abs(XMVectorGetY(v))<.33f*head->size.y&&
           std::abs(XMVectorGetZ(v))>.39f*head->size.z)front+=XMVectorGetZ(v)>0?1:-1;
    }
    if(!front){
        float z=0;
        for(const auto& a:pair)z+=a.foot->center.z-a.shin->center.z;
        if(z>0)front=1;
    }
    reverse=front>0;
    auto& j=joints;
    j[JHips]={center.x,base,center.z};
    j[JSpine]={center.x,base+.25f*h,center.z};
    j[JChest]={center.x,base+.53f*h,center.z};
    j[JNeck]={center.x,base+.93f*h,center.z};
    j[JHead]={head->center.x,base+1.02f*h,head->center.z};
    j[JHeadTop]={head->center.x,head->hi.y,head->center.z};
    for(int i=0;i<2;++i){
        const auto& a=pair[i];
        const bool left=reverse?i==1:i==0;
        const int arm=left?JLeftShoulder:JRightShoulder,thigh=left?JLeftUpperLeg:JRightUpperLeg;
        const auto& upper=a.arm->center;
        const auto& hand=a.hand->center;
        j[arm+1]=Between(upper,hand,-.48f);
        // Rotate around the contact with the chest, not the middle of
        // the detached arm block. A pivot outside the body opens a gap.
        j[arm+1].x=center.x+(i?-.49f:.49f)*w;
        j[arm+1].y=std::clamp(j[arm+1].y,base+.69f*h,base+.85f*h);
        j[arm]={center.x+(i?-.20f:.20f)*w,j[arm+1].y,center.z};
        j[arm+2]=Between(upper,hand,.56f);
        j[arm+3]=Between(upper,hand,.81f);
        j[arm+4]=Between(upper,hand,1.36f);
        j[thigh]=Between(a.thigh->center,a.shin->center,-.49f);
        j[thigh+1]=Between(a.thigh->center,a.shin->center,.5f);
        j[thigh+2]=Between(a.shin->center,a.foot->center,.55f);
        const float toe=reverse?a.foot->hi.z:a.foot->lo.z;
        j[thigh+3]=a.foot->center;j[thigh+3].z=(a.foot->center.z+toe)*.5f;
        j[thigh+4]=j[thigh+3];j[thigh+4].z=toe;
    }
    if(reverse)for(auto& p:j){p.x=-p.x;p.z=-p.z;}
    skin.resize(count);
    for(uint32_t u=0;u<count;++u){
        const auto& p=parts[group[islands.Find(u)]];
        const int side=p.center.x<center.x;
        const bool left=reverse?side==1:side==0;
        const auto& a=pair[side];
        const int arm=left?JLeftUpperArm:JRightUpperArm,thigh=left?JLeftUpperLeg:JRightUpperLeg;
        const float x=std::abs(p.center.x-center.x);
        int joint=JChest;
        if(&p==a.arm)joint=arm;
        else if(&p==a.hand)joint=arm+2;
        else if(&p==a.thigh)joint=thigh;
        else if(&p==a.shin)joint=thigh+1;
        else if(&p==a.foot)joint=thigh+2;
        else if(&p==head||p.center.y>body->hi.y+.03f*h)joint=JHead;
        else if(x>.495f*w&&p.size.x<.70f*w&&p.center.y>base-.3f*h)
            joint=Length(Delta(p.center,a.hand->center))<Length(Delta(p.center,a.arm->center))?arm+2:arm;
        else if(p.center.y<base-.12f*h&&x>.09f*w&&p.size.x<.69f*w)
            joint=p.center.y<(a.foot->center.y+a.shin->center.y)*.5f?thigh+2:
                  p.center.y<(a.shin->center.y+a.thigh->center.y)*.5f?thigh+1:thigh;
        else if(p.center.y<=base+.16f*h)joint=JHips;
        skin[u]={{static_cast<uint8_t>(joint),0,0,0},{1,0,0,0}};
    }
    return true;
}
}

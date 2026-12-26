#include "Core/HumanoidMap.h"
#include "Core/MotionRetarget.h"
#include "Core/RigFit.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <stdexcept>

namespace LunaFlow {
namespace {
std::string Token(std::string_view node){
    std::string text(RigFit::PartName(node));
    const auto end=text.find_last_of(":|");
    if(end!=std::string::npos)text.erase(0,end+1);
    std::transform(text.begin(),text.end(),text.begin(),[](unsigned char c){
        return static_cast<char>(std::tolower(c));
    });
    if(text.rfind("def-",0)==0)text.erase(0,4);
    if(text.rfind("j_bip_",0)==0){
        text.erase(0,6);
        if(text.rfind("c_",0)==0)text.erase(0,2);
    }else if(text.rfind("bip",0)==0){
        const auto first=text.find_first_not_of("0123456789",3);
        if(first!=text.npos&&first>3&&(text[first]==' '||text[first]=='_'))text.erase(0,first+1);
    }
    if(text.rfind("skeleton_",0)==0&&text.find("_joint")!=text.npos)text.erase(0,9);
    if(text.size()>2){
        const auto last=text.substr(text.size()-2);
        if(last=="_l"||last==".l"||last=="-l")text="left"+text.substr(0,text.size()-2);
        else if(last=="_r"||last==".r"||last=="-r")text="right"+text.substr(0,text.size()-2);
        else if(text.rfind("l_",0)==0||text.rfind("l ",0)==0)text="left"+text.substr(2);
        else if(text.rfind("r_",0)==0||text.rfind("r ",0)==0)text="right"+text.substr(2);
    }
    // Keep non-ASCII names distinct. Only fold ASCII separators.
    text.erase(std::remove_if(text.begin(),text.end(),[](unsigned char c){
        return c<128&&!std::isalnum(c);
    }),text.end());
    if(text.rfind("mixamorig",0)==0)text.erase(0,9);
    return text;
}
std::string Canonical(const std::string& text){
    static const std::unordered_map<std::string,std::string> aliases{
        {"pelvis","hips"},{"spine01","spine"},{"neck01","neck"},{"spine1","chest"},
        {"spine2","chest"},{"spine02","chest"},{"spine03","chest"},{"upperchest","chest"},
        {"leftarm","leftupperarm"},{"rightarm","rightupperarm"},
        {"leftlowerarm","leftforearm"},{"rightlowerarm","rightforearm"},
        {"leftupleg","leftupperleg"},{"rightupleg","rightupperleg"},
        {"leftthigh","leftupperleg"},{"rightthigh","rightupperleg"},
        {"leftleg","leftlowerleg"},{"rightleg","rightlowerleg"},
        {"leftcalf","leftlowerleg"},{"rightcalf","rightlowerleg"},
        {"leftclavicle","leftshoulder"},{"rightclavicle","rightshoulder"},
        {"leftshin","leftlowerleg"},{"rightshin","rightlowerleg"},
        {"lefttoebase","lefttoes"},{"righttoebase","righttoes"},
        {"lefttoe","lefttoes"},{"righttoe","righttoes"},{"leftball","lefttoes"},{"rightball","righttoes"},
        {"leftwrist","lefthand"},{"rightwrist","righthand"},
        {"leftankle","leftfoot"},{"rightankle","rightfoot"}};
    auto found=aliases.find(text);
    return found==aliases.end()?text:found->second;
}
// Some exporters name every link "arm_joint_L" or "leg_joint_R",
// followed by an arbitrary counter. The counters can even run backwards
// on mirrored limbs. Only use consecutive parents of the same kind and
// side. Never infer a link from the bone's index in the file.
using Series=std::array<const char*,4>;
const Series* JointSeries(std::string_view token){
    if(token.find("joint")==token.npos)return nullptr;
    while(!token.empty()&&token.back()>='0'&&token.back()<='9')token.remove_suffix(1);
    if(token.substr(0,8)=="skeleton")token.remove_prefix(8);
    static constexpr Series armL{"leftupperarm","leftforearm","lefthand",nullptr};
    static constexpr Series armR{"rightupperarm","rightforearm","righthand",nullptr};
    static constexpr Series legL{"leftupperleg","leftlowerleg","leftfoot","lefttoes"};
    static constexpr Series legR{"rightupperleg","rightlowerleg","rightfoot","righttoes"};
    static constexpr Series torso{"hips","spine","chest",nullptr};
    static constexpr Series neck{"neck","head",nullptr,nullptr};
    if(token=="torsojoint")return &torso;
    if(token=="neckjoint")return &neck;
    // Token() moves a side suffix to the front when no digits follow it.
    if(token=="armjointl"||token=="leftarmjoint")return &armL;
    if(token=="armjointr"||token=="rightarmjoint")return &armR;
    if(token=="legjointl"||token=="leftlegjoint")return &legL;
    if(token=="legjointr"||token=="rightlegjoint")return &legR;
    return nullptr;
}
std::string Role(const SkeletonData& s,size_t index,const std::string& token){
    const auto* series=JointSeries(token);
    if(!series)return Canonical(token);
    size_t depth=0;
    for(int parent=s.bones[index].parent;parent>=0;parent=s.bones[parent].parent){
        if(static_cast<size_t>(parent)>=index)return token;
        if(JointSeries(Token(s.bones[parent].name))!=series)break;
        if(++depth>=series->size())return token;
        index=static_cast<size_t>(parent);
    }
    return series->at(depth)?series->at(depth):token;
}
int Priority(const std::string& name,const std::string& token){
    // Don't apply a single chest animation twice on extended spines.
    // Keep equally named arms ambiguous even when they use different aliases.
    if(name=="chest"){
        if(token=="chest")return 5;
        if(token=="upperchest")return 4;
        if(token=="spine03")return 3;
        if(token=="spine1")return 1;
        return 2;
    }
    if(name=="spine"||name=="neck"||name=="lefttoes"||name=="righttoes")return name==token?2:1;
    return 1;
}
}
std::string HumanoidName(std::string_view node){return Canonical(Token(node));}
std::string HumanoidName(const SkeletonData& s,size_t i){return Role(s,i,Token(s.bones.at(i).name));}

namespace RigFit {
HumanoidMap::HumanoidMap(const SkeletonData& s,const std::vector<uint8_t>* member):skeleton(s){
    if(member&&member->size()!=s.bones.size())throw std::runtime_error("Invalid object membership.");
    for(int i=0;i<static_cast<int>(s.bones.size());++i){
        if(member&&!(*member)[i])continue;
        const auto& bone=s.bones[i];
        auto record=[&](auto& map,const std::string& key){
            if(key.empty())return;
            auto entry=map.emplace(key,i);
            if(!entry.second)entry.first->second=-1;
        };
        const auto token=Token(bone.name);
        record(paths_,bone.path);
        record(tokens_,token);
        if(token.empty())continue;
        const auto name=Role(s,i,token);
        const int priority=Priority(name,token);
        auto& match=names_[name];
        if(priority>match.priority)match={i,priority};
        else if(priority==match.priority)match.index=-1;
    }
}
int HumanoidMap::Find(const std::string& name) const {
    const auto it=names_.find(name);
    return it==names_.end()?-1:it->second.index;
}
int HumanoidMap::Match(const HumanoidMap& target,size_t i) const {
    const auto& bone=target.skeleton.bones.at(i);
    auto exact=[&](const auto& from,const auto& to,const std::string& key){
        const auto a=from.find(key),b=to.find(key);
        return a!=from.end()&&b!=to.end()&&b->second==static_cast<int>(i)?a->second:-1;
    };
    const int path=exact(paths_,target.paths_,bone.path);
    if(path>=0)return path;
    const auto token=Token(bone.name),name=Role(target.skeleton,i,token);
    if(JointSeries(token)&&name!=token)
        return target.Find(name)==static_cast<int>(i)?Find(name):-1;
    const int same=exact(tokens_,target.tokens_,token);
    if(same>=0)return same;
    if(target.Find(name)!=static_cast<int>(i))return -1;
    const int match=Find(name);
    if(match<0)return -1;
    // Reserve a source joint for its exact counterpart in the target.
    const auto& source=skeleton.bones[match];
    if(target.paths_.count(source.path)||target.tokens_.count(Token(source.name)))return -1;
    return match;
}
}
}

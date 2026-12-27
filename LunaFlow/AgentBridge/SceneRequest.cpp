#include "AgentBridge/SceneRequest.h"
#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace LunaFlow {
Json ReadBoundedJson(std::string_view text,size_t limit){
    if(text.size()>limit)throw std::runtime_error("JSON exceeds the message size limit.");
    auto result=Json::parse(text.begin(),text.end(),[](int depth,Json::parse_event_t,Json&){
        if(depth>48)throw std::runtime_error("JSON nesting exceeds the supported depth.");
        return true;
    },false);
    if(result.is_discarded())throw std::runtime_error("Expected a JSON response. Use a model that can follow the edit schema.");
    return result;
}
Json DraftSceneEdit(const ModelAsset& m,int clip,int bone,int effect,double time,const std::string& prompt,const std::string& session,bool korean){
    if(prompt.size()>16384||prompt.find_first_not_of(" \n\t\r")==std::string::npos)throw std::runtime_error("Enter a shorter, non-empty request.");
    if(m.clips.empty()||m.skeleton.bones.empty())throw std::runtime_error("Open a character and select a joint first.");
    const auto& active=m.clips.at(static_cast<size_t>(clip));
    Json r={{"format","lunaflow.agent.request"},{"version",1},{"requestId",NewClipId()},{"sessionId",session},
            {"clipId",active.id},{"expectedRevision",active.revision},{"duration",PlaybackDuration(active)},
            {"rigFingerprint",RigFingerprint(m.skeleton)},{"prompt",prompt},{"language",korean?"ko":"en"}};
    r["bones"]=Json::array();
    for(const auto& b:m.skeleton.bones)r["bones"].push_back({{"path",b.path},{"name",b.name},{"parent",b.parent}});
    return EditSceneContext(m,clip,bone,effect,time,std::move(r));
}
void AddEditHistory(Json& r,const std::vector<VfxAgentMessage>& messages){
    auto& history=r["conversationHistory"]=Json::array();
    size_t start=messages.size(),bytes=0;
    while(start>0&&messages.size()-start<12){
        const auto size=messages[start-1].text.size();
        if(size>32768-bytes)break;
        bytes+=size;--start;
    }
    for(size_t i=start;i<messages.size();++i){
        const auto& msg=messages[i];
        history.push_back({{"role",msg.user?"user":"assistant"},{"text",msg.text}});
    }
}
Json CompactScene(const Json& r){
    Json scene;
    for(const char* name:{"clips","clipId","duration","time","selectedBonePath","selectedEffectId","effects","allowedOperations","characterFrame","coordinates"})
        scene[name]=r.at(name);
    const auto& clip=r.at("selectedClip");
    scene["selectedClip"]={{"name",clip.at("name")},{"loop",clip.at("loop")},{"speed",clip.at("speed")},{"sourceDuration",clip.at("duration")},{"tracks",clip.at("tracks").size()}};
    auto& rig=scene["bones"]=Json::array();
    for(const auto& b:r.at("bones")){
        rig.push_back({{"path",b.at("path")},{"parent",b.at("parent")}});
        if(b.at("path")==r.at("selectedBonePath")){
            const size_t i=rig.size()-1;
            scene["selectedLocalPose"]=r.at("currentLocalPose").at(i).at("transform");
            scene["selectedWorldPose"]=r.at("worldBones").at(i);
        }
    }
    if(scene.dump().size()>480*1024)throw std::runtime_error("This scene has too many joints or effects for the assistant. Work on a smaller scene.");
    return scene;
}
std::string OperationGuide(){
    return R"guide(Each step is { "operation":"...", "targetRef":"selectedClip", "arguments":{}, "resultRef":"optionalAlias" }. Supply an optional short description. targetRef is selectedClip, selectedBone, selectedEffect, a real ID/path or a previous alias. Use unique aliases. Times in seconds. Use the supplied exact bone paths. No file access, code or external actions.
Clip operations target a clip and return a clip:
create_motion {name,duration:0.05..3600} creates an empty motion. Add several timed keys for an actual gesture.
create_sword_swing {name,side:"right"|"left",duration:0.2..30} bakes a coordinated full body slash.
duplicate_motion {name}, rename_motion {name}, retime_motion {duration}, set_loop {loop:boolean}.
rotate_bone_key {bonePath,time,rotationDegrees:[x,y,z]} applies a delta to the sampled pose.
aim_bone_key {bonePath,childBonePath,time,direction:[right,up,forward],space:"character"|"world"}.
set_bone_key {bonePath,time,transform:{translation:[x,y,z],rotation:[x,y,z,w],scale:[x,y,z]}}.
preview_motion {time:0,play:true} selects a clip for playback. Target the new alias when previewing a new clip.
Effects return an effect:
create_particles targets selectedBone, args {preset:"custom"|"fire"|"smoke"|"magic"|"snow"|"rain"|"explosion",name,bonePath,clipRef,particles,color:[r,g,b,a],offset:[x,y,z],start,end,enabled}. All fields optional. Use clipRef for a newly created motion. Colors are 0..1. particles is an object with optional rate, lifetime, speed, gravity, radius, angle, startSize, endSize, endColor, burst, loop, additive, worldSpace.
update_particles targets an existing particle effect. Include only changed fields. attach_effect targets an effect with {bonePath,clipRef}.
Example [{"operation":"duplicate_motion","arguments":{"name":"Quick"},"resultRef":"quick"},{"operation":"retime_motion","targetRef":"quick","arguments":{"duration":1.5}},{"operation":"create_particles","targetRef":"selectedBone","arguments":{"preset":"magic","clipRef":"quick","particles":{"rate":40}}},{"operation":"preview_motion","targetRef":"quick"}].)guide";
}
Json NormalizeProposal(const Json& request,Json p){
    if(!p.is_object())throw std::runtime_error("Expected an edit plan object.");
    for(const char* k:{"requestId","sessionId"}){
        if(p.contains(k)&&p.at(k)!=request.at(k))throw std::runtime_error("The plan was made for a different request.");
        p[k]=request.at(k);
    }
    if((p.contains("format")&&p.at("format")!="lunaflow.edit.plan")||(p.contains("version")&&p.at("version")!=1))
        throw std::runtime_error("Unknown edit plan format.");
    p["format"]="lunaflow.edit.plan";p["version"]=1;
    if(p.value("needsClarification",false)){
        if(p.contains("steps")&&!p.at("steps").empty())throw std::runtime_error("A clarification cannot include edits.");
        return p;
    }
    if(!p.contains("steps")||!p["steps"].is_array()||p["steps"].empty()||p["steps"].size()>64)
        throw std::runtime_error("Return between 1 and 64 edit steps.");
    size_t n=0;
    for(auto& step:p["steps"]){
        ++n;
        if(!step.is_object()||!step.contains("operation")||!step["operation"].is_string())throw std::runtime_error("Each edit needs an operation.");
        const auto op=step.at("operation").get<std::string>();
        if(!step.contains("stepId"))step["stepId"]="step-"+std::to_string(n);
        if(!step.contains("description"))step["description"]=op;
        if(!step.contains("targetRef"))step["targetRef"]=op=="create_particles"?"selectedBone":op=="update_particles"||op=="attach_effect"?"selectedEffect":"selectedClip";
        if(step.contains("argumentsJson")){
            if(step.contains("arguments"))throw std::runtime_error("Specify only one arguments object.");
            step["arguments"]=ReadBoundedJson(step.at("argumentsJson").get<std::string>(),65536);
            step.erase("argumentsJson");
        }
        if(!step.contains("arguments"))step["arguments"]=Json::object();
        if(!step["arguments"].is_object())throw std::runtime_error("Step arguments must be an object.");
        if(!step["targetRef"].is_string()||!step["description"].is_string()||
           step["targetRef"].get_ref<const std::string&>().size()>4096)throw std::runtime_error("Invalid step target or description.");
    }
    if(!p.contains("summary"))p["summary"]="Proposed edits";
    return p;
}
}

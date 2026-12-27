#pragma once
#include "AgentBridge/EditPlan.h"
#include "VfxAgent.h"

namespace LunaFlow {
// Both integrations see this same bounded, mesh-free scene description.
// The full request and optimistic concurrency fields always stay in the editor.
Json DraftSceneEdit(const ModelAsset&,int clip,int bone,int effect,double time,const std::string& prompt,const std::string& session,bool korean);
void AddEditHistory(Json&,const std::vector<VfxAgentMessage>&);
Json CompactScene(const Json& request);
std::string OperationGuide();
Json NormalizeProposal(const Json& request,Json proposal);
Json ReadBoundedJson(std::string_view text,size_t limit=1024*1024);
}

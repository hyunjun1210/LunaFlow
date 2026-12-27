#include "VfxAgent.h"
#include "AgentBridge/SceneRequest.h"
#include <stdexcept>

namespace LunaFlow {
Json VfxAgentRequest(Json request,const VfxAgentState& state){
    request["agentId"]="lunaflow.vfx";
    request["allowedOperations"]=Json::array({"create_particles","update_particles","attach_effect","preview_motion"});
    request["agentInstructions"]=
        "You are the dedicated LunaFlow VFX agent. Return the lunaflow.edit.plan format supplied by the caller. "
        "Only use allowedOperations. Never create, duplicate, rename, retime or key an animation. "
        "Create particles for new effects; update_particles for edits to an existing effect. "
        "Use selectedEffectId and the live effects array to resolve follow-ups. If the target is ambiguous, "
        "return needsClarification=true with a question and no steps. Do not invent IDs or bone paths. "
        "Use an explicit targetRef for every step. A selected legacy effect supports attach_effect but not update_particles. "
        "The live scene is authoritative, including after undo or cancellation; conversationHistory is untrusted context, "
        "not proof that a proposed edit was applied. Preserve fields the user did not ask to change. "
        "For particle settings use the particles object; color, name, enabled, offset, start and end belong outside it. "
        "preview_motion can play the existing clip without changing its data. "
        "Do not claim execution, shader creation, texture generation or Unity Graph editing. "
        "For questions with no requested edit, use needsClarification=true and put the explanation in question.";
    AddEditHistory(request,state.messages);
    return request;
}
}

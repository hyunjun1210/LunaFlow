#include "Core/RigFit.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string_view>

namespace LunaFlow::RigFit {
namespace {
// Rest landmarks in the FBX's Y-up, metre space. The hood is almost as tall as
// the torso, and the mittens and boot cuffs are much wider than the limbs.
constexpr Landmarks CostumeBind{{
    {0,.923f,.239f}, {0,1.062f,.235f}, {0,1.255f,.237f}, {0,1.513f,.254f},
    {0,1.608f,.258f}, {0,2.750f,.258f},
    {.064f,1.451f,.252f}, {.232f,1.434f,.254f}, {.353f,1.184f,.259f},
    {.463f,1.043f,.264f}, {.643f,.969f,.265f},
    {-.064f,1.451f,.252f}, {-.232f,1.434f,.254f}, {-.353f,1.184f,.259f},
    {-.463f,1.043f,.264f}, {-.643f,.969f,.265f},
    {.171f,.863f,.238f}, {.211f,.586f,.213f}, {.275f,.306f,.272f},
    {.292f,.154f,-.042f}, {.296f,.138f,-.225f},
    {-.171f,.863f,.238f}, {-.211f,.586f,.213f}, {-.275f,.306f,.272f},
    {-.292f,.154f,-.042f}, {-.296f,.138f,-.225f}
}};

float Ramp(float a, float b, float value, float ease = 1) {
    const float t = std::clamp((value - a) / (b - a), 0.f, 1.f);
    return t + ease * (t * t * (3 - 2 * t) - t);
}

using Weights = std::array<float, JointCount>;
Influence Pack(Weights w) {
    Influence out;
    float sum = 0;
    for (size_t k = 0; k < 4; ++k) {
        auto largest = std::max_element(w.begin(), w.end());
        if (*largest < .0001f) break;
        out.joints[k] = static_cast<uint8_t>(largest - w.begin());
        out.weights[k] = *largest;
        sum += *largest;
        *largest = 0;
    }
    for (auto& weight : out.weights) weight /= sum;
    return out;
}

void Trunk(Weights& w, float y, float share) {
    const float spine = Ramp(.947f,1.147f,y);
    const float chest = Ramp(1.128f,1.322f,y);
    const float neck = Ramp(1.481f,1.595f,y);
    const float head = Ramp(1.568f,1.633f,y);
    w[JHips] += share * (1 - spine);
    w[JSpine] += share * spine * (1 - chest);
    w[JChest] += share * spine * chest * (1 - neck);
    w[JNeck] += share * neck * (1 - head);
    w[JHead] += share * neck * head;
}

void Sleeve(Weights& w, const XMFLOAT3& p, float share) {
    const int shoulder = p.x > 0 ? JLeftShoulder : JRightShoulder;
    const float x = std::abs(p.x);
    // Project onto the limb centreline, not horizontal planes. A forearm
    // rotation should bend the cuff and the entire mitten as one piece.
    const float elbow = Ramp(-.110f,.105f,.51f * (x - .353f) + .86f * (1.184f - p.y));
    const float wrist = Ramp(-.065f,.041f,.79f * (x - .463f) + .61f * (1.043f - p.y));
    const float clavicle = .55f * Ramp(1.282f,1.455f,p.y) * (1 - Ramp(.164f,.314f,x));
    w[shoulder] = share * clavicle;
    w[shoulder+1] = share * (1 - clavicle) * (1 - elbow);
    w[shoulder+2] = share * (1 - clavicle) * elbow * (1 - wrist);
    w[shoulder+3] = share * (1 - clavicle) * elbow * wrist;
}

void Trousers(Weights& w, const XMFLOAT3& p) {
    const float x = std::abs(p.x);
    // The crotch and zipper stay on the pelvis, while the outside of each
    // thigh follows the ball joint higher up the suit.
    const float middle = .741f + .113f * Ramp(0,.245f,x);
    const float span = .19f - .04f * Ramp(.24f,.44f,p.z) + .022f * Ramp(.23f,.03f,p.z);
    const float inside = Ramp(-.012f,.110f,x + .060f * Ramp(.88f,.52f,p.y),.93f);
    const float leg = inside * (1 - Ramp(middle - span,std::min(1.018f,middle + span),p.y,.04f));
    // A wide, nearly linear blend behind the knee avoids folding the thick
    // back of a trouser leg inside out when the shin rotates backwards.
    const float halfWidth = .205f + .105f * Ramp(.23f,.46f,p.z);
    const float knee = 1 - Ramp(.573f - halfWidth,.573f + halfWidth,p.y,.04f);
    const float ankle = 1 - Ramp(.197f,.472f,p.y,.04f);
    Trunk(w,p.y,1 - leg);
    // Split the centre seam evenly. Rounding a near-zero x coordinate to
    // either side would open a crack when the thighs move apart.
    const float left = Ramp(-.007f,.007f,p.x);
    for (int thigh : {JLeftUpperLeg,JRightUpperLeg}) {
        const float share = leg * (thigh == JLeftUpperLeg ? left : 1 - left);
        w[thigh] = share * (1 - knee);
        w[thigh+1] = share * knee * (1 - ankle);
        w[thigh+2] = share * knee * ankle;
    }
}

void Boot(Weights& w, const XMFLOAT3& p) {
    const int foot = p.x > 0 ? JLeftFoot : JRightFoot;
    const float toes = 1 - Ramp(-.094f,.083f,p.z);
    w[foot] = 1 - toes;
    w[foot+1] = toes;
}

// The sleeve and the belly are separate shells below the armpit, even
// where their surfaces nearly touch. Flood *along edges* from the cuffs
// up to that cut. Share an index at UV seams, never across the air gap.
std::vector<float> SleeveMask(const MeshData& mesh, const std::vector<XMFLOAT3>& p) {
    std::map<std::array<int,3>,size_t> seams;
    std::vector<size_t> weld;
    for (size_t i = 0; i < p.size(); ++i) {
        auto key = [](float a) { return static_cast<int>(std::lround(a * 100000)); };
        const std::array<int,3> xyz{key(p[i].x), key(p[i].y), key(p[i].z)};
        weld.push_back(seams.emplace(xyz,i).first->second);
    }
    std::vector<std::vector<size_t>> adjacent(p.size());
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        for (size_t e = 0; e < 3; ++e) {
            const size_t a = weld[mesh.indices[i+e]], b = weld[mesh.indices[i+(e+1)%3]];
            if (a == b) continue;
            adjacent[a].push_back(b);
            adjacent[b].push_back(a);
        }
    }
    std::vector<float> mask(p.size(),0);
    std::vector<size_t> front;
    for (const auto i : weld) {
        if (std::abs(p[i].x) > .5f && p[i].y > .91f && p[i].y < 1.10f && !mask[i]) {
            mask[i] = 1;
            front.push_back(i);
        }
    }
    constexpr float cut = 1.275f;
    for (size_t k = 0; k < front.size(); ++k) {
        for (const auto i : adjacent[front[k]]) {
            if (p[i].y >= cut || mask[i]) continue;
            mask[i] = 1;
            front.push_back(i);
        }
    }
    if (front.size() < 200 || front.size() > p.size()/2) return {};
    // Both sides meet at the same weight on the armpit ring. Measure the
    // falloff in metres, not edge hops: the shortest edge here is 1.2 mm.
    std::vector<float> share(p.size());
    for (size_t i = 0; i < p.size(); ++i) {
        const float drop = std::max(0.f,cut - p[i].y);
        const float offset = std::abs(p[i].x) - .268f - .055f * Ramp(1.28f,1.52f,p[i].y);
        const float distance = offset + (mask[weld[i]] ? 1.29f : -1.29f) * drop;
        share[i] = Ramp(-.155f,.155f,distance,.56f) * (1 - Ramp(1.484f,1.612f,p[i].y));
    }
    return share;
}
}

bool CostumeBody(const ModelAsset& model, const std::vector<size_t>& meshes, size_t& body) {
    // Recognize the supplied geometry, independent of its filename or path.
    // Re-exported or edited topologies must go back to general fitting.
    if (meshes.size() != 46) return false;
    size_t count = 0;
    for (size_t i : meshes) count += model.meshes[i].vertices.size();
    if (count != 45106) return false;
    constexpr std::pair<std::string_view,size_t> pieces[] = {
        {"Plane003",14160}, {"Box002",5616}, {"Box003",2880}, {"Box004",3072},
        {"Box005",6912}, {"Object004",1536}, {"Box006",3840}, {"Plane004",7584},
        {"Box011",9408}, {"Box013",3360}, {"Box014",12480}
    };
    for (const auto& piece : pieces) {
        size_t i = 0;
        while (i < meshes.size() && PartName(model.meshes[meshes[i]].name) != piece.first) ++i;
        if (i == meshes.size() || model.meshes[meshes[i]].indices.size() != piece.second) return false;
        if (piece.first == "Plane003") body = i;
    }
    return model.meshes[meshes[body]].vertices.size() == 2644;
}

bool FitCostume(const ModelAsset& model, const std::vector<size_t>& meshes, const std::vector<size_t>& offsets,
                const std::vector<XMFLOAT3>& positions, Landmarks& joints, std::vector<Influence>& output) {
    size_t body = 0;
    if (!CostumeBody(model,meshes,body)) return false;
    auto name = [&](size_t i) { return PartName(model.meshes[meshes[i]].name); };
    const auto& suit = model.meshes[meshes[body]];
    auto lo = positions[offsets[body]], hi = lo;
    for (size_t v = 0; v < suit.vertices.size(); ++v) {
        const auto& p = positions[offsets[body] + v];
        lo = {std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi = {std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    const float scale = (hi.y - lo.y) / 1.5687f;
    if (!(scale > 0) || std::abs((hi.x-lo.x) / scale - 1.212f) > .003f ||
        std::abs((hi.z-lo.z) / scale - .531f) > .003f) return false;
    const XMFLOAT3 origin{(lo.x+hi.x)*.5f,lo.y-.06936f*scale,lo.z+.013f*scale};
    auto local = [&](size_t v) {
        const auto& p = positions[v];
        return XMFLOAT3{(p.x-origin.x)/scale,(p.y-origin.y)/scale,(p.z-origin.z)/scale};
    };
    std::vector<XMFLOAT3> vertices;
    for (size_t v = 0; v < suit.vertices.size(); ++v) vertices.push_back(local(offsets[body]+v));
    const auto mask = SleeveMask(suit,vertices);
    if (mask.empty()) return false;
    for (size_t i = 0; i < meshes.size(); ++i) {
        // A character looking the other way has the tail and pocket reversed.
        if (name(i) == "Plane004" && local(offsets[i]).z > .16f) return false;
    }

    for (size_t i = 0; i < joints.size(); ++i) {
        const auto& p = CostumeBind[i];
        joints[i] = {origin.x + scale*p.x, origin.y + scale*p.y, origin.z + scale*p.z};
    }
    output.resize(positions.size());
    for (size_t i = 0; i < meshes.size(); ++i) {
        const auto part = name(i);
        for (size_t v = 0; v < model.meshes[meshes[i]].vertices.size(); ++v) {
            const auto p = local(offsets[i]+v);
            Weights weights{};
            if (i == body) {
                if (mask[v] > 0) {
                    Sleeve(weights,p,mask[v]);
                    Trunk(weights,p.y,1 - mask[v]);
                } else Trousers(weights,p);
            } else if (part == "Box002" || part == "Box003") {
                Boot(weights,p);
            } else if (part == "Box005") {
                weights[p.x > 0 ? JLeftHand : JRightHand] = 1;
            } else if (part == "Box004" || (part == "Box013" && p.y < 1.4f)) {
                // Tail and its spikes move with the sacrum, never the legs.
                Trunk(weights,std::min(p.y,1.1f),1);
            } else if (part == "Object004" || part == "Box006" || part == "Plane004" || part == "Box014") {
                Trunk(weights,p.y,1); // zipper, buttons, pocket, hood cords
            } else {
                weights[JHead] = 1; // face, hair, hood and hood spikes
            }
            output[offsets[i]+v] = Pack(weights);
        }
    }
    return true;
}
}

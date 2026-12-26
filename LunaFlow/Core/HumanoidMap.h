#pragma once
#include "Core/Scene.h"
#include <unordered_map>

namespace LunaFlow::RigFit {
// Resolve one skeleton once per operation. Repeated best matches stay
// ambiguous. Callers can restrict the search to a single scene object.
class HumanoidMap {
public:
    explicit HumanoidMap(const SkeletonData&,const std::vector<uint8_t>* member=nullptr);
    int Find(const std::string& canonical) const;
    int Match(const HumanoidMap& target,size_t index) const;
    const SkeletonData& skeleton;
private:
    struct Candidate {int index=-1,priority=-1;};
    std::unordered_map<std::string,Candidate> names_;
    std::unordered_map<std::string,int> paths_,tokens_;
};
}

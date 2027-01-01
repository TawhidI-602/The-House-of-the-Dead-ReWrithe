// Character Maker (user 2026-12-17, docs/charmaker.md): the audit of the arcade skeletons the maker builds on. Testing /
// research only (`--charmaker-audit <regions>`): per creature type its node count, its skeleton family (types whose part
// trees match node for node: the same parents and the same joints, so a part model of one fits the other's joint) and
// the part classes of its nodes. Reads the program ROM's tables only (CreatureAnimations)
#include "game/charmaker.h"

#include "assets/arcade_anim.h"

#include <cstdio>
#include <map>
#include <sstream>
#include <string>

namespace hotd::game::charmaker {

std::string skeletonSignature(const Skeleton& s)
{
    std::string sig;
    for (const SkeletonNode& n : s.nodes)
        sig += std::to_string(n.parent) + ":" + std::to_string(n.joint) + (n.model ? "m" : "-") + " ";
    return sig;
}

std::string audit(const CreatureAnimations& anim)
{
    std::ostringstream o;
    std::map<std::string, int> family;   // signature -> its first type
    o << "type | body name | nodes | family (first type with this tree) | classes (node:class) | group\n";
    for (int t = 0; t < anim.typeCount(); ++t) {
        const Skeleton& s = anim.skeleton(t);
        if (s.nodes.empty())
            continue;
        const std::string sig = skeletonSignature(s);
        const int fam = family.emplace(sig, t).first->second;
        o << t << " | " << anim.bodyName(t) << " | " << s.nodes.size() << " | " << fam << " | ";
        for (size_t n = 0; n < s.nodes.size(); ++n)
            o << n << ":" << anim.partClass(t, s.nodes[n].joint) << (s.nodes[n].model ? "" : "(no model)") << " ";
        const int g = groupOf(t);
        o << "| " << (g == kMale ? "Male" : g == kFemale ? "Female" : g == kCreature ? "Creature" : "-") << "\n";
    }
    return o.str();
}

}   // namespace hotd::game::charmaker

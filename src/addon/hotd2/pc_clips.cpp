// HOTD2 add-on: the PC version's own motions (pc_clips.h).
#include "addon/hotd2/pc_clips.h"

#include "addon/hotd2/body_data.h"
#include "addon/hotd2/character_passes.h"

#include <set>
#include <utility>

namespace hotd::hotd2 {

bool hasPcClips(const std::string& body)
{
    static const std::set<std::string> kBodies{"boss5", "b6boss5", "boss6", "zsass", "zslman", "zstin", "zngold"};
    return kBodies.count(body) != 0;
}

bool addMissingClips(CharacterModel& model, const CharacterModel& from)
{
    if (model.nodes.size() != from.nodes.size()) return false;
    for (size_t i = 0; i < model.nodes.size(); ++i)
        if (model.nodes[i].parent != from.nodes[i].parent) return false;
    std::set<std::pair<std::string, int>> have;
    for (const CharClip& c : model.clips) have.insert({c.family, c.place});
    for (const CharClip& c : from.clips)
        if (have.insert({c.family, c.place}).second) model.clips.push_back(c);
    return true;
}

bool addPcClips(PcGame& pc, CharacterModel& model, std::string& err)
{
    const Body* body = pc.body(model.body);
    if (!body) return true;   // (not in this program's tables: the cartridge's clips alone)
    CharacterModel theirs;
    CharacterStats stats;
    if (!buildBody(pc, *body, theirs, stats, err) || !chestUnderHips(theirs, err)) return false;
    if (!addMissingClips(model, theirs)) {
        err = "the PC version's " + model.body + " has another skeleton";
        return false;
    }
    return true;
}

} // namespace hotd::hotd2

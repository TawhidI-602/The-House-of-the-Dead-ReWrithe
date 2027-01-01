// the PC version's own motions onto the cartridge's rigs (addon/hotd2/pc_clips.h), on made-up data
#include "check.h"

#include "addon/hotd2/pc_clips.h"

using namespace hotd::hotd2;

namespace {
CharClip clip(const char* family, int place, int frames)
{
    CharClip c;
    c.family = family, c.place = place, c.frames = frames;
    return c;
}
} // namespace

TEST(hotd2, pc_clips_fill_only_the_missing_places)
{
    CharacterModel cart, pc;
    cart.nodes.resize(2), pc.nodes.resize(2);
    cart.nodes[1].parent = 0, pc.nodes[1].parent = 0;
    cart.clips = {clip("boss6", 13, 10), clip("boss6", 16, 10)};
    pc.clips = {clip("boss6", 13, 99), clip("boss6", 14, 20), clip("boss6", 15, 30), clip("boss6", 16, 99)};
    CHECK(addMissingClips(cart, pc));
    CHECK_EQ(cart.clips.size(), size_t(4));
    CHECK_EQ(cart.clips[0].frames, 10);   // (the cartridge's own stays)
    CHECK_EQ(cart.clips[2].place, 14);
    CHECK_EQ(cart.clips[3].place, 15);
    CharacterModel other;
    other.nodes.resize(3);
    CHECK(!addMissingClips(cart, other));
    CHECK_EQ(cart.clips.size(), size_t(4));
    CHECK(hasPcClips("boss6"));
    CHECK(!hasPcClips("boss1z"));
}

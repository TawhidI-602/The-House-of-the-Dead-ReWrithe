// galanim (2026-12-21; docs/rigged_characters.md "In the Gallery"): a HOTD2 rig's own clips in the Gallery: which
// setting shows them, the Motion row's list and label, the next / previous clip, the looping time; and the shared clip
// sampling (assets/clip_pose) the scene player, the rig swaps and the Gallery pose by. Suite "rig" (the test
// mannequin with its clip: assets/rig_test.cpp)
#include "check.h"

#include "assets/clip_pose.h"
#include "assets/rig.h"
#include "game/gallery_clips.h"

#include <cmath>
#include <filesystem>

namespace fs = std::filesystem;
using namespace hotd;
using namespace hotd::game;

namespace {
ImportSkin::Clip namedClip(const char* name, float length)
{
    ImportSkin::Clip c;
    c.name = name;
    c.length = length;
    return c;
}
} // namespace

TEST(rig, gallery_clips_choice_and_list)
{
    // no rig, a rig without clips: HOTD1's motions whatever the setting
    CHECK(!galleryOwnClips(nullptr, kGalAnimOwn));
    ImportSkin none;
    CHECK(!galleryOwnClips(&none, kGalAnimOwn));
    CHECK(!galleryOwnClips(&none, kGalAnimHotd1));
    CHECK(galleryClipNames(&none).empty());
    CHECK(galleryClipLabel(galleryClipNames(&none), 0) == "-");
    // clips: their own by default (Own is 0, the setting's first value), HOTD1's when chosen
    ImportSkin sk;
    sk.clips = {namedClip("james_0_m01", 1.0f), namedClip("", 2.0f), namedClip("walk", 0.5f)};
    CHECK_EQ(int(kGalAnimOwn), 0);
    CHECK(galleryOwnClips(&sk, kGalAnimOwn));
    CHECK(!galleryOwnClips(&sk, kGalAnimHotd1));
    CHECK(std::string(galleryAnimationsName(kGalAnimOwn)) == "HOTD2 (own)");
    CHECK(std::string(galleryAnimationsName(kGalAnimHotd1)) == "HOTD1");
    // the list: the file's order, an unnamed clip numbered from 1
    const std::vector<std::string> names = galleryClipNames(&sk);
    if (!CHECK_EQ(names.size(), size_t(3))) return;
    CHECK(names[0] == "james_0_m01");
    CHECK(names[1] == "Clip 2");
    CHECK(names[2] == "walk");
    CHECK(galleryClipLabel(names, 0) == "1 / 3:  james_0_m01");
    CHECK(galleryClipLabel(names, 2) == "3 / 3:  walk");
    CHECK(galleryClipLabel(names, 3) == "-");
    // next / previous, wrapping
    CHECK_EQ(galleryStepClip(0, 1, 3), 1);
    CHECK_EQ(galleryStepClip(2, 1, 3), 0);
    CHECK_EQ(galleryStepClip(0, -1, 3), 2);
    CHECK_EQ(galleryStepClip(0, 1, 0), 0);
}

TEST(rig, gallery_clips_time)
{
    // the clip's time loops over its length, at its speed; a clip of length 0 holds at 0
    CHECK_NEAR(galleryClipAdvance(0.0f, 0.25f, 1.0f, 1.0f), 0.25f, 1e-6f);
    CHECK_NEAR(galleryClipAdvance(0.9f, 0.25f, 1.0f, 1.0f), 0.15f, 1e-5f);
    CHECK_NEAR(galleryClipAdvance(0.0f, 0.25f, 2.0f, 1.0f), 0.5f, 1e-6f);
    CHECK_NEAR(galleryClipAdvance(0.3f, 1.0f, 1.0f, 0.0f), 0.0f, 1e-6f);
    CHECK_NEAR(clip::wrapTime(2.5f, 1.0f, true), 0.5f, 1e-6f);
    CHECK_NEAR(clip::wrapTime(-1.0f, 1.0f, true), 0.0f, 1e-6f);
    CHECK_NEAR(clip::wrapTime(2.5f, 1.0f, false), 2.5f, 1e-6f);
}

TEST(rig, gallery_clips_sampling)
{
    // a channel: linear between keys, held at the ends, step held until the next key
    ImportSkin::Channel ch;
    ch.path = 1;
    ch.times = {0.0f, 1.0f};
    ch.values = {0, 0, 0, 2, 4, 6};
    float v[4];
    clip::sample(ch, 0.5f, v);
    CHECK_NEAR(v[0], 1.0f, 1e-6f);
    CHECK_NEAR(v[2], 3.0f, 1e-6f);
    clip::sample(ch, 5.0f, v);
    CHECK_NEAR(v[1], 4.0f, 1e-6f);
    ch.step = true;
    clip::sample(ch, 0.9f, v);
    CHECK_NEAR(v[0], 0.0f, 1e-6f);
    // the test mannequin's clip ("raise_left_arm"): the rest pose gives identity skinning, the clip moves the arm and
    // keeps the hips; rig::clipHips is the hips' place either way
    rig::TestRigOptions o;
    o.clip = true;
    const std::string f = (fs::path(test::tempDir("gallery_clips")) / "clip.gltf").string();
    std::string err;
    if (!CHECK_MSG(rig::writeTestRig(f, o, err), err)) return;
    rig::RigModel m;
    if (!CHECK_MSG(rig::loadRig(f, rig::RigOptions{}, rig::kGameForwardZ, m, err), err)) return;
    if (!CHECK_EQ(m.skin->clips.size(), size_t(1))) return;
    CHECK(galleryOwnClips(m.skin.get(), kGalAnimOwn));
    CHECK(galleryClipNames(m.skin.get()) == std::vector<std::string>{"raise_left_arm"});
    std::vector<clip::M4> rest, posed;
    clip::skinMatrices(*m.skin, nullptr, 0.0f, m.order, rest);
    float worst = 0;
    for (const clip::M4& s : rest)
        for (int i = 0; i < 16; ++i) worst = std::max(worst, std::fabs(s[size_t(i)] - ((i % 5) == 0 ? 1.0f : 0.0f)));
    CHECK_NEAR(worst, 0.0f, 1e-4f);
    clip::skinMatrices(*m.skin, &m.skin->clips[0], 1.0f, m.order, posed);
    const int arm = m.boneOfRole[rig::kUpperArmL];
    if (!CHECK(arm >= 0)) return;
    CHECK(std::fabs(posed[size_t(arm)][0] - 1.0f) > 0.5f);   // (turned 90 degrees: its x axis moved)
    const rig::V3 h0 = rig::clipHips(m, nullptr, 0.0f), h1 = rig::clipHips(m, &m.skin->clips[0], 1.0f);
    for (int k = 0; k < 3; ++k) CHECK_NEAR(h0[size_t(k)], h1[size_t(k)], 1e-4f);
    CHECK(h0[1] > 0.5f);   // (the hips above the feet)
}

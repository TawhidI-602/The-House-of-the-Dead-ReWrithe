// scripted scenes (recap, 2026-12-20; docs/modding/scenes.md): the scene.ini parser (every section, the problems it
// leaves out), the Hermite curves, the camera's axes and the environment keys. No game data, no art (suite "mods":
// scenes are a mod type)
#include "check.h"

#include "game/scene_script.h"

#include <cmath>
#include <filesystem>
#include <fstream>

using namespace hotd;

namespace {

bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }

const char* const kScene =
    "[scene]\n"
    "name = Test Scene\n"
    "length = 300\n"
    "fov = 45\n"
    "ambient = 0.3\n"
    "diffuse = 1.4\n"
    "intro = on\n"
    "[environment]\n"
    "fog = 0, 151, 0, 0, -1000, 6000\n"
    "light = 0, 0.9, 0.4, 0.2, 1.0\n"
    "light = 200, 0.7, 0.2, 0.0, 0.65\n"
    "light_dir = 0, 90, 0\n"
    "black = 280, 299\n"
    "[piece]\n"
    "file = models/box.glb\n"
    "scale = 2\n"
    "[piece]\n"
    "file = ../outside.glb   ; refused: outside the folder\n"
    "[camera]\n"
    "from = 0\n"
    "to = 99\n"
    "pos.x = 0, 0\n"
    "pos.x = 100, 100, 1, 1\n"
    "pos.y = 0, 10\n"
    "pos.z = 0, -50\n"
    "target.x = 0, 0\n"
    "target.y = 0, 10\n"
    "target.z = 0, 0\n"
    "[camera]\n"
    "from = 100\n"
    "to = 279\n"
    "start = 30\n"
    "pos.x = 0, 0\n"
    "pos.y = 0, 0\n"
    "pos.z = 0, 0\n"
    "target.x = 0, 0\n"
    "target.y = 0, 0\n"
    "target.z = 0, 1\n"
    "roll = 0, 90\n"
    "[camera]\n"
    "from = 5\n"
    "pos.x = 0, 0   ; no target: left out\n"
    "[actor]\n"
    "name = walker\n"
    "rig = rigs/walker.glb\n"
    "clip = walk\n"
    "pos = 1, 2, 3\n"
    "rotation = 0, 90, 0\n"
    "move = 50, 10, 0, 0\n"
    "move = 10, 0, 0, 0\n"
    "standin = BO_zombie\n"
    "standin_motion = MO_z_walk_g\n"
    "[actor]\n"
    "name = nobody\n"
    "[sound]\n"
    "file = audio/music.ogg\n"
    "at = 10\n"
    "music = on\n"
    "[caption]\n"
    "text = 1998, somewhere\n"
    "from = 20\n"
    "to = 80\n"
    "[bogus]\n";

} // namespace

TEST(mods, scene_parse)
{
    const std::string dir = hotd::test::tempDir("scene_parse");
    scene::Script s;
    CHECK(scene::parse(kScene, dir, s));
    CHECK_EQ(s.name, std::string("Test Scene"));
    CHECK_EQ(s.length, 300);
    CHECK(s.intro);
    CHECK(near(s.fov, 45));
    CHECK_EQ(s.pieces.size(), size_t(1));   // the one outside the folder is left out
    CHECK(s.pieces.size() == 1 && near(s.pieces[0].scale[1], 2));
    CHECK(s.pieces.size() == 1 && s.pieces[0].file.find("box.glb") != std::string::npos);
    CHECK_EQ(s.cameras.size(), size_t(2));  // the one without target curves is left out
    CHECK(s.cameras.size() == 2 && near(s.cameras[1].start, 30));
    CHECK_EQ(s.actors.size(), size_t(1));   // "nobody": no rig, no stand-in
    CHECK(s.actors.size() == 1 && s.actors[0].moves.size() == 2 && s.actors[0].moves[0].frame == 10);   // sorted
    CHECK(s.actors.size() == 1 && s.actors[0].standInMotion == "MO_z_walk_g" && near(s.actors[0].rotation[1], 90));
    CHECK(s.sounds.size() == 1 && s.sounds[0].music && s.sounds[0].at == 10);
    CHECK(s.pictures.size() == 1 && s.pictures[0].file.empty() && s.pictures[0].text == "1998, somewhere");
    CHECK_EQ(s.fog.size(), size_t(1));
    CHECK(s.fog.size() == 1 && near(s.fog[0].color[0], 151.0f / 255.0f) && near(s.fog[0].nearZ, -1000));
    CHECK_EQ(s.light.size(), size_t(2));
    CHECK(s.problems.size() >= 4);   // ../outside, the camera, the actor, [bogus]
    CHECK_EQ(scene::length(s), 300);
    // no camera at all: nothing playable
    scene::Script e;
    CHECK(!scene::parse("[scene]\nname = x\n", dir, e));
    // load() reads scene.ini from the folder
    std::ofstream(std::filesystem::path(dir) / "scene.ini") << kScene;
    scene::Script l;
    CHECK(scene::load(dir, l) && l.cameras.size() == 2);
}

TEST(mods, scene_curves)
{
    using scene::Key;
    // empty: the fallback; before / after: the end values
    CHECK(near(scene::evalCurve({}, 5, 7), 7));
    const std::vector<Key> lin = {{0, 0, 1, 1}, {10, 10, 1, 1}};
    CHECK(near(scene::evalCurve(lin, -5), 0));
    CHECK(near(scene::evalCurve(lin, 50), 10));
    // slopes matching the straight line: Hermite gives the line exactly
    for (float t : {0.0f, 2.5f, 5.0f, 7.5f, 10.0f}) CHECK(near(scene::evalCurve(lin, t), t));
    // flat slopes: ease in / out, the middle half way, symmetric
    const std::vector<Key> ease = {{0, 0, 0, 0}, {10, 10, 0, 0}};
    CHECK(near(scene::evalCurve(ease, 5), 5));
    CHECK(near(scene::evalCurve(ease, 2.5f) + scene::evalCurve(ease, 7.5f), 10));
    CHECK(scene::evalCurve(ease, 2.5f) < 2.5f);   // slow start
    // the slopes are per time unit: a key 20 apart with slope 1 (out) is not the same curve as 10 apart
    const std::vector<Key> wide = {{0, 0, 1, 1}, {20, 0, 1, 1}};
    // h10 (s = 0.25) = 0.140625, x dt 20 x slope 1; h11 = -0.046875 x 20 x 1
    CHECK(near(scene::evalCurve(wide, 5), 0.140625f * 20 - 0.046875f * 20));
    // three keys: the second segment uses its own keys
    const std::vector<Key> three = {{0, 0, 0, 0}, {10, 10, 0, 0}, {20, 0, 0, 0}};
    CHECK(near(scene::evalCurve(three, 15), 5));
}

TEST(mods, scene_camera_environment)
{
    const std::string dir = hotd::test::tempDir("scene_cam");
    scene::Script s;
    CHECK(scene::parse(kScene, dir, s));
    // segment 1: from (0, 10, -50) toward (0, 10, 0): looking along +z, level
    scene::View v = scene::cameraAt(s, 0);
    CHECK(v.valid);
    CHECK(near(v.pos[1], 10) && near(v.pos[2], -50));
    CHECK(near(v.fwd[2], 1) && near(v.right[0], 1) && near(v.up[1], 1));
    CHECK(near(v.fovDeg, 45));   // no fov curve: the scene's
    // pos.x 0 -> 100 with slopes 0 then 1 over 100 frames: frame 100 is the second segment's
    v = scene::cameraAt(s, 99.5f);
    CHECK(v.valid && v.pos[0] > 90);
    // segment 2 (start 30): roll 90 turns the right axis onto the old up
    v = scene::cameraAt(s, 150);
    CHECK(v.valid && near(v.right[1], 1) && near(v.up[0], -1));
    // after the last segment: none
    CHECK(!scene::cameraAt(s, 290).valid);
    // a view straight down keeps sane axes
    scene::View d;
    scene::lookAt({0, 10, 0}, {0, 0, 0}, 0, d);
    CHECK(near(d.fwd[1], -1) && near(d.right[0], 1) && std::fabs(d.up[0]) < 1e-4f);

    // environment: fog from 0, the light changes at 200, black 280..299
    scene::Environment e = scene::environmentAt(s, 10);
    CHECK(e.fog && near(e.fogFar, 6000) && !e.black);
    CHECK(near(e.ambient[0], 0.9f * 0.3f) && near(e.diffuse[0], 0.9f * 1.4f));
    CHECK(near(e.lightDir[1], -1));   // pitch 90: straight down
    e = scene::environmentAt(s, 250);
    CHECK(near(e.ambient[0], 0.7f * 0.65f * 0.3f) && near(e.diffuse[1], 0.2f * 0.65f * 1.4f));
    CHECK(scene::environmentAt(s, 285).black);

    // behind the menu: the black-out and the frames after the last camera are no pictures; the cut at 100; the plain look
    CHECK(scene::shownAt(s, 0) && scene::shownAt(s, 279) && !scene::shownAt(s, 285) && !scene::shownAt(s, 299));
    CHECK_EQ(scene::shotAt(s, 99), 0);
    CHECK_EQ(scene::shotAt(s, 100), 1);
    CHECK_EQ(scene::shotAt(s, 290), -1);
    CHECK(s.menuFilter);
    e = scene::environmentAt(s, 10);
    scene::plainLook(e);
    CHECK(!e.fog && near(e.ambient[0], 0.9f * 0.3f) && near(e.ambient[1], e.ambient[0]) && near(e.ambient[2], e.ambient[0]));
    CHECK(near(e.diffuse[2], 1 - 0.9f * 0.3f) && near(e.actorDiffuse[1], 1 - 0.9f * 0.3f) &&   // (0.9 x 1.4 would burn out white)
          near(e.actorAmbient[2], 0.9f * 0.3f));
}

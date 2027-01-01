// HOTD2 add-on: the Character Creator's tags on a pack body (character_passes.h): each material's extras "creator", and
// for a picture with more than one class the class of each texel in its alpha. The prototype's glbcreator.py, then
// shirts.py (the shirt, tie and cuffs under a jacket and gloves keep off the colors). Our own code.
#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/creator_classes.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace hotd::hotd2 {

namespace {

constexpr int kHeadJoint = 2;
// the alpha of an opaque texel, by class 0..5 (renderer.cpp reads them back; 5: a beard painted flat, which gets the game's combed strands)
constexpr uint8_t kAlphaOf[6] = {255, 254, 252, 253, 251, 250};
constexpr uint8_t kKept = 252, kSkin = 254, kOpaque = 250;

// pictures kept whole, by body (the first 4 digits of their keys)
struct Kept {
    const char* body;
    const char* pictures;
};
constexpr Kept kWhole[] = {
    {"player1", "2ef4 5d6b c525 c2c7"}, {"player2", "2ef4 5d6b c525 c2c7"}, {"player4", "2ef4 5d6b c525 c2c7"},
    {"player_gold", "2ef4 5d6b 6dbe ce8d c525 c2c7"}, {"logan", "2ef4 5d6b c525 c2c7"}, {"hou", "549e 4e43 a7a4 ab76"},
    {"hito_fem", "2ef4 5d6b 6dbe ce8d"}, {"hito_mario", "2ef4 5d6b 6dbe ce8d"}, {"hito_mario2", "5d6b"},
    {"hito_man", "2b23 5d6b"}, {"hito_marioaa", "04e7 357e d432"}, {"hito_buru", "2ef4 5d6b 229b 74c5"},
    {"player3", "832e 9111"}, {"hito_galaa", "694f"}, {"hito_baba", "4622"}, {"curien", "274e"}, {"znsam2b", "3476"},
    {"zslman", "de4c a8cd"}, {"zstin", "be6e"}, {"znkagex", "be6e 0279"}, {"logan_hod1", "274e c25c"},
    {"hou_hod1", "0861 2878"}, {"deka_otoko", "69d6 941f d0be f34d 20c3"}};

// a shirt painted into a jacket's front picture: a shape in 256ths of the picture
struct Shirt {
    const char* body;
    const char* picture;
    std::vector<std::pair<int, int>> corners;
};
const Shirt kShirts[] = {{"player1", "2f14", {{78, 0}, {180, 0}, {152, 52}, {128, 96}, {104, 52}}},
                         {"logan_hod1", "8d49", {{76, 0}, {182, 0}, {156, 110}, {128, 206}, {100, 110}}},
                         {"hou_hod1", "ff54", {{76, 0}, {182, 0}, {156, 110}, {128, 206}, {100, 110}}}};
// the glove's end on a forearm: its dark texels that are no skin
constexpr Kept kCuffs[] = {{"deka_otoko", "c112 5f62"}};

bool listed(const char* list, const std::string& key)
{
    return (" " + std::string(list) + " ").find(" " + key + " ") != std::string::npos;
}

// fills a convex shape row by row, the edges' texels taken as the prototype's drawing took them (PIL's polygon)
std::vector<uint8_t> filled(const std::vector<std::pair<double, double>>& p, int w, int h)
{
    std::vector<uint8_t> out(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y) {
        double lo = 1e300, hi = -1e300;
        for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
            const auto [ax, ay] = p[j];
            const auto [bx, by] = p[i];
            if (y < std::min(ay, by) || y > std::max(ay, by)) continue;
            const double x = ay == by ? ax : ax + (bx - ax) * (y - ay) / (by - ay);
            lo = std::min({lo, x, ay == by ? bx : x}), hi = std::max({hi, x, ay == by ? bx : x});
        }
        if (lo > hi) continue;
        for (int x = std::max(0, int(std::floor(lo + .5))); x <= std::min(w - 1, int(std::ceil(hi - .5))); ++x)
            out[size_t(y * w + x)] = 1;
    }
    return out;
}

void setTag(std::string& extras, const std::string& tag)
{
    const std::string open = ",\"extras\":{", name = "\"creator\":\"";
    const size_t have = extras.find(name);
    if (have != std::string::npos) {
        const size_t from = have + name.size();
        extras.replace(from, extras.find('"', from) - from, tag);
        return;
    }
    const size_t at = extras.find(open);
    if (at != std::string::npos) extras.insert(at + open.size(), name + tag + "\",");
}

} // namespace

void creatorTags(CharacterModel& model, const std::string& body)
{
    const size_t count = model.materials.size();
    std::vector<double> headSum(count, 0);
    std::vector<int> headMeshes(count, 0);
    std::set<size_t> gun;
    auto mesh = [&](const Groups& groups, bool isGun) {
        for (size_t m = 0; m < groups.size() && m < count; ++m) {
            if (groups[m].empty()) continue;
            size_t onHead = 0;
            for (const Triangle& t : groups[m])
                for (int k = 0; k < 3; ++k) onHead += t.joint[k] == kHeadJoint;
            headSum[m] += double(onHead) / double(3 * groups[m].size());
            ++headMeshes[m];
            if (isGun) gun.insert(m);
        }
    };
    mesh(model.parts, false);
    mesh(model.belt, false);
    mesh(model.gun, true);
    for (const ExtraMesh& x : model.extra) mesh(x.groups, false);

    std::set<int> painted;   // pictures whose alpha holds classes already
    for (size_t m = 0; m < count; ++m) {
        CharMaterial& mat = model.materials[m];
        // Dr. Curien's loose strands are plain black, no picture, on a joint of their own (user 2026-12-29: they stayed black under a white hair color)
        if (body == "curien" && mat.image < 0 && headMeshes[m] && mat.factor.find("[0,0,0,") != std::string::npos) setTag(mat.extras, "cloth");
        if (mat.image < 0 || !headMeshes[m] || mat.extras.find("\"blood\":\"wound\"") != std::string::npos ||
            mat.extras.find("\"blood\":\"shape\"") != std::string::npos)
            continue;
        if (gun.count(m)) {
            setTag(mat.extras, "keep");
            continue;
        }
        Image& picture = model.images[size_t(mat.image)].picture;
        CreatorClass c = creatorClass(pictureKey(picture), picture, headSum[m] / headMeshes[m] > .5);
        if (mat.extras.find("\"blood\":\"mark\"") != std::string::npos && c.texels.empty() && c.tag != "keep")
            c = creatorBloodMark(picture, c.tag == "skin");
        setTag(mat.extras, c.tag);
        if (c.texels.empty() || !painted.insert(mat.image).second) continue;
        for (size_t i = 0; i < c.texels.size(); ++i)
            if (picture.rgba[4 * i + 3] >= kOpaque) picture.rgba[4 * i + 3] = kAlphaOf[c.texels[i]];
    }

    std::set<int> shirted;
    for (size_t m = 0; m < count; ++m) {
        CharMaterial& mat = model.materials[m];
        if (mat.image < 0 || mat.extras.find("\"creator\":") == std::string::npos) continue;
        Image& picture = model.images[size_t(mat.image)].picture;
        const std::string key = pictureKey(picture).substr(0, 4);
        bool whole = false;
        for (const Kept& k : kWhole) whole = whole || (body == k.body && listed(k.pictures, key));
        if (whole) {
            setTag(mat.extras, "keep");
            continue;
        }
        const Shirt* shirt = nullptr;
        for (const Shirt& s : kShirts)
            if (body == s.body && key == s.picture) shirt = &s;
        bool cuff = false;
        for (const Kept& k : kCuffs) cuff = cuff || (body == k.body && listed(k.pictures, key));
        if (!shirt && !cuff) continue;
        setTag(mat.extras, "texels");
        if (!shirted.insert(mat.image).second) continue;
        std::vector<uint8_t> shape;
        if (shirt) {
            std::vector<std::pair<double, double>> corners;
            for (const auto& [x, y] : shirt->corners) corners.push_back({x * picture.w / 256.0, y * picture.h / 256.0});
            shape = filled(corners, picture.w, picture.h);
        }
        for (int y = 0; y < picture.h; ++y)
            for (int x = 0; x < picture.w; ++x) {
                uint8_t* p = &picture.rgba[4 * size_t(y * picture.w + x)];
                const bool there = shirt ? shape[size_t(y * picture.w + x)] != 0 : std::max({p[0], p[1], p[2]}) < 70;
                if (there && p[3] >= kOpaque && (p[3] != kSkin || shirt)) p[3] = kKept;
            }
    }
}

} // namespace hotd::hotd2

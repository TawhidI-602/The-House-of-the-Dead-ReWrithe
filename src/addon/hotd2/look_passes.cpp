// HOTD2 add-on: the pictures' fix-ups and the held gun (character_passes.h). The prototype's glbpatch.py redblood,
// frontpack.py pictures and gunnode.py.
#include "addon/hotd2/character_passes.h"

#include <algorithm>
#include <cstring>

namespace hotd::hotd2 {

namespace {

// wounds whose edges are greener than red by less than the general rule: these pictures' greener pixels too
struct GreenLeft {
    const char* body;
    const char* picture;   // the start of its name
};
constexpr GreenLeft kGreenLeft[] = {{"znken", "znken_4_"},       {"znken", "znken_22_"},   {"znonoo", "znonoo_10_"},
                                    {"znonoo", "znonoo_15_"},    {"znonoopa", "znonoopa_25_"}, {"boss2", "boss2_5_"},
                                    {"znebi4", "znebi4_8_"}};

const char* const kGunBodies[] = {"player1", "player2", "player3", "player4", "logan", "logan_hod1", "hou_hod1"};
constexpr const char* kHand = "05_R_hand";

} // namespace

void redBlood(CharacterModel& model, bool cards)
{
    for (CharImage& im : model.images) {
        std::vector<uint8_t>& p = im.picture.rgba;
        for (size_t i = 0; i + 3 < p.size(); i += 4) {
            const int r = p[i], g = p[i + 1], b = p[i + 2];
            if (g > r + 40 && g > b + 40) p[i] = uint8_t(g), p[i + 1] = uint8_t(int(r * 0.4)), p[i + 2] = uint8_t(int(b * 0.4));
        }
        for (const GreenLeft& left : kGreenLeft) {
            if (!cards || model.body != left.body || im.name.rfind(left.picture, 0) != 0) continue;
            for (size_t i = 0; i + 3 < p.size(); i += 4) {
                const int r = p[i], g = p[i + 1], b = p[i + 2];
                if (g > r + 3 && g >= b - 12)
                    p[i] = uint8_t(g), p[i + 1] = uint8_t(r), p[i + 2] = uint8_t(std::min(b, std::max(r, g * 3 / 10)));
            }
        }
    }
}

bool holdsGun(const std::string& body)
{
    for (const char* b : kGunBodies)
        if (body == b) return true;
    return false;
}

void splitGun(CharacterModel& model)
{
    int hand = -1;
    for (size_t i = 0; i < model.nodes.size(); ++i)
        if (model.nodes[i].name == kHand) hand = int(i);
    model.gun.assign(model.parts.size(), {});
    for (size_t m = 0; m < model.parts.size(); ++m) {
        if (model.parts[m].empty() || model.materials[m].image < 0) continue;
        bool onHand = true;
        for (const Triangle& t : model.parts[m])
            for (int k = 0; k < 3; ++k) onHand = onHand && t.joint[k] == hand;
        if (onHand) model.gun[m].swap(model.parts[m]);
    }
}

} // namespace hotd::hotd2

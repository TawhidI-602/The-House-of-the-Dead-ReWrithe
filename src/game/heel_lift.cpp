#include "game/heel_lift.h"

#include "game/runtime.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>

namespace hotd::game {

namespace {
constexpr int kSyndy = 10, kTackle = 512;   // (she throws herself, an arm gone)
constexpr uint32_t kFootL = 0x14C8, kFootR = 0x14C9, kToesL = 0x14D5, kToesR = 0x14D6;
// the soles' corners in the parts' own axes (x down the leg, y to the toes)
constexpr float kFootSole[][3] = {{1.63f, 0.73f, -0.54f}, {1.63f, 0.73f, 0.48f}, {1.66f, -0.17f, 0.0f}, {1.65f, -0.40f, 0.0f}};
constexpr float kToeSole[][3] = {{0.07f, -0.02f, -0.54f}, {0.07f, -0.02f, 0.54f}, {0.08f, 0.48f, -0.43f}, {0.08f, 0.48f, 0.43f}, {0.08f, 0.72f, 0.0f}};
}

float heelUnder(uint32_t model, const float m[12], const float camera[12], float floor)
{
    const bool foot = model == kFootL || model == kFootR;
    if (!foot && model != kToesL && model != kToesR)
        return -1e9f;
    float low = 1e9f;
    auto point = [&](const float* p) {
        float y = 0.0f;   // the point's world height: along the world's up axis as the camera sees it (its second column)
        for (int i = 0; i < 3; ++i)
            y += camera[3 + i] * (m[i] * p[0] + m[3 + i] * p[1] + m[6 + i] * p[2] + m[9 + i] - camera[9 + i]);
        low = std::min(low, y);
    };
    if (foot)
        for (const auto& p : kFootSole) point(p);
    else
        for (const auto& p : kToeSole) point(p);
    return floor - low;
}

float heelLift(float under)
{
    return std::clamp(under, 0.0f, kHeelLiftMax);
}

float heelDrop(float over)
{
    return std::clamp(over, 0.0f, kHeelDropMax);
}

void heelLiftFrame(Runtime& rt)
{
    std::map<uint32_t, float> floors, under;   // by body
    for (const DrawModel& d : rt.drawList)
        if (d.body != 0 && d.shadow && !floors.count(d.body) && rt.mem.at<int16_t>(d.body + 0xCC) == kSyndy)
            floors[d.body] = d.shadowFloor;
    if (floors.empty())
        return;
    for (const DrawModel& d : rt.drawList)
        if (const auto f = floors.find(d.body); f != floors.end() && !d.shadow) {
            float& u = under.try_emplace(d.body, -1e9f).first->second;
            u = std::max(u, heelUnder(d.model, d.m, rt.camera, f->second));
        }
    static const char* const mutant = std::getenv("HOTD_SURVIVAL_MUTANT");   // (testing: syndyhover)
    static const bool hover = mutant && std::strstr(mutant, "syndyhover");
    for (auto& [body, u] : under)
        u = u > 0 ? heelLift(u) : hover || rt.mem.at<port::a::Enemy>(body).life <= 0 || rt.mem.at<int16_t>(body + 0xD0) == kTackle ? 0.0f : -heelDrop(-u);
    auto raise = [&](uint32_t body, float* m) {
        if (const auto u = under.find(body); u != under.end())
            for (int i = 0; i < 3; ++i)
                m[9 + i] += rt.camera[3 + i] * u->second;
    };
    for (DrawModel& d : rt.drawList)   // (her shadow is of her as she is drawn)
        raise(d.body, d.m);
    for (Runtime::SkinDraw& s : rt.skinDraws)
        raise(s.body, s.a), raise(s.body, s.b);
}

} // namespace hotd::game

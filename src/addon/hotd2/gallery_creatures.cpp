// HOTD2 add-on: the Gallery's HOTD2 creatures (gallery_creatures.h). Our own code.
#include "addon/hotd2/gallery_creatures.h"

#include "addon/hotd2/keith_part.h"

#include <bit>
#include <cmath>

namespace hotd::hotd2 {

namespace {

// Bouere: the head model 0xC77 is its closed mouth, the 29 after it open it (class 0x11 of HOTD2's program)
constexpr uint32_t kFrogHead = 0xC77;
constexpr int kFrogSits = 0x178;

bool bouere(CharacterBuilder& builder, Creature& c, std::string& err)
{
    c = {"bouere", "Bouere", "A large frog that hops close and leaps to bite.", {}};
    if (!posedBody(builder, "frog", kFrogSits, 8, c.steps, err)) return false;
    croak(c.steps);
    return true;
}

// Murrer (class 0x40): a worm in rings, two jaws; its swim
constexpr int kMolSwims = 0x286;

bool murrer(CharacterBuilder& builder, Creature& c, std::string& err)
{
    c = {"murrer", "Murrer", "A toothed worm that swims in groups and leaps out to bite.", {}};
    return posedBody(builder, "mol", kMolSwims, 10, c.steps, err);
}

bool murrerGreen(CharacterBuilder& builder, Creature& c, std::string& err)
{
    if (!murrer(builder, c, err)) return false;
    c.key = "murrer_green", c.name = "Murrer (green)", c.text = "The green, scaly Murrer of the old waterways.";
    greenWorm(c.steps);
    return true;
}

// Moowl (class 0x42): no skeleton, the program places its models itself
struct Turtle {
    Affine a;
    Turtle move(float x, float y, float z) const { return {{a.m, a.m * V3{x, y, z} + a.t}}; }
    Turtle turn(int axis, int angle) const
    {
        const double r = (angle & 0xFFFF) * 3.14159265358979323846 / 32768, c = std::cos(r), s = std::sin(r);
        const M3 m = axis == 0 ? M3{{{1, 0, 0}, {0, c, -s}, {0, s, c}}}
                   : axis == 1 ? M3{{{c, 0, s}, {0, 1, 0}, {-s, 0, c}}}
                               : M3{{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
        return {{a.m * m, a.t}};
    }
};
float bits(uint32_t v) { return std::bit_cast<float>(v); }

bool moowl(CharacterBuilder&, Creature& c, std::string&)
{
    c = {"moowl", "Moowl", "A large owl that circles and swoops at the player.", owlFlight(8)};
    turnAll(c.steps, 180);   // (class 0x42 faces +z, the other way from the skeletons)
    return true;
}

// Mofish (class 0x41): a whole model a frame; six of the swim, six of the leap
bool mofish(CharacterBuilder&, Creature& c, std::string&)
{
    c = {"mofish", "Mofish", "A biting fish that leaps out of the water.", {}};
    for (const uint32_t model : {0x125Cu, 0x1261u, 0x1266u, 0x126Bu, 0x1270u, 0x1275u, 0x127Au, 0x129Cu, 0x12A0u, 0x12A4u, 0x12A8u, 0x12ACu})
        c.steps.push_back({{model, {}}});
    turnAll(c.steps, 120);   // (it swims along +z: seen from its side, its head a little to us)
    return true;
}

// The Tower (class 0x45): the middle head and neck, and one of the four smaller ones, each in its idle motion
constexpr int kMiddleIdle = 92, kOuterIdle = 122;

bool tower(CharacterBuilder& builder, Creature& c, std::string& err)
{
    c = {"tower", "The Tower", "The boss of Chapter 3: its middle head, which commands the others.", {}};
    return posedBody(builder, "boss3l", kMiddleIdle, 8, c.steps, err);
}

bool towerSmall(CharacterBuilder& builder, Creature& c, std::string& err)
{
    c = {"tower_small", "The Tower (small)", "One of the four smaller heads of the Tower.", {}};
    return posedBody(builder, "boss3", kOuterIdle, 8, c.steps, err);
}

// Keith (class 0x31, body type 30: zskamere): Chapter 4's tailed crawler, crawling on the floor
// (500 and 501 are the same body hanging from the ceiling)
constexpr int kKeithMoves = 502;

bool keith(CharacterBuilder& builder, Creature& c, std::string& err)
{
    c = {"keith", "Keith", "A tailed, scaly crawler of the underground.", {}};
    if (!posedBody(builder, "zskamere", kKeithMoves, 8, c.steps, err)) return false;
    if (!addKeithWaist(builder, c.steps)) return err = "Keith has no hips", false;
    turnAll(c.steps, -60);
    return true;
}

} // namespace

void croak(std::vector<Pose>& steps)
{
    constexpr uint32_t kOpen[] = {0, 7, 14, 21, 26, 21, 14, 7};
    for (size_t i = 0; i < steps.size(); ++i)
        for (Piece& p : steps[i])
            if (p.model == kFrogHead) p.model += kOpen[i % std::size(kOpen)];
}

void greenWorm(std::vector<Pose>& steps)
{
    for (Pose& pose : steps)
        for (Piece& p : pose) p.model += 1;
}

std::vector<Pose> owlFlight(int count)
{
    constexpr uint32_t kBody = 0xCA2, kBeats = 0xCA4, kHead = 0xCDB, kTail = 0xCD4;
    std::vector<Pose> out;
    for (int i = 0; i < count; ++i) {
        const int beat = i * 30 / count, wings = int(0x1800 * std::cos(2 * 3.14159265358979323846 * i / count));
        const int nod = beat > 14 ? 30 - beat : beat;
        Pose pose;
        auto put = [&](const Turtle& t, uint32_t model) { pose.push_back({model, t.a}); };
        const Turtle body = Turtle{}.turn(2, 0x4007).turn(1, 0xDEC8).turn(0, 0x3FF9);
        put(body, kBody);
        put(body, kBeats + uint32_t(beat));
        put(body.move(bits(0xBF13FE5C), bits(0xBED74BC6), bits(0x3B6BEDFA)).turn(2, 0x8863).turn(1, 0xFFC0).turn(0, 0xFFF2),
            kHead + uint32_t(nod));
        const Turtle tail = body.move(bits(0x3FE89D49), 0, 0);
        put(tail, kTail);
        put(tail.move(bits(0x3DB7B4A2), bits(0x3EDF212D), bits(0xBC449BA5)).turn(1, 0xC041).turn(0, 0xD494), 0xCD7);
        put(tail.move(bits(0x3DBDD97F), bits(0x3EDF8A09), bits(0xBC449BA5)).turn(1, 0xC041).turn(0, 0x4EE0), 0xCD5);
        const auto wing = [&](float x, uint32_t arm, uint32_t hand, uint32_t feathers) {
            Turtle t = Turtle{}.move(x, bits(0xBDAB367A), bits(0xBBD4FDF3)).turn(2, 0xC000).turn(1, wings + 0x3C0).turn(0, 0xC000);
            put(t, arm);
            t = t.move(bits(0x3F2A4A8C), 0, 0).turn(2, 0xDB13);
            put(t, hand);
            put(t.move(bits(0x3F2E5604), 0, 0), feathers + uint32_t(i % 15));
        };
        wing(bits(0x3EAA0902), 0xCD9, 0xCA1, 0xCEB);
        wing(bits(0xBEAA0902), 0xCD8, 0xCA0, 0xCFB);
        out.push_back(std::move(pose));
    }
    return out;
}

bool writeGalleryCreatures(CharacterBuilder& builder, const std::filesystem::path& dir, std::string& ini, std::string& err)
{
    for (const auto make : {bouere, murrer, murrerGreen, moowl, mofish, keith, tower, towerSmall}) {
        Creature c;
        if (!make(builder, c, err) || !writeCreature(builder, c, dir, ini, err)) return false;
    }
    return true;
}

} // namespace hotd::hotd2

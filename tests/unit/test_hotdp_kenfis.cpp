// The prototype add-on's Kenfis (user 12-28: "for the kenfis make the wing a option, and the triangle red eye"): the wings and
// the red eyes each on their own, over any version of the dog: the final game's chest / head again, or the prototype's
#include "check.h"

#include "addon/hotdp/models.h"

#include <map>
#include <string>

TEST(hotdp, kenfis_wings_and_eyes_are_their_own)
{
    std::map<std::string, std::map<uint16_t, uint16_t>> by;
    for (const hotd::hotdp::ModelSwap& m : hotd::hotdp::modelSwaps()) by[m.member][m.id] = m.proto;
    const auto &wings = by["kenfis-wings"], &none = by["kenfis-no-wings"], &eyes = by["kenfis-eyes"], &blind = by["kenfis-no-eyes"];
    CHECK_EQ(wings.size(), size_t(15));   // three dogs' chests, whole and four wounds
    CHECK_EQ(eyes.size(), size_t(12));    // their heads, whole and three
    CHECK(none.size() == wings.size() && blind.size() == eyes.size());
    for (const auto& [id, proto] : wings) CHECK(proto == 0 && none.count(id) && none.at(id) == by["kenfis-prototype"][id]);
    for (const auto& [id, proto] : blind) CHECK(proto == 0 && eyes.count(id) && eyes.at(id) == by["kenfis-prototype"][id]);
    for (const auto& [id, proto] : eyes) CHECK(!wings.count(id) && proto != 0);
}

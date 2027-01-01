// HOTD2 add-on: HOTD2's Murrer on HOTD1's (addon/hotd2/murrer_part.h): every part has one, none twice.
#include "check.h"

#include "addon/hotd2/murrer_part.h"

#include <set>

using namespace hotd;

TEST(h2creatures, every_murrer_part_has_hotd2s)
{
    std::set<uint32_t> ids, models;
    for (const hotd2::MurrerPart& p : hotd2::murrerParts()) {
        ids.insert(p.id), models.insert(p.model);
        CHECK_MSG(p.torn == (p.id == 0x446), "only the shot head is torn");
        CHECK_MSG(p.model % 2 == 0 || p.torn, "the light brown one");
    }
    // the body's nine parts (body 6: six rings behind the neck, the neck, two jaws) and the model of the shot head
    for (uint32_t id = 0x434; id <= 0x444; id += 2) CHECK_MSG(ids.count(id), "part " + std::to_string(id));
    CHECK(ids.count(0x446));
    CHECK_EQ(ids.size(), size_t(10));
    CHECK_EQ(models.size(), size_t(10));
}

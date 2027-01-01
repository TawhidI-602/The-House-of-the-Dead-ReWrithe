// blood marks (game/blood_marks.h, render/blood_mark_color.h): the boss Magician's eye scar in Rainbow Blood
#include "check.h"

#include "game/blood_marks.h"
#include "game/cosmods.h"
#include "render/blood_mark_color.h"

#include <cmath>

using namespace hotd;
using namespace hotd::game;

TEST(blood_marks, table_is_the_magicians_head_only)
{
    CHECK_EQ(bloodMarkEntry(0x1C21), 924);
    for (uint32_t m = 0x1C8E; m <= 0x1C9F; ++m) CHECK_EQ(bloodMarkEntry(m), 924);
    for (uint32_t m : {0x1C20u, 0x1C22u, 0x1C23u, 0x1C24u, 0x1C66u, 0x1C6Cu, 0x1C8Du, 0x1CA0u, 781u})
        CHECK_EQ(bloodMarkEntry(m), -1);
}

TEST(blood_marks, follows_the_mods_settings)
{
    const uint32_t body = 0x00512340;
    rainbowBloodConfigure(false, {});
    CHECK(bloodMarkHue(76, body) < 0);
    rainbowBloodConfigure(true, {{"creature", "Off"}});
    CHECK(bloodMarkHue(76, body) < 0);
    rainbowBloodConfigure(true, {});
    const float cycle = bloodMarkHue(76, body);
    CHECK(cycle >= 2.0f && cycle < 3.0f);
    CHECK(bloodMarkHue(0, body) < 0);    // (no mark on any other type)
    CHECK(bloodMarkHue(64, body) < 0);
    rainbowBloodConfigure(true, {{"creature", "Own Color Each"}});
    const float own = bloodMarkHue(76, body);
    CHECK(own >= 0.08f && own <= 0.92f);
    CHECK(bloodMarkHue(76, 0) >= 0.08f && bloodMarkHue(76, 0) <= 0.92f);
    rainbowBloodConfigure(false, {});
}

TEST(blood_marks, color_is_the_renderers_hue)
{
    float c[3] = {};
    CHECK(!bloodMarkColor(-1.0f, 1, 0.3f, nullptr, c));
    CHECK(!bloodMarkColor(2.0f, 0, 0.3f, nullptr, c));
    CHECK(!bloodMarkColor(2.0f, 3, 0.3f, nullptr, c));   // (the custom Blood Color: not the rainbow)
    CHECK(bloodMarkColor(2.0f, 1, 0.0f, nullptr, c));    // hue 0: red
    CHECK(c[0] == 1.0f && c[1] == 0.0f && c[2] == 0.0f);
    CHECK(bloodMarkColor(2.0f, 1, 1.0f / 3.0f, nullptr, c));   // green
    CHECK(c[1] > 0.99f && c[0] < 0.01f && c[2] < 0.01f);
    float d[3];
    CHECK(bloodMarkColor(0.5f, 1, 0.1f, nullptr, c));    // one color for life: the phase leaves it
    CHECK(bloodMarkColor(0.5f, 1, 0.7f, nullptr, d));
    CHECK(c[0] == d[0] && c[1] == d[1] && c[2] == d[2]);
    CHECK(bloodMarkColor(2.25f, 2, 0.0f, nullptr, c));   // Together: the offset left out
    CHECK(c[0] == 1.0f && c[1] == 0.0f && c[2] == 0.0f);
    float table[90][3] = {};
    table[45][0] = 0.2f, table[46][0] = 0.4f;
    CHECK(bloodMarkColor(2.0f, 1, 45.5f / 90.0f, table, c));
    CHECK(std::fabs(c[0] - 0.3f) < 1e-4f);
}

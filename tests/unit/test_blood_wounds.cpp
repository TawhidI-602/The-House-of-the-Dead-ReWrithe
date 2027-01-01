// bloodwounds (game/blood_wounds.h): when the wounds take the Blood Color. Never picked: as it always was, with Custom
// alone; picked: for every color; the saved setting reads back; the PC models and Red are left alone
#include "check.h"

#include "game/blood_entry.h"
#include "game/blood_wounds.h"
#include "game/charmaker.h"

using namespace hotd;
namespace bw = hotd::game::bloodwounds;

TEST(bloodwounds, never_picked_is_as_before)
{
    game::LaunchConfig c;
    CHECK(c.bloodWounds == -1);
    for (int b = 0; b <= 5; ++b) {
        c.blood = b;
        CHECK(bw::on(c) == (b == 5));
        CHECK(!bw::asCustom(c));
    }
}

TEST(bloodwounds, picked)
{
    game::LaunchConfig c;
    c.models = 0;
    for (int b = 0; b <= 5; ++b) {
        c.blood = b, c.bloodWounds = 1;
        CHECK(bw::on(c));
        CHECK(bw::asCustom(c) == (b >= 1 && b <= 4));   // red needs nothing, Custom is one already
        c.bloodWounds = 0;
        CHECK(!bw::on(c));
        CHECK(!bw::asCustom(c));
    }
    c.blood = 2, c.bloodWounds = 1, c.models = 1;   // the 1998 PC's models: their own recolored textures
    CHECK(!bw::asCustom(c));
}

TEST(bloodwounds, entry_on_the_plain_rows)
{
    CHECK(game::customBloodEntry(0x1E8A13) == (0x8000 | 2 << 10 | 16 << 5 | 2));   // (rows 3, 17 and 2)
    CHECK(game::customBloodEntry(game::charmaker::bloodPreset(1)) == 0xB340);      // the arcade's green, blue and purple
    CHECK(game::customBloodEntry(game::charmaker::bloodPreset(2)) == 0xFC12);
    CHECK(game::customBloodEntry(game::charmaker::bloodPreset(3)) == 0xE01C);
    CHECK(game::customBloodEntry(0xFF0000) == 0x801F);                             // the arcade's red
    CHECK(game::customBloodEntry(0xFFFFFF) == 0xFFFF);
    for (int v = 0; v < 256; ++v)
        if (const int r = game::customBloodEntry(v) >> 10 & 31; r != 31) CHECK(r % 2 == 0 && r <= v >> 3 && r + 1 >= v >> 3);
}

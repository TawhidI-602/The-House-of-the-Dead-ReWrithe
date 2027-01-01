// The Gallery's blood color is what bleeds in play (game/gallery.h galleryBloodColor): a pack's creature blood included
#include "check.h"

#include "assets/pc_loader.h"
#include "game/gallery.h"

using namespace hotd;

TEST(gallery_blood, follows_the_games_blood_code)
{
    game::GalleryBlood gb;
    game::galleryBloodColor(gb, 0);
    CHECK_EQ(gb.color, 0);   // Options' Red
    game::galleryBloodColor(gb, PcConfig::kBloodCustom | 0x00FF00);   // a pack's creature blood (HOTD2 Default)
    CHECK_EQ(gb.color, 5);
    CHECK_EQ(gb.rgb, 0x00FF00);
    game::galleryBloodColor(gb, 3);
    CHECK_EQ(gb.color, 3);
}

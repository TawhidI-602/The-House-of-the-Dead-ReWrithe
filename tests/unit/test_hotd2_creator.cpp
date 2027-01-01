// HOTD2 add-on: the Character Creator's tags (creator_classes.h, creatorTags), on made-up pictures
#include "check.h"

#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/creator_classes.h"
#include "addon/hotd2/md5.h"

#include <string>
#include <vector>

using namespace hotd::hotd2;

namespace {

Image flat(int w, int h, uint8_t r, uint8_t g, uint8_t b)
{
    Image im;
    im.w = w, im.h = h;
    for (int i = 0; i < w * h; ++i) im.rgba.insert(im.rgba.end(), {r, g, b, 255});
    return im;
}

// a picture one tenth painted blood, the rest grey cloth
Image bloody()
{
    Image im = flat(10, 10, 90, 90, 100);
    for (int x = 0; x < 10; ++x) im.rgba[size_t(4 * x)] = 180, im.rgba[size_t(4 * x + 1)] = 10, im.rgba[size_t(4 * x + 2)] = 10;
    return im;
}

} // namespace

TEST(hotd2, creator_a_picture_is_named_by_its_colors_and_size)
{
    const std::string abc = "abc";
    CHECK(md5Hex({abc.begin(), abc.end()}) == "900150983cd24fb0d6963f7d28e17f72");
    CHECK(md5Hex({}) == "d41d8cd98f00b204e9800998ecf8427e");
    Image a = flat(4, 2, 1, 2, 3), b = a;
    b.rgba[3] = 200;   // (the alpha is no part of the name)
    CHECK(pictureKey(a) == pictureKey(b));
    CHECK(pictureKey(a) != pictureKey(flat(2, 4, 1, 2, 3)));
}

TEST(hotd2, creator_classes_by_a_pictures_name)
{
    const Image im = flat(8, 8, 120, 90, 70);
    CHECK(creatorClass("5087----", im, false).tag == "skin");
    CHECK(creatorClass("b629----", im, false).tag == "skin");   // (the last of its list)
    CHECK(creatorClass("bfd2----", im, false).tag == "keep");
    CHECK(creatorClass("ffff----", im, false).tag == "cloth");
    CHECK(creatorClass("ffff----", im, true).tag == "keep");
}

TEST(hotd2, creator_painted_blood_is_the_bloods)
{
    const CreatorClass c = creatorClass("ffff----", bloody(), false);
    CHECK(c.tag == "texels");
    if (!CHECK(c.texels.size() == 100)) return;
    CHECK(int(c.texels[0]) == 3);
    CHECK(int(c.texels[55]) == 0);
}

TEST(hotd2, creator_tags_and_texel_classes)
{
    CharacterModel m;
    m.images.push_back({"cloth", bloody()});
    for (int i = 0; i < 2; ++i) {
        CharMaterial mat;
        mat.extras = ",\"extras\":{\"hotd2_alpha\":1}";
        mat.image = 0;
        m.materials.push_back(mat);
    }
    Triangle t{};
    t.joint[0] = t.joint[1] = t.joint[2] = 1;   // (on the chest: no head)
    m.parts = {{t}, {}};
    m.gun = {{}, {t}};
    creatorTags(m, "made_up");
    CHECK(m.materials[0].extras == ",\"extras\":{\"creator\":\"texels\",\"hotd2_alpha\":1}");
    CHECK(m.materials[1].extras == ",\"extras\":{\"creator\":\"keep\",\"hotd2_alpha\":1}");
    CHECK(int(m.images[0].picture.rgba[3]) == 253);
    CHECK(int(m.images[0].picture.rgba[4 * 55 + 3]) == 255);
}

TEST(hotd2, creator_a_mouth_is_not_painted_blood)
{
    // user 12-27: Lance's gums turned the Creature Blood color. A picture red all over, named as a face with wounds
    // (only its mouth is his own) and as one without (every red texel is his own)
    const Image red = flat(10, 10, 200, 20, 20);
    const CreatorClass wounds = creatorClass("e12e----", red, true), none = creatorClass("0714----", red, true);
    if (!CHECK(wounds.texels.size() == 100 && none.texels.size() == 100)) return;
    int blood = 0, own = 0;
    for (size_t i = 0; i < 100; ++i) blood += none.texels[i] == 3, own += wounds.texels[i] == 2;
    CHECK_EQ(blood, 0);
    CHECK(own > 0 && own < 40);
    CHECK_EQ(int(wounds.texels[85]), 2);   // (x .55, y .85: the mouth)
    CHECK_EQ(int(wounds.texels[5]), 3);    // (the forehead: a wound)
}

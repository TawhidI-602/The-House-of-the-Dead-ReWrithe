// HOTD2 add-on: the recap Magician's eye scar (scar_mark.h)
#include "check.h"

#include "addon/hotd2/scar_mark.h"

#include <string>

using namespace hotd::hotd2;

TEST(hotd2, the_recap_magicians_scar_picture_is_marked)
{
    CharacterModel m;
    for (const char* name : {"boss4_hod1_6_tint", "boss4_hod1_8_tint_blend", "boss4_hod1_18_tint"}) {
        CharMaterial mat;
        mat.extras = ",\"extras\":{\"hotd2_blend\":\"blend\"},\"alphaMode\":\"BLEND\"";
        mat.image = int(m.images.size());
        m.images.push_back({name, {}});
        m.materials.push_back(mat);
    }
    markRecapScar(m);
    CHECK(m.materials[1].extras == ",\"extras\":{\"hotd2_blend\":\"blend\",\"blood\":\"mark\"},\"alphaMode\":\"BLEND\"");
    CHECK(m.materials[0].extras.find("mark") == std::string::npos);
    CHECK(m.materials[2].extras.find("mark") == std::string::npos);
}

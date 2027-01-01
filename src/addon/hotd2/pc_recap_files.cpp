// HOTD2 add-on: the recap's files (pc_recap_files.h).
#include "addon/hotd2/pc_recap_files.h"

namespace hotd::hotd2 {

const std::vector<PcNeed>& pcRecapFiles()
{
    struct File {
        const char* name;
        uint32_t japanese, english;
    };
    static const File files[] = {
        {"pol/logan_hod1.bin", 0xc37ea784u, 0xc37ea784u},      {"tex/logan_hod1.bin", 0x1e7938f7u, 0x3f69d933u},
        {"pol/hou_hod1.bin", 0x049c3093u, 0x049c3093u},        {"tex/hou_hod1.bin", 0xae75642fu, 0xa1c28dadu},
        {"pol/curien.bin", 0x000874f7u, 0x000874f7u},          {"tex/curien.bin", 0xd361224cu, 0xfecc8211u},
        {"pol/samson.bin", 0x7f52c898u, 0x7f52c898u},          {"tex/samson.bin", 0xb8b7b783u, 0x01eb19a1u},
        {"pol/boss2_hod1.bin", 0x662aead4u, 0x662aead4u},      {"tex/boss2_hod1.bin", 0xfbc39860u, 0xcf65414cu},
        {"pol/boss2_hane_hod1.bin", 0x8adee7aeu, 0x8adee7aeu}, {"tex/boss2_hane_hod1.bin", 0xbfee2d7fu, 0x1153f66bu},
        {"pol/boss3_hod1.bin", 0x39943c2cu, 0x39943c2cu},      {"tex/boss3_hod1.bin", 0x5947bb71u, 0xe3f260d3u},
        {"pol/boss4_hod1.bin", 0x45034c74u, 0x45034c74u},      {"tex/boss4_hod1.bin", 0xfce0e730u, 0x09db2a72u},
        {"mot/hod1.bin", 0x44af7c10u, 0x7e98edf3u},            {"mot/people.bin", 0xa3d2152bu, 0xe812f2ffu},
        // the scene's bats:
        {"pol/zabat.bin", 0xebc93198u, 0xebc93198u},
        {"tex/zabat.bin", 0xcc69fe3cu, 0xd6ff9edeu},
        {"mot/bat.bin", 0xa3c1da62u, 0xb088938bu},
        // the scene: its events, cameras and music, scenery, skies, Goldman and the motions of the Magician and him
        {"evt/adv2evtbl.bin", 0x87ad0b7du, 0x87ad0b7du},
        {"cam/cp_demo2.bin", 0xbe6871beu, 0xbe6871beu},
        {"sound/bgm/HOD1_ADV.wav", 0x16de09ddu, 0x16de09ddu},
        {"pol/st_adver01.bin", 0x7087ff52u, 0x2911b6fcu},
        {"tex/st_adver01.bin", 0x6d23e0d6u, 0x4fd12ceeu},
        {"pol/st_adver02.bin", 0x347066c7u, 0x9d14e2c0u},
        {"tex/st_adver02.bin", 0x92912ebfu, 0x0a77f6ddu},
        {"pol/st_adver03.bin", 0x606f7a87u, 0xb95e8fa7u},
        {"tex/st_adver03.bin", 0x0dad1a70u, 0x887af86du},
        {"pol/st_adver04.bin", 0x308b1991u, 0xd6bfdf68u},
        {"tex/st_adver04.bin", 0xebc4f88bu, 0x138eb373u},
        {"pol/st1_1.bin", 0x4db42c41u, 0x9a94062bu},
        {"tex/st1_1.bin", 0x0c3b6269u, 0x235b4e73u},
        {"pol/etc_1.bin", 0xda35c451u, 0xda35c451u},
        {"tex/etc_1.bin", 0x680a74d2u, 0x293aafd0u},
        {"pol/player_gold.bin", 0x27d2c65fu, 0x27d2c65fu},
        {"tex/player_gold.bin", 0x28d4a474u, 0x1c987768u},
        {"mot/gold.bin", 0x9db4cefbu, 0xbdc521d7u},
        {"mot/boss5.bin", 0xc2ce0a39u, 0xf1ecfb74u},
        {"mot/player.bin", 0x574b41fau, 0xa685aa1au},
        {"mot/playerend.bin", 0x9f68b311u, 0x37c9a468u},
    };
    static const std::vector<PcNeed> needs = [] {
        std::vector<PcNeed> out;
        for (const File& f : files) out.push_back({f.name, f.japanese, 0, 0, {{f.name, f.english, 0}}});
        return out;
    }();
    return needs;
}

} // namespace hotd::hotd2

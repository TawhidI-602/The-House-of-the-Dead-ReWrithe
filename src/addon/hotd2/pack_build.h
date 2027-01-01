// HOTD2 add-on: the whole pack in one run: every member the player's dump can give, pack.ini with exactly those, the
// dump's fingerprint. Built beside the old pack and swapped in only when all of it is well; cancelled or failed, the old
// pack stays. No game code is used.
#pragma once

#include "addon/hotd2/import.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotd2 {

inline constexpr const char* kPackFolder = "hotd2-in-hotd1";
inline constexpr int kImporterVersion = 6;   // (6: Strength tears as Bob does, 12-30; 5: painted hairlines and Samson's beard take the hair color, 12-29; 4: the car's shadow and open door, 12-29; 2: play test 12-28: the songs' start, the little creatures, Goldman and Amy; 3: the creatures' own waiting motions, Lance in the tank, the zombie Goldman a man)
// free space asked for: the new pack (about 980 MB, mostly the music) beside the old one, with room to spare
inline constexpr uint64_t kPackSpaceNeeded = 1200ull * 1024 * 1024;

struct PackItem {
    std::string member, category;   // category: the pack's folder for it
    bool built = false;
    std::string why;                // not built: one plain sentence
    std::vector<std::string> notes; // built, but not all of it
    double seconds = 0;
};
struct PackResult {
    std::vector<PackItem> items;
    std::string dir;                // the finished pack
};

// The members by what they give the player (the setup's "What you get" rows are made of these).
enum class PackRow { Models, Hud, Sounds, Music, Recap };
struct PackPart {
    const char* member;
    PackRow row;
    bool onCart;       // false: only the PC version has it (built when the player gives one)
    bool needsHotd1;   // fitted to HOTD1's arcade models
};
std::vector<PackPart> packParts();

// `keepForeignIn` (UTF-8): where a pack of this name that the importer did not make is moved before the new one takes
// its place (nothing of it is deleted). Empty: such a pack stops the build.
// `packsDir`: the player's mods\packs (UTF-8). `progress`: done of total members, "member: step"; false cancels.
// `pc`: the player's HOTD2 PC version when given and checked (it only adds its exclusives; without it the pack is the
// same byte for byte as before there was one).
// `hotd1`: the player's HOTD1; without it the members fitted to HOTD1's models are left out. `freeBytes`: what the disk
// has free when not 0 (the test tool; else it is asked).
BuildResult buildPack(const Cart& cart, const std::string& packsDir, Hotd1Data* hotd1, const Progress& progress,
                      PackResult& result, std::string& err, uint64_t freeBytes = 0, const std::string& keepForeignIn = {},
                      const PcSource* pc = nullptr);
// set, program CRC and every data chip's CRC (all verified when the cart is ready)
std::string dumpFingerprint(const Cart& cart);

} // namespace hotd::hotd2

// Survival Mode's per-type looks: see survival_looks.h
#include "game/survival_looks.h"

#include <cstring>
#include <vector>

namespace hotd::game {

namespace {
// where the story draws the variants the Gallery has no look for (HOTD_TRACE_TYPE_ROWS over the chapters: the area and
// the rows each was drawn in the longest, or the only ones)
struct TypeLook {
    int type;
    GalleryLook look;
};
const TypeLook kVariants[] = {
    {45, {7, "5:39 7:81 9:28 11:28 13:60 19:118"}}, {51, {6, "5:39 7:81 9:28 11:28"}},
    {58, {6, "7:81 9:28 11:28"}},                   {61, {8, "5:39 7:81 9:50 11:6 13:60 29:87"}},
    {62, {8, "5:39 7:81 9:50 11:6 13:60 29:87"}},   {63, {8, "5:39 7:81 9:73 11:0 13:60 29:87"}},
    {65, {8, "5:39 7:81 9:73 11:0 13:60"}},         {71, {9, "5:39 7:81 9:73 11:0 21:107"}},
    {72, {9, "5:39 7:81 9:28 21:107"}},             {73, {10, "7:81 9:50 11:61"}},
    {77, {4, "7:81 9:28 11:0 13:26 15:5 17:12 19:104 21:111"}},
    {86, {10, "7:81 9:73 11:0"}},                   {89, {10, "5:39 7:81 9:73 11:6 29:87"}},
};
// fix141 (the roof is the Magician's room, where the story has no standard creatures): Chapter 4's story rows
struct ArenaLook {
    const char* arena;
    int type;
    GalleryLook look;
};
const ArenaLook kArena[] = {
    {"roof", 11, {4, "7:81 9:28 11:0 13:26 15:5 17:12 19:104 21:111"}},
    {"roof", 53, {4, "7:81 9:28 11:0 13:26 15:5 17:12 19:104 21:111"}},
};
std::vector<GalleryLook>& slots()
{
    static std::vector<GalleryLook> k;
    return k;
}
} // namespace

int survivalLookSlot(std::string_view arena, int type)
{
    GalleryLook look = galleryLook(type);
    for (const TypeLook& v : kVariants)
        if (v.type == type)
            look = v.look;
    for (const ArenaLook& a : kArena)
        if (a.type == type && arena == a.arena)
            look = a.look;
    if (look.area <= 0)
        return 0;
    std::vector<GalleryLook>& k = slots();
    for (size_t i = 0; i < k.size(); ++i)
        if (k[i].area == look.area && !std::strcmp(k[i].rows ? k[i].rows : "", look.rows ? look.rows : ""))
            return int(i) + 1;
    k.push_back(look);
    return int(k.size());
}

GalleryLook survivalSlotLook(int slot) { return slot >= 1 && slot <= int(slots().size()) ? slots()[size_t(slot - 1)] : GalleryLook{}; }

} // namespace hotd::game

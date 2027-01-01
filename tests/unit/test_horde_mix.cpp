// Horde's choice of the next creature (game/horde_mix.h): no kind again while the others wait, one big one at a time
#include "check.h"

#include "game/horde_mix.h"

#include <set>

using namespace hotd::game;

namespace {

std::vector<MixKind> kinds(int n, int16_t life = 100)
{
    std::vector<MixKind> k;
    for (int i = 0; i < n; ++i) k.push_back({int16_t(10 + i), 0, life, 1.0f});
    return k;
}

} // namespace

TEST(hordemix, no_kind_comes_again_while_half_the_others_wait)
{
    HordeMix mix;
    uint32_t seed = 7;
    const auto random = [&] { return (seed = seed * 1103515245u + 12345u) >> 8; };
    const auto k = kinds(10);
    std::vector<int> came;
    for (int i = 0; i < 500; ++i) {
        const int at = mix.pick(k, {}, random);
        came.push_back(k[size_t(at)].type);
        mix.saw(came.back());
    }
    int nearest = 1000;
    for (size_t i = 0; i < came.size(); ++i)
        for (size_t j = i + 1; j < came.size(); ++j)
            if (came[i] == came[j]) {
                nearest = std::min(nearest, int(j - i));
                break;
            }
    CHECK(nearest >= 5);
    CHECK(std::set<int>(came.begin(), came.begin() + 20).size() >= 9);
}

TEST(hordemix, one_big_creature_at_a_time)
{
    HordeMix mix;
    auto k = kinds(3);
    k[1].life = HordeMix::kBig;
    for (uint32_t r = 0; r < 12; ++r) CHECK(mix.pick(k, {11}, [&] { return r; }) != 1);
    bool came = false;
    for (uint32_t r = 0; r < 12; ++r) came = came || mix.pick(k, {}, [&] { return r; }) == 1;
    CHECK(came);
}

TEST(hordemix, a_lone_kind_still_comes)
{
    HordeMix mix;
    mix.saw(10);
    CHECK_EQ(mix.pick(kinds(1, HordeMix::kBig), {10}, [] { return 3u; }), 0);
    CHECK_EQ(mix.pick({}, {}, [] { return 3u; }), -1);
}

// The Character Creator's Hurt Sound (user 2026-12-25): every choice x body -> the cues, preview = play
#include "check.h"

#include "game/charmaker.h"
#include "game/hurt_sound.h"
#include "port/hurt_set.h"

#include <set>

namespace cm = hotd::game::charmaker;
namespace hs = hotd::port::hurt;
namespace snd = hotd::game::hurtsound;

TEST(hurt_sound, every_choice_and_body_is_a_hurt_or_death_cry_preview_as_play)
{
    // lost-life cries (hud_player_notice_show), civilians' deaths (0xC6850 / 0xC6868), the Magician's hit cry
    const std::set<uint32_t> rogan = {0xA01455, 0xA01456}, g = {0xA01458, 0xA01459};
    const std::set<uint32_t> man = {0xA0133D, 0xA01335, 0xA0132C}, woman = {0xA0F3FB, 0xA0F3FC};   // (user 2026-12-28: no words, not long)
    constexpr uint32_t zA = 0xA01321, zB = 0xA01313;
    for (const cm::Body& b : cm::bodies())
        for (int k = 0; k < cm::kHurts; ++k) {
            cm::Preset p;
            p.body = b.type, p.hurt = k;
            const int e = k == cm::kHurtAuto ? cm::hurtAuto(b.type) : k;
            const bool gBody = b.type == 13 || b.type == 15;
            const std::set<uint32_t> want = e == cm::kHurtZombieA ? std::set<uint32_t>{zA} : e == cm::kHurtZombieB ? std::set<uint32_t>{zB}
                : e == cm::kHurtMan ? man : e == cm::kHurtWoman ? woman : e == cm::kHurtG || (e == cm::kHurtSeat && gBody) ? g : rogan;
            const uint32_t h = snd::seatHurt(p, zA, zB);
            std::set<uint32_t> heard, played;
            for (int n = 0; n < 6; ++n) heard.insert(snd::preview(p, n, zA, zB));
            for (uint32_t cue = 0xA01455; cue <= 0xA01457; ++cue)   // play: every cry the game asks seat 1 (or G's seat 2) for
                played.insert(h == hs::kOwn ? hs::own(gBody ? cue + 3 : cue) : hs::cry(h, cue - 0xA01455));
            CHECK(heard == want);
            CHECK(played == want);
        }
    cm::Preset m;   // the Magician: his cry when hit (0xA01466 is a stop command: silent)
    m.special = cm::kMagician;
    CHECK_EQ(snd::preview(m, 0, zA, zB), 0xA0145Cu);
    CHECK_EQ(snd::seatHurt(m, zA, zB), 0xA0145Cu);
}

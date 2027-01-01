// proof 2026-12-17, #120: the music is silent (on the arcade board too) when Music is off or its volume is 0. The board's
// song cues are dropped by Audio::cue while Audio::musicMuted() (tests with the arcade ROM: the module run
// "--no-music" / HOTD_TRACE_SOUND, see the proof notes); here the rule itself.
#include "check.h"

#include "game/audio.h"

using namespace hotd;

TEST(fixes, music_muted_rule)
{
    game::Audio a;
    CHECK(!a.musicMuted());                 // the defaults: Music on, volume 0.6
    a.setMusicOn(false);
    CHECK(a.musicMuted());                  // Music: Off
    a.setMusicOn(true);
    CHECK(!a.musicMuted());
    a.setVolume(0.8f, 0.0f);
    CHECK(a.musicMuted());                  // Music Volume 0
    a.setVolume(0.8f, 0.05f);
    CHECK(!a.musicMuted());                 // a small volume is still music
    a.setVolume(0.0f, 0.6f);
    CHECK(!a.musicMuted());                 // Sound Effects Volume 0 mutes only the effects
    a.setMusicOn(false);
    a.setVolume(0.8f, 0.6f);
    CHECK(a.musicMuted());                  // off stays off at any volume
}

TEST(fixes, music_start_needs_the_cue_table)
{
    // with no sound files loaded no code is a song start (nothing to drop, nothing to crash)
    game::Audio a;
    CHECK(!a.isMusicStart(0xA01000u));
    CHECK(!a.isMusicStart(0xA00002u));
}

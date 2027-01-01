// Survival Mode (ours, user 2026-11-03; docs/survival.md): endless rounds of creatures in an arena taken from a stage, the
// game's cut creatures brought back among them; played like the old Call of Duty Zombies (survival2, the user's
// 2026-11-03 brief: it was too easy): rounds that keep getting harder, points for hits and kills spent between the rounds
// (the SMG, ammo, a life, two perks), reloads by hand, few lives.
//
// Layered on the arcade logic like Boss Mode (game/bossmode.h): a normal game of the arena's chapter starts at the
// arena's event; the lead-in (the script up to the arena: the camera's walk, doors, the room's set-up) runs at once,
// undrawn and silent, while every creature the spawn opcodes make is captured instead of let loose (its place, facing
// and kind become the arena's spawn points; the task is unlinked before it first runs). At the arena's wait (the n-th
// WAIT_ENNUM / WAIT_ENALV after captures: the camera holds there in the original too, enemies coming at it) the event
// script is frozen; from then on Survival Mode's own director runs in the event task's slot each frame (so its spawns are
// made where the script's are: in the game's task group, by the same fields as ENTB3), and the game's own logic does
// the rest: the creatures walk to the attack places, attack, take hits and die as everywhere else. The rounds: a
// count, a cap of creatures at once, a spawn interval, hit points, a share of runners and a mix that rise with the
// round; every 5th round a special one; a break between rounds (the shop: signs shot to buy). The game ends when every
// player is out (no continue, as Boss Mode); its points and round go into the Survival table (game/survival_scores.h).
//
// Normal play is unchanged: every Survival hook in the logic (Game::evt_spawned, Game::survivalRounds,
// Game::survivalScoring, the runtime's event task case, the input's gun, the creature limits) does nothing while
// Survival Mode is off.
#pragma once

#include "game/engage.h"
#include "game/survival_scores.h"   // the Survival table

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace hotd::test { struct Access; }   // (tests/unit: hotd_unit's look at the private parts)

namespace hotd::game {

class Runtime;

// the sound files Survival Mode plays (data/survival/<name>.wav; until they are there: stand-ins from the PC's own sounds)
inline constexpr const char* kSurvivalSfx[] = {"smg_fire", "smg_reload", "wave_start", "wave_clear"};
std::string survivalSoundDir();   // the data/survival folder (the first data folder that has one)
// a testing variable HOTD_SURVIVAL_<name>
const char* survivalEnv(const char* name);

// an arena: a place in a stage where the camera holds and creatures can come from several sides
struct SurvivalArena {
    const char* key;        // command-line word
    const char* name;       // shown
    int chapter;            // 0-based
    int event;              // the event the game starts at (its section 1, as a chapter start)
    int waitSkip;           // the arena is the (waitSkip + 1)-th creature wait of the lead-in
    std::vector<int> types; // the normal rounds' types, weakest first (the public arenas: survival_walkers.h; a custom one: its own)
    // arenas (2026-11-05): the room's entrances (world x, floor y, z): doors, corridors, stairs, the far end, each on the
    // room's floor with a clear walk to the camera (checked against the stage's walls: docs/survival.md "Arenas"); the
    // creatures come from these. Empty: the places the lead-in captured (the old rule)
    std::vector<std::array<float, 3>> doors;
    // old keys still taken by --survival (the arenas replaced: bedroom, furnace)
    std::vector<const char*> aliases;
    // survmaps (user 2026-11-09, the platform and the Magician's roof): the arena is the (waitSkip + 1)-th creature
    // wait after the lead-in captured a creature of this kind (the stop where the story's own creatures of that kind
    // come: Chapter 3's hanging zombies, kind 7; the Magician, kind 20); -1: the old rule (a wait with captured
    // standard creatures)
    int takeKind = -1;
    // the creatures of this kind captured just before the arena's wait come again as they came in the story: each
    // such spawn is a copy of one of their records (its own entrance: kind 7 slides down its chain on the overhead rail
    // and jumps off), entryShare % of the spawns, of the types those records had (their entrance motions are those
    // types'); the rest walk in from the doors. -1: none
    int entryKind = -1;
    int entryShare = 0;
    // the game camera's stop held at this eye (x, y, z) looking at this point (all 0: the stop's own): the turn
    // toward the attackers and back as everywhere, from this view
    std::array<float, 6> view{};
    // arena2b (user 2026-12-17, the dining hall: "the player in the middle, the zombies walk from the left side of the
    // table or the right side or both"): per door (same order), a lane. The creatures walk straight lines, so a creature
    // of a lane first goes to (viaX, viaZ), kept on the floor band zLo..zHi (the aisle beside the table), and only from
    // there on straight to the player. Empty: no lanes (every other arena)
    struct Lane { float viaX, viaZ, zLo, zHi; };
    std::vector<Lane> lanes;
    // survmenu (user 2026-12-17: Survival > Chapter > map name): the name under its chapter's page (a key, translated), and
    // whether a player's arena mod (type = arena: docs/modding.md "Custom Survival arenas") made it; the built-ins come first,
    // in chapter order, the custom ones after them
    const char* shortName = "";
    bool custom = false;
    int heavy = 0;          // the walkers' tilt to the tougher ones (survivalWalkerWeight)
    int oneHitWeight = 8;   // .. and the one-hit groups' weight
};
const std::vector<SurvivalArena>& survivalArenas();
// the arenas of the arena mods that are on (each mod folder's mod.ini [arena]); replaces the earlier custom ones. Returns
// the messages of the arenas it left out (one a line)
std::string survivalSetCustomArenas(const std::vector<std::string>& modDirs);
// the arenas of a chapter page: chapter 1-4, 0 = the Custom tab; their indexes into survivalArenas(), in order
std::vector<int> survivalArenasOfChapter(int chapter);
std::vector<SurvivalArena>& survivalArenaStore();   // (survival.cpp: the table survival_custom.cpp adds the custom arenas to)
int survivalArenaParse(const std::string& v);   // a key, an old key or a number (1-based); -1 none

// a cut creature brought back (docs/survival.md "Cut creatures"): its type, its look and how it moves
struct SurvivalCut {
    int type;               // BO_ type
    const char* name;
    int area;               // the texture area its textures are in (gallery_cut.cpp), drawn with that area's set
    int donor;              // 0: its own motion list (the ROM has one); else the type whose motion list it borrows
    int life;               // hit points (its nearest relative's)
    int action = 0;         // its set-up (the row of its list it walks with: hordepub, Syndy 1, Cyril's axe set)
    int fights = 0;         // whose attacks it has (0: the donor's): Syndy Gilmore's, he has a hammer too (his hit reactions hold it in both hands: from them her arms went through her on the way back to her walk)
};
const std::vector<SurvivalCut>& survivalCuts();
constexpr int kLubinType = 39, kDrakeType = 37;
void survivalCutTables(Runtime& rt);   // the cut creatures' borrowed tables (survival.cpp)

class SurvivalMode {
public:
    // settings (command line / menu)
    int arena = -1;                 // index into survivalArenas(); -1 off
    uint32_t seed = 0x484F5244;     // the director's random stream ("HORD"); the same seed plays the same rounds
    int smgWave = 0;                // testing: the SMG given free from this round (0: only bought in the shop)
    bool cutCreatures = true;       // the cut creatures in the mix (only with the arcade models: the PC has no meshes)
    int maxAlive = 24;              // Survival's cap of creatures at once (the original's attack places hold 14; docs)
    bool testBuyer = false;         // testing (the self-test, the balance runs): the players buy by testBuy's rule

    enum Phase { Off, LeadIn, Break, Wave, Over };
    Phase phase = Off;
    int wave = 0;                   // the round being fought (1-based; 0 before the first)
    int special = 0;                // this round: 0 plain, 1 the runners' round, 2 the brutes' round, 3 the dogs' round
    // survdogs (user 2026-11-10: "add dog rounds to survival for every 7-8 waves"; Max Ammo "only dog rounds"): every
    // 7th or 8th round only the game's own Kenfis dogs (kind 97, Chapter 1's records), cleared: Max Ammo (docs/survival.md
    // "Dog rounds"). The next one's round is drawn from its own stream (dogRng_), so the other rounds' draws are as before
    // survplay (user 2026-12-17: "turn the dog rounds into Special Rounds"): the same every 7th or 8th round, each time one
    // small creature type, in turn: the dogs, Ebitan C (type 46, the waterway creature), the small zombies (Neopetit, types 41-43)
    static constexpr int kDogs = 3, kSlug = 6, kMonkey = 7, kBat = 8, kAxe = 9, kHarris = 10, kFalling = 11, kKinds = 7;   // (kKinds: the special rounds drawn from)
    // survival2 (user 2026-12-22): the special round's kind, 0 .. kKinds - 1, drawn from a stream of its own, never the
    // one before (`last`; -1: none yet)
    static int specialCount(int nth, int players);   // the nth special round's enemies: 10 .. 15
    static int nextKind(uint32_t& rng, int last, int kinds)
    {
        rng = rng * 1103515245u + 12345u;
        const int r = int((rng >> 16) & 0x7FFF);
        return last < 0 ? r % kinds : (last + 1 + r % (kinds - 1)) % kinds;
    }
    uint32_t kindRng_ = 0;
    int lastKind = -1;
    int dogWave = 0;                // the next dogs' round (7 or 8, then 7 or 8 after each)
    int dogRounds = 0;              // dogs' rounds begun
    int dogSpawned = 0, dogKilled = 0, dogStalled = 0;   // dogs made / killed / ended by the stall guard (testing line)
    int monkeySpawned = 0, batSpawned = 0, axeSpawned = 0;
    static constexpr int kAxePoints = 100;   // survival2: the bonus for an axe shot out of the air
    int swingSpawned = 0;   // Harris made (their records' ring)
    int grouped = 0;   // the groups' extra creatures (testing line)
    int axesShot = 0;          // survspecial: monkeys made (their records' ring)
    int refills = 0;                // Max Ammo given (a seat each)
    bool dogs() const { return special == kDogs; }
    bool slugs() const { return special == kSlug; }       // survspecial: the real slugs (kind 141)
    bool bats() const { return special == kBat; }          // survival2: the bats (kind 68)
    bool fallRound() const { return special == kFalling; }   // the falling Ebitans (kind 135, survival_fall.cpp)
    int fallSpawned = 0;
    int fallGap = 0, fallDropped = 0;   // the falling round: frames to the next being made; how many have this round
    bool axeWaits = false;   // (the axe round: no free place for a thrower this time)
    int fallRounds = 0;  // the falling rounds so far: the first one is gentler
    int fallGroup = 0;   // .. how many of the group now falling are still to be made
    static constexpr int kFallGroup = 3;   // (they fall in twos and threes, as the story's: user 2026-12-27)
    static constexpr int kFallLife = 60;   // (the story's own hit points, every round: one or two shots, user 2026-12-27)
    static constexpr uint32_t kFallEyeRec = 0x7E3F00;   // (the falling round's look point with no body: after the Murrers' records)
    bool harrisRound() const { return special == kHarris; }   // Harris and his iron ball (kind 32 kit 4)
    bool axes() const { return special == kAxe; }          // survival2: the axe throwers (kind 32, type 29)
    bool monkeys() const { return special == kMonkey; }   // survspecial: the agile monkeys (kind 70)
    bool oneHit() const { return slugs(); }               // (the shorter gap, the larger cap)
    bool specialRound() const { return special >= kDogs; }
    int toSpawn = 0;                // this round's creatures still to come
    int waveTotal = 0;              // this round's count
    int spawnTimer = 0;             // frames to the next spawn
    int breakTimer = 0;             // frames left in the break
    int leadFrames = 0;             // frames the lead-in ran
    int waitsSeen = 0;              // creature waits passed in the lead-in
    int kills = 0;                  // creatures killed (Survival's own spawns that left play)
    int spawned = 0;                // Survival's spawns in all
    int cutSpawned = 0;             // of which cut creatures
    int fastSpawned = 0;            // of which runners (the dash from the start)
    int peakAlive = 0;              // the most creatures alive at once (enemy_count)
    int peakBodies = 0;             // the most body slots taken at once (creatures and their corpses)
    int alive = 0;                  // creatures alive now
    // the HUD's LEFT: the round's creatures still to be killed (to come, and made and not yet down). Not `alive` (the
    // game's enemy_count): thrown axes and the like are counted there, and it went up again
    int left = 0;
    struct Planned { int type; bool cut; };
    std::vector<Planned> plan;      // a normal round's creatures to come, drawn at its start: the groups' extras are in LEFT
    void countLeft(const Runtime& rt);
    int score = 0;                  // the points earned by every player (at the end)
    bool smgOn = false;             // any seat holds the SMG
    bool justFinished = false;      // the game ended this frame (the host files the score)
    bool frozen = false;            // the event script is frozen (the arena is reached)
    uint64_t overFrame = 0;         // the frame the game ended
    std::string banner;             // the centre text of the moment ("ROUND 3", "1P BOUGHT THE SMG" ..), empty: none
    int bannerFrames = 0;
    // its colour (survfix2): a warning (red: a round starts, NOT ENOUGH POINTS), good news (gold: cleared, the results),
    // plain (white: the arena's name), a seat's own (what it bought)
    enum Tone { Alert, Good, Plain, Seat1, Seat2, Seat3, Seat4 };
    Tone bannerTone = Alert;

    // ---- the points and the shop (Call of Duty Zombies' rules, the game's own guns and lives) ----
    static constexpr int kHitPoints = 10;        // a frame of hits on a creature (each seat that hit it)
    static constexpr int kKillPoints = 50;       // the kill (to the game's own killer)
    static constexpr int kHeadKillPoints = 100;  // the kill with a head hit (part class 1, the game's eye / head hit)
    static constexpr int kLives = 3;             // the lives at the start (fewer when the setting is lower)
    static constexpr int kMaxLives = 5;          // bought lives up to this
    static constexpr int kBreakFrames = 480;    // the break between rounds (~8 s): the shop is open
    // the shop's items (weapons: game/weapons.h, their prices from data/weapons.ini); Smg stays item 1 (the test line)
    enum Item { Ammo, Smg, Life, Quick, BigMag, Rifle, Dual, Shotgun, Hand, kItems };
    // a sign: its name, price (weapons: weaponDefs' price), place (arcade screen units, centre 0 / 0, y up: the top of
    // its name), the weapon it sells (-1 none), the in-game model floating over it (docs/weapons.md "The shop's
    // models"), its scale and the lift that centres it in its box (a model's origin is not its middle)
    struct Sign { const char* name; int price; float x, y; int weapon; uint32_t model; float scale, lift; };
    static const Sign kSigns[kItems];
    // survfix2: a sign's stack (arcade screen units from the top of its name): the model's box above (kModelBox high,
    // its middle kModelUp over the name), the name (a cell), the price (two cells) kPriceDown under the name's top, the
    // seats that can buy it (a cell; two players or more) kSeatsDown under it, the sign's bottom kSignBottom. No part of
    // a sign overlaps another part, another sign or the HUD's corners (docs/survival.md "The shop")
    static constexpr float kSignW = 110.0f;
    static constexpr float kModelBox = 28.0f, kModelUp = 19.0f;   // (the box's bottom 5 over the name: the bob is +-3)
    static constexpr float kPriceDown = 10.0f, kSeatsDown = 28.0f, kSignBottom = 36.0f;
    struct Seat {
        int points = 0, earned = 0;            // to spend / earned in all (the score)
        int hits = 0, kills = 0, heads = 0, spent = 0;
        bool livesSet = false;
        int buys[kItems] = {};
        unsigned ownedAtClear = 0;             // the weapons held when the last round was cleared (kept: the test)
        // survrevive (user 2026-11-05, 2-4 players: "if a player loses all their lives, they come back in the next wave
        // where they get half their points back"): out until the next round (no continue; BACK NEXT ROUND), its
        // points (frozen) and weapons when it went out, the round, the magazine in the hand; back: waiting for state 5
        bool out = false, returning = false;
        int outPoints = 0, outRound = 0, outRounds = 0;
        unsigned outOwned = 0;
        uint64_t backUntil = 0;                // its "nP IS BACK" notice shows until this frame
    };
    Seat seat[4];
    int outN = 0, backN = 0;        // survrevive: seats that went out / came back this game (the summary)
    bool reviveOk = true;           // the test: each return had the start lives, half the points, the weapons held
    // (testing, HOTD_SURVIVAL_DRAIN=<seat>@<round>[+frames],..: that seat's lives to 0 that many frames (default 300)
    // into that round, as a creature's last hit would; --lives-kept leaves it out)
    struct Drain { int seat, round, frames; };
    std::vector<Drain> drains;
    static int startLives(const Runtime& rt);   // a seat's lives at its start in Survival: min(the Lives setting, kLives)
    int weaponsWave = 0;            // testing: every weapon given free from this round (0: only bought)
    bool cycleTest = false;         // testing (the self-test): each seat switches weapon every 300 frames of a round
    bool keptOk = true;             // the test: every weapon held at a round's clear was still held at the next start
    int price(int item) const;      // the sign's price (a weapon's from weaponDefs)
    bool shopOpen() const { return phase == Break && frozen && wave >= 1; }
    int signAt(float x, float y) const;         // the sign (or its model) at that aim (-1 none)
    bool canBuy(const Runtime& rt, int p, int item) const;
    bool buy(Runtime& rt, int p, int item);
    int testBuy(const Runtime& rt, int p) const;   // the test players' pick in the shop (-1 nothing)
    // the input's gun (Runtime::input_task_stand_in) for seat p, before the game and the weapons read it: the shop's
    // signs (a shot at a sign or its model buys it; the shot is not fired)
    void gunInput(Runtime& rt, int p, bool& trigger, bool onScreen, bool held, float x, float y);
    // enemy_part_hits' report (Game::survival_hits): the points
    void hits(Runtime& rt, uint32_t obj, uint32_t seats, int killer, uint32_t headSeats);
    bool immune(const Runtime& rt, uint32_t obj) const;   // an axe thrower: shots do nothing to him

    // (survfix2, the balance runs: the points every seat had earned / still had when the round was cleared)
    struct WaveStat { int wave = 0, count = 0, cut = 0, peak = 0, special = 0, earned = 0, banked = 0, hurt = 0; uint64_t start = 0, end = 0; };   // (hurt: lives lost)
    // the balance runs (survfix2): each creature's first hit, and per weapon the kills and the frames from a
    // creature's first hit to its death (the time to kill, the killer's weapon)
    struct FirstHit { uint32_t obj; uint64_t frame; };
    std::vector<FirstHit> firstHits;
    long long ttkFrames[8] = {};
    int ttkKills[8] = {};
    std::vector<WaveStat> stats;    // one per round begun (end 0: not cleared)
    struct Point { float pos[3]; int32_t ang[3]; uint32_t flags; int kind; int type; int lane = -1; };
    std::vector<Point> points;      // the arena's spawn points (the lead-in's captured creatures)
    std::vector<Point> section;     // captured in the lead-in since the last creature wait
    // survmaps: the arena's entry records (SurvivalArena::entryKind: the story's own records, ENTBE's), each's type
    // and the frame it is free again (its last copy off the chain: one copy on a chain at a time)
    struct Entry { uint32_t rec = 0; int type = 0; uint64_t freeAt = 0; };
    std::vector<Entry> entries;
    int entrySpawned = 0;           // spawns that came by an entry record
    struct Mine { uint32_t task = 0, serial = 0; uint64_t born = 0; int type = 0; bool cut = false; bool dog = false; int lane = -1; bool viaDone = false; float last[2] = {0, 0}; bool haveLast = false; float hold[2] = {0, 0}; int held = 0; float aim[2] = {0, 0}; bool lived = false, gone = false; int place = -1; };
    int sideSpawned[2] = {};        // arena2b: spawns by side of the table (left, right), in arenas with lanes
    int sideWave[2] = {};           // the same for the round under way (pickPoint: both aisles every round)
    std::map<int, int> waveTypes;   // the round under way: creatures made by type (the log line at its end)
    int laneClamps = 0;             // .. times a creature of a lane was held back on its aisle (testing)
    std::vector<Mine> mine;         // Survival's creatures made this game (task, its serial: alive while it matches)
    EngageWatch engage;             // survfix: the ones that will never attack are sent away (game/engage.h)
    int retiredN = 0;               // .. how many (not kills; the round does not wait for them)
    int testIdle = 0;               // testing (HOTD_SURVIVAL_TEST_IDLE): round 1's extra creatures, see testIdleFrame
    uint32_t idleTask_[2] = {}, idleSerial_[2] = {};
    float idleHeld_[2] = {};

    bool active() const { return phase != Off; }
    bool leadIn() const { return phase == LeadIn; }
    void begin(int arenaIndex);
    void startGame(Runtime& rt, int players);
    // the spawn opcodes' hook (Runtime::evt_spawned): in the lead-in, a creature is captured and unlinked
    void captured(Runtime& rt, uint32_t task, uint32_t rec);
    // the event task's slot (Runtime::run, evt_run): true = Survival ran instead of the script (frozen)
    bool eventFrame(Runtime& rt);
    // after each frame (Runtime::frame): the end of the game
    void tick(Runtime& rt);
    // the round's numbers (docs/survival.md "Rounds")
    static int roundCount(int round, int players);
    static float roundHealth(int round);
    // the HUD's title block (survfix2: one for 1-4 players, rounds and shop): the round (two cells high; in the break
    // the next one and its countdown; at the end REACHED ROUND n) and under it the status (one cell: the creatures
    // left; in the shop SHOOT AN ITEM TO BUY; at the end the points and kills), translated (lang keys)
    std::string titleLine() const;
    std::string statusLine() const;
    std::string summary(const Runtime& rt) const;   // one line: the result (the test and the log)
    // online (protocol 22, docs/netplay.md "Survival online"): a 64-bit digest of the mode's logic state (the rounds,
    // timers, every seat's points and buys, the creatures, the random stream; not the texts: a PC's language), hashed
    // into the desync check (NetGame::gameHash)
    uint64_t digest() const;

private:
    friend struct ::hotd::test::Access;   // (tests/unit: the director's random stream)
    uint32_t rng_ = 0;
    std::vector<Point> all_;        // every place the lead-in captured
    bool takeSeen_ = false;         // survmaps: a creature of the arena's takeKind captured since the last creature wait
    std::vector<Entry> sectionEntries_;   // .. and the entryKind records captured since then
    uint32_t stallPc_ = 0;         // the lead-in: the script's place and the frames it stayed there
    int stallFrames_ = 0;
    bool reported_ = false;         // the end reported (justFinished once)
    int players_ = 1;
    int leadLives_[4] = {};         // the lives at the lead-in's start (kept through it)
    int lastLives_[4] = {};         // (the balance runs: the lives a frame ago, the round's lives lost)
    int cycleWeapon_[4] = {}, cycleReloads_[4] = {};   // cycleTest: the weapon in the hand, its reloads when picked ..
    uint64_t cycleAt_[4] = {};                         // .. and the frame
    uint32_t next();                // LCG
    int rand(int n) { return n > 0 ? int(next() % uint32_t(n)) : 0; }
    void startWave(Runtime& rt);
    void testIdleFrame(Runtime& rt);
    void spawnOne(Runtime& rt);
    void spawnFaller(Runtime& rt);
    void holdFallers(Runtime& rt);
    void hangFallers(Runtime& rt);
    bool fallerLives(const Runtime& rt, const Mine& m) const;
    int fallPlaces(const Runtime& rt) const;
public:
    void traceFallers(Runtime& rt) const;
private:
    static void cameraOn(Runtime& rt, uint32_t task, const float p[3]);   // the camera looks at an attack place's holder
    void spawnHarris(Runtime& rt);   // his round's next one
    void spawnSwinger(Runtime& rt, const Point& p, const float pos[3], int type, int life);   // Harris
    int pickPoint();                // the spawn point of the next creature: at random; an arena with lanes: by the round's sides (left, right or both)
    void steerLanes(Runtime& rt);  // arena2b: the creatures of a lane walk its aisle to its via place, then straight on
    void slowRunners(Runtime& rt);  // survplay: the runners make 3/4 of their dash steps
    void holdSwingers(Runtime& rt); // Harris swings and throws where he stopped
    void holdLook(Runtime& rt);     // the axe round: the camera stays on the middle of the arena (user 2026-12-27)
    bool spawnEntry(Runtime& rt, int life);   // survmaps: a copy by an entry record (false: none free)
    uint32_t dogRng_ = 0;           // survdogs: the dogs' rounds' own stream (which round)
    int dogNext() { dogRng_ = dogRng_ * 1103515245u + 12345u; return 7 + int((dogRng_ >> 16) & 1); }
    void spawnDog(Runtime& rt);     // survdogs: a dog by a copy of one of the story's records at a spawn point
    void spawnSlug(Runtime& rt);    // survspecial: a slug (kind 141) crawling from a spawn point to the camera, leaping at it
    void spawnBat(Runtime& rt);     // survival2: a bat (kind 68) circling in the air, diving at a player
    void spawnThrower(Runtime& rt); // survival2: an axe thrower standing and throwing
    void spawnAgile(Runtime& rt, int type, int life);   // .. one of the agile ones (kind 70)
    void spawnMonkey(Runtime& rt);  // survspecial: a monkey (kind 70, set-up 6) jumping in from a spawn point
    int pickType(const Runtime& rt, bool& cut);
    void countMine(Runtime& rt);
    void seats(Runtime& rt);        // each frame: lives at the start, the weapons flag, the score, the shop's models
    void goOut(Runtime& rt, int p); // survrevive: seat p out until the next round (no CONTINUE?)
    void comeBack(Runtime& rt, int p);   // .. and back at the next round's start
    void say(const std::string& s, int frames, Tone tone = Alert) { banner = s; bannerFrames = frames; bannerTone = tone; }
};

} // namespace hotd::game

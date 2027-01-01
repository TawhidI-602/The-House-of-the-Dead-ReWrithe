// The menu's settings pages (menu_pages.h). The rows were main.cpp's More Options list; the values, the cycles and the
// launcher.ini keys are the same, grouped by category, each with its help line.
#include "game/menu_pages.h"
#include "addon/hotd2/pack_build.h"
#include "addon/hotd2/pack_state.h"
#include "game/blood_wounds.h"
#include "game/civ_voice.h"

#include "assets/mod_audio.h"
#include "assets/mod_log.h"
#include "game/chapters.h"
#include "game/files_check.h"
#include "game/lang.h"
#include "game/mod_rules.h"
#include "game/pack_blood.h"
#include "game/lives.h"
#include "game/pad_prompts.h"
#include "game/pads.h"
#include "render/bidi.h"
#include "render/crt.h"
#include "render/gamma.h"
#include "render/gl_backend.h"
#include "render/renderer.h"
#include "util/menu_clock.h"
#include "util/png_read.h"
#include "util/resolution.h"
#include "util/utf8.h"
#include "game/preview_art.h"
#include "game/subtitles.h"
#include "game/scene_backdrop.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <set>

namespace hotd::port { extern bool gAttractGore; }
namespace hotd::game {

#if defined(HOTD_PHONE)
bool menuQuest = false;   // mobile: the phone has the PC's menus (a gamepad, a mouse; no VR rows)
#elif defined(__ANDROID__)
bool menuQuest = true;
#else
bool menuQuest = std::getenv("HOTD_QUEST_MENUS") && *std::getenv("HOTD_QUEST_MENUS") && *std::getenv("HOTD_QUEST_MENUS") != '0';
#endif

// mobile (docs/mobile.md): the touch screen's rows (the reload methods) on Gameplay: the phone build; HOTD_TOUCH_UI=1 on the PC
#if defined(HOTD_PHONE)
bool menuTouch = true;
#else
bool menuTouch = std::getenv("HOTD_TOUCH_UI") && *std::getenv("HOTD_TOUCH_UI") == '1';
#endif

// questui (menu_pages.h menuQuest): the rows the standalone Quest leaves out (docs/quest.md "Settings on the Quest").
// The Controls page has none of its PC rows there (no mouse, keyboard, pad or light gun: the Touch controllers), only
// the VR rows (moved from Gameplay)
static void questRows(std::vector<Frontend::Extra>& r)
{
    if (!menuQuest)
        return;
    static const char* const kHidden[] = {
        // Video: the headset is the display (its panel and refresh rate: the runtime's; vr.ini refresh_rate), OpenGL ES
        // always, the CRT filter is not drawn in VR
        "Display Mode", "Display", "Resolution", "Frame Rate", "Menu Frame Rate", "Vsync", "VRR (G-Sync / FreeSync)",
        "Renderer", "CRT Filter", "CRT Settings",
        // Gameplay: the mouse's edge reload (VR: point down), The Typing of the Dead 0 (a keyboard; not in VR)
        "Edge Reload", "Typing of the Dead 0",
        // Advanced: VR is single player
        "Teammate Crosshair Flashes", "4P Boss Hit Points", "4P Enemy Toughness",
        // System: the PC's files setup (the Quest's files are copied into the app's folder), the update check (an APK
        // is updated by installing the new one), the desktop and Steam
        "Repair / Change Files", "Check for Updates", "Desktop Shortcut", "Add to Steam"};
    r.erase(std::remove_if(r.begin(), r.end(), [](const Frontend::Extra& e) {
                return std::find_if(std::begin(kHidden), std::end(kHidden), [&e](const char* s) { return e.name == s; }) != std::end(kHidden);
            }), r.end());
}

const char* menuCategoryName(int category)
{
    static const char* const k[kMenuCategories] = {"Video", "Audio", "Controls", "Gameplay", "Mods", "System"};
    return category >= 0 && category < kMenuCategories ? k[category] : "";
}

namespace {
using X = Frontend::Extra;
std::string onOff(bool b) { return b ? "On" : "Off"; }
// modelpacks (2026-11-09): a texture-pack-type mod that only replaces models (its row says "Model pack")
bool modelPackOnly(const ModPack& p)
{
    return (!p.modelRepls.empty() || !p.objs.empty()) && p.pngs.empty() && p.rules.empty() && p.bloodRgb < 0;
}
// modkit: what a mod changes, as the Mods page says it: the kinds its folders hold ("Textures, Sounds"), translated;
// the game's own code mods say "Built-in mod", a splash screen mod "Splash screen"
std::vector<std::string> modKinds(const ModPack& p)
{
    std::vector<std::string> k;
    if (p.type == "splash") return {"Splash screen"};
    if (p.type == "pack") return {"Mod pack"};   // (modsfolder: a collection of mods)
    if (p.type == "arena") return {"Survival arena"};   // (survmenu: a custom Survival arena)
    if (p.type == "scene") return {"Cut-scenes"};   // (recap: a scripted scene, docs/modding/scenes.md)
    if (p.type == "character") return {"Character"};   // (charmaker: Character Maker characters)
    if (p.type != "textures") return {"Built-in mod"};
    if (!p.pngs.empty() || !p.rules.empty() || p.bloodRgb >= 0) k.push_back("Textures");
    if (!p.objs.empty() || !p.modelRepls.empty()) k.push_back("Models");
    if (p.nSounds > 0) k.push_back("Sounds");
    if (p.nSongs > 0) k.push_back("Music");
    if (p.hasWeapons) k.push_back("Weapons");
    if (p.hasHud) k.push_back("HUD");
    if (k.empty()) k.push_back("Textures");   // (an empty pack: the default kind)
    return k;
}
std::string modKindList(const ModPack& p)
{
    std::string s;
    for (const std::string& k : modKinds(p)) s += (s.empty() ? "" : ", ") + lang::tr(k);
    return s;
}
// uxpolish: the menu's values start with a capital (the launcher.ini / command-line names stay lower case)
std::string capital(const char* s)
{
    std::string t = s ? s : "";
    if (!t.empty() && t[0] >= 'a' && t[0] <= 'z') t[0] = char(t[0] - 'a' + 'A');
    return t;
}
// uxpolish: a row that opens another page ends its value with " >" (Settings >, Open > ...)
std::string page(const char* s) { return std::string(s) + " >"; }
bool gunCalibrated(const float* g) { return !(g[0] == 0.1f && g[1] == 0.1f && g[2] == 0.9f && g[3] == 0.9f); }
X& experimental(std::vector<X>& r, std::function<bool()> when = []() { return true; })
{
    r.back().experimental = std::move(when);
    return r.back();
}
// remakefix (user 2026-10-22): the last row's values in order (exactly as its value() gives them): the Remake style's
// dropdown list (a click steps the row to the one picked)
void listed(std::vector<X>& r, std::vector<std::string> names) { r.back().choices = std::move(names); }
std::vector<std::string> namesOf(int n, const std::function<std::string(int)>& f)
{
    std::vector<std::string> v;
    for (int i = 0; i < n; ++i) v.push_back(f(i));
    return v;
}
// optui (user 2026-10-26 "some menu options I expect to have a dropdown and not all do"): the last row's values with
// the current one's index (-1: none of them) and the setter of value k (the list sets it at once)
void indexed(std::vector<X>& r, std::vector<std::string> names, std::function<int()> now, std::function<void(int)> set)
{
    r.back().choices = std::move(names);
    r.back().choiceNow = std::move(now);
    r.back().pickAt = std::move(set);
}
// fix28: the last row's comparison pictures (MenuHooks::previewPic of "<kind>_<choice>"; choice -1: whether any can be made)
void previewed(std::vector<X>& r, const MenuHooks& h, std::string kind)
{
    if (!h.previewPic)
        return;
    const auto pic = h.previewPic;
    r.back().preview = [pic, kind](int k) { return pic(k < 0 ? std::string() : kind + "_" + std::to_string(k)); };
}
// a 0 .. 100 % volume in steps of 5 (prerel, user 2026-10-27: "allow increments of 5"; a value between the steps:
// none of them current)
void volumeList(std::vector<X>& r, int& v, std::function<void()> save)
{
    indexed(r, namesOf(21, [](int i) { return std::to_string(i * 5) + "%"; }), [&v]() { return v % 5 == 0 ? v / 5 : -1; },
            [&v, save](int k) { v = k * 5; save(); });
    // menufb (user 2026-10-26: "the music and sfx volume should have a bar"): a bar the mouse drags
    r.back().barGet = [&v]() { return v; };
    r.back().barSet = [&v, save](int n) { v = n; save(); };
    r.back().barStep = 5;   // (the drag snaps to 5 %; Left / Right step 5 %)
}
// the Crosshair row's built-in styles in the list's order (sights.h; 5 / 8 removed) and their names
// (gunfb: Off, no crosshair drawn, for the light guns, after the capped cross)
constexpr int kSightList[] = {0, 1, 2, 3, 4, 6, 7, 10, 11};
constexpr int kSightListN = int(sizeof kSightList / sizeof kSightList[0]);
const char* sightMenuName(int style)
{
    static const char* const k[kSightStyles] = {"Auto", "Arcade", "PC", "Cross", "Ring + Dot", "Dotted Ring", "Brackets",
                                                "Gap Cross", "Pointer", "", "Capped Cross", "Off"};
    return k[std::clamp(style, 0, kSightStyles - 1)];
}
}

// menufb (user 2026-10-26: "I think Teammate Crosshair Flashes make more sense ... local mp everyone is full ... one
// player on each PC then everyone else is dimmed but that player is full. By default everyone is full"): the shot
// flashes of the players on another PC (online); the players on this PC always in full (Gameplay > Advanced and the
// Firing Range, where the players past the mouse's show it)
static void teamFlashRow(std::vector<X>& r, LaunchConfig& c, std::function<void()> save)
{
    r.push_back({"Teammate Crosshair Flashes", [&c]() {
                     static const char* const k[3] = {"Full", "Reduced", "Off"};
                     return std::string(k[std::clamp(c.teamFlash - 1, 0, 2)]);
                 },
                 [&c, save]() { c.teamFlash = c.teamFlash <= 1 ? 2 : c.teamFlash == 2 ? 3 : 1; save(); },
                 "The shot flashes of CPU teammates and of the other PCs' players online: full, reduced or off. Players on this PC always show in full"});
    indexed(r, {"Full", "Reduced", "Off"}, [&c]() { return std::clamp(c.teamFlash - 1, 0, 2); },
            [&c, save](int k) { c.teamFlash = k + 1; save(); });
}

// the light gun's calibration row (Controls, a Controller page): Reset when the gun was calibrated, else grey with how
std::vector<Frontend::Extra>& lightGunRow(std::vector<Frontend::Extra>& r, const std::string& label, float* cal,
                                          std::function<void()> save)
{
    r.push_back({label, [cal]() { return std::string(gunCalibrated(cal) ? "Reset" : "Not Calibrated"); },
                 [cal, save]() {
                     const float id[4] = {0.1f, 0.1f, 0.9f, 0.9f};
                     std::copy(id, id + 4, cal);
                     if (save) save();
                 },
                 "Reset the light gun's calibration (F9, or Shift+F9 while shooting, calibrates it again)"});
    r.back().off = [cal]() {
        return gunCalibrated(cal) ? std::string() : std::string("Experimental: not calibrated yet: press F9 (Shift+F9 while shooting) in the game to calibrate the light gun");
    };
    experimental(r);
    return r;
}

std::vector<Frontend::Extra> menuGunAssignRows(LaunchConfig& c, const MenuHooks& h)
{
    std::vector<X> r;
    // linuxmice (GitHub #67): Linux reads the guns / mice from /dev/input: without access, the first row (selected
    // as the page opens, so its help line shows) says how; a click checks again
    if (const std::string note = h.gunNote ? h.gunNote() : std::string(); !note.empty())
        r.push_back({"Mice Not Readable", []() { return std::string("Check Again"); }, [h]() { if (h.gunPage) h.gunPage(); }, note});
    for (int p = 0; p < 4; ++p) {
        r.push_back({"Player " + std::to_string(p + 1) + (p >= 2 ? " (4P)" : ""), [&c, h, p]() {
                         if (h.gunWaiting && h.gunWaiting() == p)
                             return "Pull the Trigger... " + std::to_string(h.gunWaitLeft ? h.gunWaitLeft() : 0);
                         if (c.gunDev[p].empty())
                             return std::string("First Used");
                         const std::string n = c.gunName[p].empty() ? std::string("Device") : c.gunName[p];
                         return h.gunConnected && !h.gunConnected(c.gunDev[p]) ? n + " (Not Connected)" : n;
                     },
                     [h, p]() { if (h.gunAssign) h.gunAssign(p); },
                     "Click, then pull the trigger of the gun (or click the mouse) for Player " + std::to_string(p + 1) +
                         ". Esc: cancel"});
    }
    for (int p = 0; p < 4; ++p) {
        r.push_back({"Clear Player " + std::to_string(p + 1), nullptr, [&c, h, p]() {
                         c.gunDev[p].clear();
                         c.gunName[p].clear();
                         if (h.save) h.save();
                     },
                     "Player " + std::to_string(p + 1) + " takes the first light gun / mouse used again"});
        r.back().off = [&c, p]() { return c.gunDev[p].empty() ? std::string("No device assigned") : std::string(); };
    }
    r.push_back({"Clear All", nullptr, [&c, h]() {
                     for (int p = 0; p < 4; ++p) c.gunDev[p].clear(), c.gunName[p].clear();
                     if (h.save) h.save();
                 },
                 "Every player takes the light guns / mice in the order first used (as before)"});
    return r;
}

// menufb (user 2026-10-26: "you should add a reset to default option"): a page's last row: Reset to Defaults (the host
// asks first: MenuHooks::resetPage, then menuReset)
static void resetRow(std::vector<X>& r, const MenuHooks& h, int page)
{
    r.push_back({"Reset to Defaults", nullptr, [h, page]() { if (h.resetPage) h.resetPage(page); },
                 "Put every setting on this page back to its default (asks first)"});
}

// fxux (user 2026-11-03: "Settings in the pause menu, the full Options pages over the paused game"): the rows of a page
// opened from the pause. The game copies the settings it can use at once (main.cpp liveSettings: the draw-only Video
// ones, the volumes, the controls, the crosshairs); a setting the game read at its start says "from the next game"
// in its help, a row that would leave the game (Repair, What's New, Online Co-op ...) or reload what the game uses
// (Language, Mods) is grey with why. Online every game rule (the host's for both PCs) is grey too
void menuInGameRows(std::vector<Frontend::Extra>& rows, const std::string& title, bool online)
{
    static const char* const kNext = " (In a game: from the next game.)";
    static const char* const kLocked = "Not in a game: Exit to the main menu to change it";
    static const char* const kOnline = "Online: the host's settings are used in this game";
    const bool rules = title == "Gameplay" || title == "Advanced" || title == "Options";   // ("Options": the Remake's Game tab)
    // the rules rows that still apply at once (draw-only or this PC's own)
    static const char* const kLive[] = {"Hold to Skip Cut-scenes", "Score Display", "Teammate Crosshair Flashes", "Auto Reload",
                                        "Edge Reload", "Chapter Retry", "Freeze Key", "Advanced", "Music Numbering", "Invincibility", "Infinite Ammo",
                                        "Dual Pistols (VR)", "Laser (VR)", "Crosshair (VR)", "Hands in Menus (VR)", "Gun Hand (VR)",
                                        "Cut-scene Crosshairs"};
    static const char* const kNextRows[] = {"Models", "Mixed Models", "Players and Humans", "Creatures", "Bosses", "World", "Effects", "HUD", "Arcade Extras", "Aspect", "Sound Effects Source", "Music Source", "Player 1 Input", "Player 2 Input", "Player 3 Input",
                                            "Player 4 Input", "Light Gun Type", "Players in Arcade", "Solo Player Seat", "Start Straight Into Arcade"};
    static const char* const kLockRows[] = {"Repair / Change Files", "Check for Updates", "What's New", "Language", "Local 2 Players",
                                            "Local 4 Players", "Online Co-op", "Trailer Mode", "Game Speed"};
    auto in = [](const std::string& n, const char* const* list, size_t count) {
        return std::find_if(list, list + count, [&n](const char* s) { return n == s; }) != list + count;
    };
    for (Frontend::Extra& e : rows) {
        if (e.name.empty() || e.raw)
            continue;
        const bool volume = e.help.rfind("The sound effects' volume", 0) == 0 || e.help.rfind("The music's volume", 0) == 0;
        std::string lock;
        if (title == "Mods")
            lock = "Mods apply when a game starts: Exit to the main menu to change them";
        else if (in(e.name, kLockRows, std::size(kLockRows)))
            lock = kLocked;
        else if (online && rules && !volume && e.name != "Advanced")
            lock = kOnline;
        if (!lock.empty() && e.click) {
            const auto was = e.off;   // (a reason of its own first)
            e.off = [was, lock]() {
                const std::string w = was ? was() : std::string();
                return w.empty() ? lock : w;
            };
            continue;
        }
        const bool next = in(e.name, kNextRows, std::size(kNextRows)) ||
                          (rules && !volume && !in(e.name, kLive, std::size(kLive)) && e.value);
        if (next && e.help.find(kNext) == std::string::npos)
            e.help += kNext;
    }
}

void menuReset(LaunchConfig& c, int page)
{
    const LaunchConfig d;
    switch (page) {
    case kCatVideo:
        c.models = d.models, c.mixedPc = d.mixedPc, c.aspect = d.aspect, c.menuStyle = d.menuStyle, c.liveBackground = d.liveBackground, c.menuWordmark = d.menuWordmark;
        c.introScene = d.introScene, c.menuScene = d.menuScene;   // (recap)
        c.fullscreen = d.fullscreen, c.exclusive = d.exclusive, c.frameRate = d.frameRate, c.menuFps = d.menuFps, c.vsync = d.vsync, c.smooth = d.smooth;
        c.hitSparks = d.hitSparks, c.muzzleFlash = d.muzzleFlash, c.shotFlashSize = d.shotFlashSize, c.showCrosshairs = d.showCrosshairs;
        c.bloodParticles = d.bloodParticles, c.clearMarks = d.clearMarks, c.transparency = d.transparency, c.pcRenderer = d.pcRenderer;
        c.blinkSmooth = d.blinkSmooth;   // (flicker2)
        c.resFullW = d.resFullW, c.resFullH = d.resFullH, c.resWinW = d.resWinW, c.resWinH = d.resWinH;
        c.crt = d.crt;
        c.gamma = d.gamma, c.menuGamma = d.menuGamma, c.blackLevel = d.blackLevel, c.vrr = d.vrr;
        break;
    case kCatAudio:
        c.musicSource = d.musicSource, c.sfxSource = d.sfxSource, c.sfxVolume = d.sfxVolume, c.music = d.music, c.musicVolume = d.musicVolume, c.menuMusic = d.menuMusic;
        c.voice = d.voice, c.reloadVoice = d.reloadVoice;   // (spanish)
        c.soundChip = d.soundChip;   // (sound2)
        for (int i = 0; i < kSongSlots; ++i)
            c.songPick[i] = d.songPick[i];
        break;
    case kCatControls:
        if (menuQuest)   // (questui: the Quest's Controls page holds the VR rows)
            c.vrDual = d.vrDual, c.vrLaser = d.vrLaser, c.vrCrosshair = d.vrCrosshair, c.vrMenuHands = d.vrMenuHands, c.vrGunHand = d.vrGunHand,
            c.vrView = d.vrView, c.vrScreenDist = d.vrScreenDist, c.vrScreenSize = d.vrScreenSize, c.vrCutscenes = d.vrCutscenes,
            c.vrVignette = d.vrVignette;   // (vrcomfort)
        c.p1Input = d.p1Input, c.p2Input = d.p2Input, c.p3Input = d.p3Input, c.p4Input = d.p4Input;
        c.gunKind = d.gunKind, c.gunFlash = d.gunFlash, c.gunBorder = d.gunBorder;   // (padpass)
        c.gunFeedback = d.gunFeedback, c.gunCom[0] = d.gunCom[0], c.gunCom[1] = d.gunCom[1];   // (#115)
        c.padPrompts = d.padPrompts, c.buttonStyle = d.buttonStyle, c.iconOutline = d.iconOutline;   // (padglyphs; menus3)
        c.touchCursor = d.touchCursor, c.gyroCursor = d.gyroCursor, c.touchCursorSens = d.touchCursorSens;
        c.gyroCursorSens = d.gyroCursorSens, c.mouseSens[0] = d.mouseSens[0], c.mouseSens[1] = d.mouseSens[1];   // (#36)
        for (int p = 0; p < 4; ++p) c.gunDev[p].clear(), c.gunName[p].clear();   // (ipolish: Light Guns: Assign)
        break;
    case kCatGameplay:
        c.lives = d.lives;   // (#30: Starting Lives / Max Lives)
        c.shotDamage = d.shotDamage;
        c.chapterRetry = d.chapterRetry;   // (#5)
        c.autoPlay = d.autoPlay, c.freezeKey = d.freezeKey;   // (#114, #112)
        c.blood = d.blood, c.bloodWounds = d.bloodWounds, c.bloodRgb = d.bloodRgb, c.autoReload = d.autoReload, c.edgeReload = d.edgeReload, c.touchOffscreenReload = d.touchOffscreenReload, c.touchReloadButton = d.touchReloadButton, c.touchEdgeReload = d.touchEdgeReload, c.vrDual = d.vrDual, c.vrLaser = d.vrLaser, c.vrCrosshair = d.vrCrosshair, c.vrMenuHands = d.vrMenuHands, c.scoreDisplay = d.scoreDisplay, c.bossCodenames = d.bossCodenames, c.attractGore = d.attractGore, c.holdSkip = d.holdSkip, c.charSelect = d.charSelect, c.totdLive = d.totdLive, c.totdPractice = d.totdPractice, c.totdPacks = d.totdPacks, c.totdMutators = d.totdMutators, c.totdTts = d.totdTts, c.totdWordSize = d.totdWordSize, c.totdWordSpeed = d.totdWordSpeed, c.totdTypeSpaces = d.totdTypeSpaces, c.totdRandomWords = d.totdRandomWords;
        c.totdTypewriter = d.totdTypewriter;   // (TotD0 typewriter in cut-scenes)
        c.vrView = d.vrView, c.vrScreenDist = d.vrScreenDist, c.vrScreenSize = d.vrScreenSize, c.vrCutscenes = d.vrCutscenes;
        c.vrVignette = d.vrVignette;   // (vrcomfort)
        c.vrGunHand = d.vrGunHand, c.cutCross = d.cutCross;   // (vr141)
        c.subtitles = d.subtitles, c.subtitleSize = d.subtitleSize;   // (subs)
        subs::configure(c.subtitles, c.subtitleSize);
        c.sonic = d.sonic, c.title = d.title, c.fbi = d.fbi, c.freePlay = d.freePlay, c.pcSplash = d.pcSplash;   // (feat29)
        cheats().invincible = cheats().infiniteAmmo = false;   // (smallfix: the cheats, not LaunchConfig's)
        break;
    case kResetAdvanced:
        c.gameSpeed = d.gameSpeed, c.musicNumbering = d.musicNumbering, c.teamFlash = d.teamFlash, c.trailer = d.trailer;
        c.boss4p = d.boss4p, c.enemy4p = d.enemy4p, c.cuts = d.cuts;
        break;
    case kResetRange:
        for (int s = 0; s < 4; ++s) c.sights[s] = c.modSights.mod.empty() ? d.sights[s] : modSightDefault(c.modSights.set);   // (h2front: an On mod's own crosshair is the default)
        c.teamFlash = d.teamFlash;
        break;
    case kResetMixed:   // (mixmodels: the Mixed Models page's rows; Models stays Mixed)
        c.mixedPc = d.mixedPc, c.mixExtras = d.mixExtras;
        break;
    default:
        break;
    }
}

// Gameplay's VR rows (the Quest's Controls: questui)
static void vrRows(std::vector<X>& r, LaunchConfig& c, const MenuHooks& h)
{
    const auto save = [h]() { if (h.save) h.save(); };
    // vr141 (#86, user 2026-11-12: "VR left-handed mode"): the gun hand; not set yet (-1): vr.ini left_handed is the
    // default it shows; a click sets it here (launcher.ini vrgunhand=)
    if (h.vrGunLeftDefault) {
        auto left = [&c, d = h.vrGunLeftDefault]() { return c.vrGunHand >= 0 ? c.vrGunHand != 0 : d(); };
        r.push_back({"Gun Hand (VR)", [left]() { return std::string(left() ? "Left" : "Right"); },
                     [&c, save, left]() { c.vrGunHand = left() ? 0 : 1; save(); },
                     "Which hand holds the gun. Left: the gun, its laser and its reload buttons on the left controller, "
                     "the empty hand on the right (Pause: the right B; Start: the right A). VR only"});
        listed(r, {"Right", "Left"});
        experimental(r);
    }
    // vr4 (user 2026-11-09): VR's dual pistols, a magazine each; only in a VR run (hidden in the flat game). Not set
    // yet (-1): vr.ini dual_pistols is the default it shows; a click sets it here (launcher.ini vrdual=)
    if (h.vrDualDefault) {
        auto now = [&c, d = h.vrDualDefault]() { return c.vrDual >= 0 ? c.vrDual != 0 : d(); };
        r.push_back({"Dual Pistols (VR)", [now]() { return onOff(now()); }, [&c, save, now]() { c.vrDual = now() ? 0 : 1; save(); },
                     "A gun in each hand, each with its own magazine and reload (a second row of bullets above the first). VR only"});
        listed(r, {"Off", "On"});
        experimental(r);   // (user 2026-11-10: "label vr experimental")
    }
    // vrsight (user 2026-11-10: "allow the ability to turn off crosshair and laser"): the same way, VR runs only;
    // not set yet (-1): vr.ini laser / crosshair are the defaults shown (launcher.ini vrlaser= / vrcrosshair=)
    if (h.vrLaserDefault) {
        auto now = [&c, d = h.vrLaserDefault]() { return c.vrLaser >= 0 ? c.vrLaser != 0 : d(); };
        r.push_back({"Laser (VR)", [now]() { return onOff(now()); }, [&c, save, now]() { c.vrLaser = now() ? 0 : 1; save(); },
                     "The faint laser from the gun's muzzle to where it aims (every gun). VR only"});
        listed(r, {"Off", "On"});
        experimental(r);   // (user 2026-11-10: "label vr experimental")
    }
    if (h.vrCrosshairDefault) {
        auto now = [&c, d = h.vrCrosshairDefault]() { return c.vrCrosshair >= 0 ? c.vrCrosshair != 0 : d(); };
        r.push_back({"Crosshair (VR)", [now]() { return onOff(now()); }, [&c, save, now]() { c.vrCrosshair = now() ? 0 : 1; save(); },
                     "The crosshair where the gun aims (every gun); off, the aim still works. VR only"});
        listed(r, {"Off", "On"});
        experimental(r);   // (user 2026-11-10: "label vr experimental")
        // questfb (user 2026-11-10: "add hands on the menu by default but allow people to turn them off"): on unless set
        auto hands = [&c]() { return c.vrMenuHands != 0; };
        r.push_back({"Hands in Menus (VR)", [hands]() { return onOff(hands()); }, [&c, save, hands]() { c.vrMenuHands = hands() ? 0 : 1; save(); },
                     "Your hands and gun in front of the menus' big screen. VR only"});
        listed(r, {"Off", "On"});
        experimental(r);
    }
    // vrcomfort (user 2026-11-10, a player's wish: "a window at a certain distance to prevent motion sickness or an
    // immersive mode", each player's own): vr.ini's comfort settings in game (the Quest's vr.ini is hard to reach).
    // Not set (-1): vr.ini's value shown; a click sets it here (launcher.ini vrview= ...: launcher.h LaunchConfig)
    if (h.vrComfortDefault) {
        const auto d = h.vrComfortDefault;
        auto view = [&c, d]() { return c.vrView >= 0 ? c.vrView : d(0); };
        r.push_back({"View (VR)", [view]() { return std::string(view() ? "Screen" : "Immersive"); },
                     [&c, save, view]() { c.vrView = view() ? 0 : 1; save(); },
                     "Immersive: the world all around you. Screen: the game on a big screen in front of you, for less motion sickness. VR only"});
        listed(r, {"Immersive", "Screen"});
        experimental(r);
        static const int kDist[4] = {2, 3, 4, 6};   // (metres)
        auto distCm = [&c, d]() { return c.vrScreenDist > 0 ? c.vrScreenDist * 100 : d(3); };
        auto distStep = [distCm]() {
            for (int i = 0; i < 4; ++i)
                if (kDist[i] * 100 == distCm()) return i;
            return -1;
        };
        auto setDist = [&c, save](int k) { c.vrScreenDist = kDist[std::clamp(k, 0, 3)]; save(); };
        r.push_back({"Screen Distance (VR)",
                     [distCm]() {
                         char b[24];
                         std::snprintf(b, sizeof b, "%g m", double(distCm()) / 100.0);
                         return std::string(b);
                     },
                     [distCm, setDist]() {   // (the next step up from the value now; after the last: the first)
                         int k = 0;
                         while (k < 4 && kDist[k] * 100 <= distCm()) ++k;
                         setDist(k % 4);
                     },
                     "How far away the big screen is (Screen view, cut-scenes on the screen, the menus). VR only"});
        indexed(r, namesOf(4, [](int i) { return std::to_string(kDist[i]) + " m"; }), distStep, setDist);
        experimental(r);
        static const char* const kSize[3] = {"Small", "Medium", "Large"};
        auto size = [&c, d]() { return c.vrScreenSize >= 0 ? c.vrScreenSize : d(4); };
        auto setSize = [&c, save](int k) { c.vrScreenSize = std::clamp(k, 0, 2); save(); };
        r.push_back({"Screen Size (VR)", [size]() { return std::string(size() >= 0 ? kSize[size()] : "Custom"); },
                     [size, setSize]() { setSize((size() + 1) % 3); },
                     "How big the big screen looks (Screen view, cut-scenes on the screen, the menus). VR only"});
        indexed(r, {"Small", "Medium", "Large"}, size, setSize);
        experimental(r);
        auto cuts = [&c, d]() { return c.vrCutscenes >= 0 ? c.vrCutscenes : d(1); };
        r.push_back({"Cut-scenes (VR)", [cuts]() { return std::string(cuts() ? "Screen" : "World"); },
                     [&c, save, cuts]() { c.vrCutscenes = cuts() ? 0 : 1; save(); },
                     "World: the cut-scenes play all around you. Screen: on a big screen in front of you. VR only"});
        listed(r, {"World", "Screen"});
        experimental(r);
        auto vig = [&c, d]() { return c.vrVignette >= 0 ? c.vrVignette != 0 : d(2) != 0; };
        r.push_back({"Comfort Vignette (VR)", [vig]() { return onOff(vig()); }, [&c, save, vig]() { c.vrVignette = vig() ? 0 : 1; save(); },
                     "Darkens the edges of the view while the camera turns fast, for less motion sickness. VR only"});
        listed(r, {"Off", "On"});
        experimental(r);
    }
}

std::vector<Frontend::Extra> menuCategoryRows(int category, LaunchConfig& c, const MenuHooks& h)
{
    const auto save = [h]() { if (h.save) h.save(); };
    std::vector<X> r;
    if (menuQuest && category == kCatControls) {   // questui: the Touch controllers' rows only (menu_pages.h menuQuest)
        vrRows(r, c, h);
        resetRow(r, h, category);
        return r;
    }
    switch (category) {
    case kCatVideo:
        // mixmodels (GitHub #49, user 2026-11-12): a third choice, Mixed: each kind of model from either set (its rows on
        // the Mixed Models page). Not on the Quest: both sets loaded at once is twice the models' memory (questui)
        r.push_back({"Models", [&c]() { return std::string(c.models == 2 && !menuQuest ? "Mixed" : c.models == 1 ? "PC" : "Arcade"); },
                     [&c, save]() { c.models = c.models == 0 ? 1 : c.models == 1 && !menuQuest ? 2 : 0; save(); },
                     "The 3D models and world: the arcade's (Model 2) or the PC release's"});
        r.back().clickBack = [&c, save]() { c.models = c.models == 0 ? (menuQuest ? 1 : 2) : c.models == 2 ? 1 : 0; save(); };
        if (menuQuest)
            listed(r, {"Arcade", "PC"});
        else
            listed(r, {"Arcade", "PC", "Mixed"});
        previewed(r, h, "models");   // (fix28: the same frame with each)
        r.back().previewList = {0, 1};   // (mixmodels: no picture of a mix)
        if (!menuQuest) {   // mixmodels: Mixed's page (its five rows)
            r.push_back({"Mixed Models", []() { return page("Open"); }, [h]() { if (h.mixedPage) h.mixedPage(); },
                         "Choose the arcade's or the PC's models for each kind; where the PC files have none, the arcade's are drawn"});
            r.back().off = [&c]() { return c.models == 2 ? std::string() : std::string("For Models: Mixed"); };
        }
        if (h.effectsPage)   // (user 2026-12-28: the game's own visual mods, moved here from the Mods page)
            r.push_back({"Effects", []() { return page("Open"); }, [h]() { h.effectsPage(); },
                         "Rainbow Blood, Big Head, Ragdoll and HOTD2 Effects, each with a live example"});
        // pcd3d (GitHub #79, 2026-11-12): THOTD.EXE has two drivers, picked by its command line (0x563440: "ddraw" /
        // "d3d"): the DirectDraw software one (0x5677F0, driver type 1: point-sampled texels) and the Direct3D one
        // (0x573CA0, type 3: TEXTUREMAG / MIN LINEAR on the 3D polygons, 0x583A67; the 2D sprites stay point-sampled,
        // their polygon flag 0x1000 at 0x583133). Software is the look so far; the PC models only (grey otherwise)
        r.push_back({"PC Renderer", [&c]() { return std::string(c.pcRenderer == 1 ? "Direct3D" : "Software"); },
                     [&c, save]() { c.pcRenderer = c.pcRenderer == 1 ? 0 : 1; save(); },
                     "How the PC models are drawn: Software (sharp, blocky textures, as the 1998 PC's software renderer) or "
                     "Direct3D (smooth, filtered textures, as its Direct3D renderer)"});
        r.back().clickBack = r.back().click;
        indexed(r, {"Software", "Direct3D"}, [&c]() { return c.pcRenderer == 1 ? 1 : 0; },
                [&c, save](int k) { c.pcRenderer = k != 0 ? 1 : 0; save(); });
        r.back().off = [&c]() {
            return c.models != 0 ? std::string() : std::string("For the PC models: set Models to PC");   // (mixmodels: Mixed too)
        };
        // aspect1610: 16:9 (shown as "16:9" since prerel; was "Widescreen"; fills any window) -> 16:10 (fills a 16:10 screen, thin bars on a wider one) -> 4:3
        r.push_back({"Aspect", [&c]() { return std::string(c.aspect == 1 ? "4:3" : c.aspect == 2 ? "16:10" : c.aspect == 3 ? "16:9" : "Fill"); },
                     [&c, save]() { c.aspect = c.aspect == 0 ? 3 : c.aspect == 3 ? 2 : c.aspect == 2 ? 1 : 0; save(); },
                     "Fill uses the whole window (an ultrawide shows more than the game was made for); 16:9, 16:10 (Steam Deck) and 4:3 (the original picture) keep that shape, with side bars on wider windows"});
        listed(r, {"Fill", "16:9", "16:10", "4:3"});   // #122: Fill (0, the saved default) is the old "16:9"; 16:9 (3) is a real 16:9 picture
        // wide2d (user 2026-11-03): the 2D screens made for 4:3 only (the chapter cards, GAME OVER, the route map, the
        // chapter clear's wall) widened from their own pixels (backgrounds extended or stretched, words kept in shape),
        // up to 16:9 (wider windows: side bars past 16:9), or as the original 4:3 with side bars
        r.push_back({"Widen 2D Screens", [&c]() { return std::string(c.widen2d == 1 ? "Original 4:3" : "Stretch"); },
                     [&c, save]() { c.widen2d = c.widen2d == 1 ? 0 : 1; save(); },
                     "The chapter title cards, GAME OVER and other 4:3 pictures: Stretch fills a wide window (up to 16:9; the words keep their shape); Original 4:3 keeps the side bars"});
        listed(r, {"Stretch", "Original 4:3"});
        r.back().off = [&c]() { return c.aspect == 1 ? std::string("Aspect 4:3 shows the whole game in 4:3") : std::string(); };
        // remakemenu: the menu's look (game/frontend.h "the menu's two styles")
        r.push_back({"Menu Style", [&c]() { return std::string(c.menuStyle == 1 ? "Remake" : "Classic PC"); },
                     [&c, save, h]() {
                         c.menuStyle = c.menuStyle == 1 ? 0 : 1;
                         save();
                         if (h.menuStyleChanged) h.menuStyleChanged();
                     },
                     "Classic PC: the 1998 PC menu (4:3). Remake: a modern menu as wide as the window"});
        listed(r, {"Classic PC", "Remake"});
        r.push_back({"ReWrithe Logo", [&c]() { return std::string(c.menuWordmark ? "On" : "Off"); },
                     [&c, save]() { c.menuWordmark = !c.menuWordmark; save(); },
                     "The word ReWrithe under the game's logo on the Remake menu"});
        r.back().off = [&c]() { return c.menuStyle == 1 ? std::string() : std::string("The Classic PC menu has no ReWrithe logo (Menu Style: Remake)"); };
        // menuperf (user 2026-10-26: "optimise for low-end devices"): the Remake menu's background, the attract playing
        // live behind it (the most GPU work in the menus); Auto: off on integrated graphics or when the menu runs slow
        r.push_back({"Live Background", [&c]() { return std::string(c.liveBackground == 1 ? "On" : c.liveBackground == 2 ? "Off" : "Auto"); },
                     [&c, save]() { c.liveBackground = (c.liveBackground + 1) % 3; save(); },
                     "The Remake menu's background: the attract playing live (On), a still picture (Off), or Auto (now: " +
                         (h.liveBgAuto ? h.liveBgAuto() : std::string("on")) + ")"});
        r.back().clickBack = [&c, save]() { c.liveBackground = (c.liveBackground + 2) % 3; save(); };
        listed(r, {"Auto", "On", "Off"});
        r.back().off = [&c]() { return c.menuStyle == 1 ? std::string() : std::string("Live Background is the Remake menu's (Menu Style: Remake)"); };
        // recap (docs/modding/scenes.md): the On scene mods that offer themselves (intro = on) as the intro and the
        // menu's background; the rows only while there is one
        if (!sceneChoices().empty()) {
            r.push_back({"Intro", [&c]() { return sceneChoiceLabel(c.introScene, "Original"); },
                         [&c, save]() { c.introScene = sceneChoiceStep(c.introScene, 1); save(); },
                         "What plays after the start-up splash: the original (the attract), or a scene mod"});
            r.back().clickBack = [&c, save]() { c.introScene = sceneChoiceStep(c.introScene, -1); save(); };
            r.push_back({"Menu Background", [&c]() { return sceneChoiceLabel(c.menuScene, "Original"); },
                         [&c, save]() { c.menuScene = sceneChoiceStep(c.menuScene, 1); save(); },
                         "The Remake menu's background: the original (Live Background), or a scene mod playing in a loop"});
            r.back().clickBack = [&c, save]() { c.menuScene = sceneChoiceStep(c.menuScene, -1); save(); };
            r.back().off = [&c]() { return c.menuStyle == 1 ? std::string() : std::string("Menu Background is the Remake menu's (Menu Style: Remake)"); };
        }
        // rescrash (2026-10-29): Windowed / Borderless (a window filling the screen at the desktop's resolution) /
        // Fullscreen (exclusive, in the Resolution's display mode); applied at once, the game starts that way
        {
            static const char* const kModes[] = {"Windowed", "Borderless", "Fullscreen"};
            auto modeNow = [&c, h]() {
                const int m = h.displayModeNow ? h.displayModeNow() : c.fullscreen ? (c.exclusive ? 2 : 1) : 0;
                return std::clamp(m, 0, 2);
            };
            auto setMode = [h](int m) { if (h.displayModeSet) h.displayModeSet(m); };
            r.push_back({"Display Mode", [modeNow]() { return std::string(kModes[modeNow()]); },
                         [modeNow, setMode]() { setMode((modeNow() + 1) % 3); },
                         "Windowed, Borderless (the screen filled at the desktop's resolution) or Fullscreen (exclusive, in the Resolution below); F11 or Alt+Enter switches to a window and back"});
            r.back().clickBack = [modeNow, setMode]() { setMode((modeNow() + 2) % 3); };
            indexed(r, {"Windowed", "Borderless", "Fullscreen"}, modeNow, setMode);
        }
        // remakefix (user 2026-10-22): the monitor (applied at once; the Resolution below lists its modes)
        r.push_back({"Display", [h]() { return h.displayValue ? h.displayValue() : std::string("Primary"); },
                     [h]() { if (h.displayNext) h.displayNext(); },
                     "The monitor the game shows on (moved at once, kept for the next start)"});
        if (h.displayLabels)
            listed(r, h.displayLabels());
        if (h.displayPick)
            r.back().pick = h.displayPick;
        // (user 2026-10-21) the fullscreen resolution or the window's size, whichever the game shows now
        r.push_back({"Resolution", [h]() { return page(h.resolutionValue ? h.resolutionValue().c_str() : "Auto"); },
                     [h]() { if (h.resolutionPage) h.resolutionPage(); },
                     "Windowed: the window's size; Fullscreen: the display mode (Auto: the desktop's)"});
        r.back().off = [h]() {
            // deckfs (GitHub #74): under gamescope (Steam Deck Game Mode) the screen is gamescope's: it scales the
            // window to fit, so Borderless and Fullscreen show the same picture and no display mode is ours to pick
            if (util::underGamescope() && h.displayModeNow && h.displayModeNow() != 0)
                return std::string("Steam Deck Game Mode (gamescope) scales the game to the screen: Borderless and Fullscreen look the same");
            return h.displayModeNow && h.displayModeNow() == 1 ? std::string("Borderless uses the desktop's resolution (Display Mode: Windowed or Fullscreen to pick one)")
                                                               : std::string();
        };
        // (advopt: Game Speed is on the Advanced page, Gameplay's last row)
        r.push_back({"Frame Rate", [&c]() { return frameRateName(c.frameRate); },
                     [&c, save]() { c.frameRate = nextFrameRate(c.frameRate); save(); },
                     "The picture's rate: the display's refresh, a cap in fps, or Unlimited (the game's speed stays the same)"});
        {   // optui: the standard rates as a list (launcher.h frameRates)
            int nr = 0;
            const int* rates = frameRates(nr);
            indexed(r, namesOf(nr, [rates](int i) { return frameRateName(rates[i]); }),
                    [&c, rates, nr]() {
                        for (int i = 0; i < nr; ++i)
                            if (rates[i] == c.frameRate) return i;
                        return -1;
                    },
                    [&c, save, rates](int k) { c.frameRate = rates[k]; save(); });
        }
        r.back().off = [&c]() { return c.vrr ? std::string("The game's own rate while VRR is On") : std::string(); };   // (bugs4)
        // optui (user 2026-10-26 "the menu lags"): the menus' own cap (the game follows Frame Rate)
        r.push_back({"Menu Frame Rate", [&c, h]() {
                         return c.menuFps > 0 ? std::to_string(c.menuFps) + " fps"
                                              : "Auto" + (h.menuFpsAuto ? " (" + h.menuFpsAuto() + ")" : std::string());
                     },
                     [&c, save]() { c.menuFps = c.menuFps == 0 ? 30 : c.menuFps == 30 ? 60 : c.menuFps == 60 ? 120 : 0; save(); },
                     "The menus' picture rate: Auto (120 with a graphics card, 60 on integrated graphics, lower if the menu runs slow), never above the display"});
        r.back().clickBack = [&c, save]() { c.menuFps = c.menuFps == 0 ? 120 : c.menuFps == 120 ? 60 : c.menuFps == 60 ? 30 : 0; save(); };
        indexed(r, {"Auto", "30 fps", "60 fps", "120 fps"}, [&c]() { return c.menuFps == 30 ? 1 : c.menuFps == 60 ? 2 : c.menuFps == 120 ? 3 : 0; },
                [&c, save](int k) { c.menuFps = k == 1 ? 30 : k == 2 ? 60 : k == 3 ? 120 : 0; save(); });
        r.push_back({"Vsync", [&c]() { return std::string(c.frameRate < 0 ? "Off" : c.vsync ? "On" : "Off"); },
                     [&c, save]() { c.vsync = !c.vsync; save(); },
                     "Wait for the display's refresh (no tearing)"});
        r.back().off = [&c]() {
            return c.vrr ? std::string("Off while VRR is On")
                         : c.frameRate < 0 ? std::string("Vsync is off while Frame Rate is Unlimited") : std::string();
        };
        r.push_back({"Smooth Motion", [&c]() { return onOff(c.smooth); },
                     [&c, save]() { c.smooth = !c.smooth; save(); },
                     "Blend the 3D picture between game frames (smoother; the game itself is unchanged)"});
        r.back().off = [&c]() { return c.vrr ? std::string("Off while VRR is On") : std::string(); };
        // bugs4 (GitHub #20): G-Sync / FreeSync. Off: as before (Borderless one pixel taller than the display, so the
        // driver keeps it in the desktop's compositor and screen recorders' window capture works). On: Borderless
        // exactly the display (the driver's own fullscreen flip, where VRR engages), V-Sync off, each game frame shown
        // once at the game's rate (57.52 / 60 Hz) for the display to follow (no blend: Smooth Motion off)
        r.push_back({"VRR (G-Sync / FreeSync)", [&c]() { return onOff(c.vrr); },
                     [&c, save]() { c.vrr = !c.vrr; save(); },
                     "For a G-Sync / FreeSync display: each game frame shown once at the game's own rate (57.5 or 60 Hz). "
                     "Vsync and Smooth Motion off; Borderless covers the display exactly (screen recorders: capture the display, not the window)"});
        // flicker2 (game/blink_smooth.h): the arcade blinks things out every second frame (the fallen chandelier and the
        // door frames in Chapter 1, dying creatures); a 57.52 Hz CRT showed that as half there, a 60 / 120 / 144 Hz
        // display shows an uneven flicker. Off: the original. Default Off until the user decides
        r.push_back({"Blink Smoothing", [&c]() { return onOff(c.blinkSmooth); },
                     [&c, save]() { c.blinkSmooth = !c.blinkSmooth; save(); },
                     "Things the game blinks out every second frame (the fallen chandelier, dying creatures) drawn see-through every frame instead, "
                     "as they looked on the arcade's screen. Off: exactly the original blink (draw only)"});
        r.push_back({"Hit Sparks", [&c]() { return onOff(c.hitSparks); },
                     [&c, save]() { c.hitSparks = !c.hitSparks; save(); },
                     "The bright spark bursts where your bullets hit (draw only; the game itself is unchanged)"});
        r.push_back({"Gun Muzzle Flash", [&c]() { return onOff(c.muzzleFlash); },
                     [&c, save]() { c.muzzleFlash = !c.muzzleFlash; save(); },
                     "The flash on the guns of Rogan and G when they fire in the cut-scenes (draw only)"});
        // gunfb (a light-gun player 2026-11-03 found the shot flash too large): the flash at the aim when you fire,
        // the arcade's size by default (checked against MAME: the same share of the picture at any resolution)
        r.push_back({"Shot Flash Size", [&c]() {
                         static const char* const k[3] = {"Small", "Arcade", "Large"};
                         return std::string(k[std::clamp(c.shotFlashSize, 0, 2)]);
                     },
                     [&c, save]() { c.shotFlashSize = (c.shotFlashSize + 1) % 3; save(); },
                     "The flash where you shoot: Small, Arcade (the original's size) or Large (draw only)"});
        r.back().clickBack = [&c, save]() { c.shotFlashSize = (c.shotFlashSize + 2) % 3; save(); };
        indexed(r, {"Small", "Arcade", "Large"}, [&c]() { return std::clamp(c.shotFlashSize, 0, 2); },
                [&c, save](int k) { c.shotFlashSize = k; save(); });
        r.push_back({"Blood Particles", [&c]() { return onOff(c.bloodParticles); },
                     [&c, save]() { c.bloodParticles = !c.bloodParticles; save(); },
                     "The blood spray and bursts where shots hit (draw only; the blood marks stay)"});
        // fxux (user 2026-11-03: "Hit Marks and Transparency are broken and bad UX"): the two see-through settings side
        // by side in the same words: "Arcade Dots" (the arcade's stipple: half the pixels, or a dot pattern by the
        // cover) and "Smooth" (no dots). Hit Marks (bugs1 #35): the 2D marks when a player is hit. With the PC models
        // its first choice is the PC's own solid mark pictures ("Solid", not dots)
        {
            auto setM = [&c, save](int k) { c.clearMarks = k != 0; save(); };
            r.push_back({"Hit Marks", [&c]() { return std::string(c.clearMarks ? "Smooth" : c.models == 1 ? "Solid" : "Arcade Dots"); },
                         [&c, save]() { c.clearMarks = !c.clearMarks; save(); },
                         "The blood and claw marks on the screen when you are hit: Arcade Dots (as the arcade; Solid with the PC "
                         "models) or Smooth (evenly see-through, as the 1998 PC's Direct3D)"});
            r.back().clickBack = r.back().click;
            indexed(r, {c.models == 1 ? "Solid" : "Arcade Dots", "Smooth"}, [&c]() { return c.clearMarks ? 1 : 0; }, setM);
            previewed(r, h, "marks");
            r.back().previewLook = {c.models == 1 ? "Solid Mark" : "Dotted Edge", c.models == 1 ? "See-through" : "Smooth Edge"};   // (relfix2)
        }
        // team (2026-11-03; a trailer comment asked for the emulator's "mesh transparency"): the see-through texels'
        // edges (blood splatters, floor stains, water, the creatures' wounds) stippled by their cover in a screen-door
        // pattern like the Model 2's checker polygons (Arcade Dots, launcher.ini transparency=2), cut at half cover with
        // the solid texels' colour (Smooth, 1), or cut with the transparent texels' colour in the mix (Smooth, Dark
        // Edges, 0: the look before the setting). Auto (3, the default): Arcade Dots with the arcade models. fxux: the
        // list in the order Auto, Arcade Dots, Smooth, Dark Edges; the PC models have no partly covered texels (colour
        // key, point sampling: sharp edges, as the 1998 PC): grey there, with why
        {
            static const int kOrder[4] = {3, 2, 1, 0};   // (the list's choices -> launcher.ini values)
            auto at = [&c]() { return 3 - std::clamp(c.transparency, 0, 3); };
            auto setT = [&c, save](int k) { c.transparency = kOrder[std::clamp(k, 0, 3)]; save(); };
            r.push_back({"Transparency", [&c]() {
                             static const char* const kName[4] = {"Smooth, Dark Edges", "Smooth", "Arcade Dots", "Auto: Arcade Dots"};
                             return std::string(c.models == 1 ? "PC: Sharp Edges" : kName[std::clamp(c.transparency, 0, 3)]);
                         },
                         [at, setT]() { setT((at() + 1) % 4); },
                         "The see-through edges of blood and water in the 3D: Arcade Dots (a dot pattern, as the arcade), Smooth, "
                         "or Smooth, Dark Edges (the old look). Auto: Arcade Dots"});
            r.back().clickBack = [at, setT]() { setT((at() + 3) % 4); };
            indexed(r, {"Auto", "Arcade Dots", "Smooth", "Smooth, Dark Edges"}, at, setT);
            r.back().off = [&c]() {
                return c.models == 1 ? std::string("The PC models' blood and water have sharp edges (as the 1998 PC): this setting is for the arcade models")
                                     : std::string();
            };
            previewed(r, h, "transp");
            r.back().previewList = {1, 2, 3};   // (Arcade Dots, Smooth, Dark Edges side by side; Auto: Arcade Dots)
            r.back().previewLook = {"Dotted Edge", "Dotted Edge", "Smooth Edge", "Dark Edge"};   // (relfix2)
        }
        // angle (render/gl_backend.h): OpenGL 3.3, or DirectX through ANGLE for older graphics; at the next start
        {
            static const char* const kRenderers[] = {"Auto", "OpenGL", "DirectX (ANGLE)"};
            auto setR = [&c, save](int k) { c.renderer = std::clamp(k, 0, 2); save(); };
            r.push_back({"Renderer", [&c]() { return std::string(kRenderers[std::clamp(c.renderer, 0, 2)]); },
                         [&c, setR]() { setR((c.renderer + 1) % 3); },
                         "Auto: OpenGL where the graphics driver offers OpenGL 3.3, else DirectX (ANGLE, for older graphics). "
                         "Applies at the next start (now: " + (gl::backendInUse().empty() ? std::string("OpenGL") : gl::backendInUse()) + ")"});
            r.back().clickBack = [&c, setR]() { setR((c.renderer + 2) % 3); };
            indexed(r, {"Auto", "OpenGL", "DirectX (ANGLE)"}, [&c]() { return std::clamp(c.renderer, 0, 2); }, setR);
            r.back().off = []() { return gl::angleAvailable() ? std::string() : std::string("DirectX (ANGLE) is the Windows package's (libGLESv2.dll beside the game)"); };
        }
        // depthopt (user 2026-10-27): no Draw Depth row (clipfix's): with the arcade models Arcade Sort is the arcade's
        // own picture and the Depth Buffer only adds glitches. launcher.ini drawdepth= and --draw-depth stay (advanced,
        // docs/modding.md); a mod's own models / pictures pick theirs (mod.ini depth =, assets/mods.h)
        // gamma (render/gamma.h, GitHub issue #23 "the game is too dark"): a power curve over the whole picture, 0.60 -
        // 2.00 in steps of 0.05 as a bar (0 .. 140 over the 0.60 floor); menu.cfg + save only: the frames pick it up
        // (the menu's own frames too: the change shows at once)
        // polish (user 2026-11-03): two of them, Game Gamma (the play: launcher.ini gamma=, --gamma) and Menu Gamma (the
        // menus, the Gallery, the front-end screens: menugamma=, --menu-gamma)
        for (int which = 0; which < 2; ++which) {
            int* const g = which == 0 ? &c.gamma : &c.menuGamma;
            auto text = [](int v) { char b[8]; return std::string(gammaText(v, b)); };
            auto setG = [g, save](int v) { *g = std::clamp(v, int(kGammaMin), int(kGammaMax)); save(); };
            r.push_back({which == 0 ? "Game Gamma" : "Menu Gamma", [g, text]() { return text(*g); },
                         [g, setG]() { setG(*g >= kGammaMax ? kGammaMin : *g + kGammaStep); },
                         which == 0 ? "The play's picture: brighter dark tones above 1.00 (the original), darker below; black stays black. "
                                      "The cabinets looked brighter: try 1.30 to 1.60"
                                    : "The menus, the Gallery and the other screens outside the play: brighter above 1.00 (the original), "
                                      "darker below"});
            r.back().clickBack = [g, setG]() { setG(*g <= kGammaMin ? kGammaMax : *g - kGammaStep); };
            constexpr int n = (kGammaMax - kGammaMin) / kGammaStep + 1;
            indexed(r, namesOf(n, [text](int i) { return text(kGammaMin + i * kGammaStep); }),
                    [g]() { return (*g - kGammaMin) % kGammaStep == 0 ? (*g - kGammaMin) / kGammaStep : -1; },
                    [setG](int k) { setG(kGammaMin + k * kGammaStep); });
            r.back().barGet = [g]() { return *g - kGammaMin; };
            r.back().barSet = [setG](int v) { setG(kGammaMin + (v + kGammaStep / 2) / kGammaStep * kGammaStep); };
            r.back().barMax = kGammaMax - kGammaMin;
            r.back().barStep = kGammaStep;
        }
        // bugs4 (GitHub #23, render/gamma.h kBlack*): the arcade picture's black point in MAME's output curve, 64 (MAME's,
        // the default) down to 0 in steps of 4, as a bar; menu.cfg + save only (the frames pick it up, the live
        // background shows it at once). The PC models have no such curve: grey there
        {
            auto setB = [&c, save](int v) { c.blackLevel = std::clamp(v, int(kBlackMin), int(kBlackMax)); save(); };
            r.push_back({"Black Level", [&c]() { return std::to_string(c.blackLevel); },
                         [&c, setB]() { setB(c.blackLevel >= kBlackMax ? kBlackMin : c.blackLevel + kBlackStep); },
                         "The arcade picture's black point: 64 is MAME's (the original's deep shadows); lower brings the "
                         "detail in the dark areas back instead of turning it grey"});
            r.back().clickBack = [&c, setB]() { setB(c.blackLevel <= kBlackMin ? kBlackMax : c.blackLevel - kBlackStep); };
            constexpr int n = (kBlackMax - kBlackMin) / kBlackStep + 1;
            indexed(r, namesOf(n, [](int i) { return std::to_string(kBlackMin + i * kBlackStep); }),
                    [&c]() { return (c.blackLevel - kBlackMin) % kBlackStep == 0 ? (c.blackLevel - kBlackMin) / kBlackStep : -1; },
                    [setB](int k) { setB(kBlackMin + k * kBlackStep); });
            r.back().barGet = [&c]() { return c.blackLevel - kBlackMin; };
            r.back().barSet = [setB](int v) { setB(kBlackMin + (v + kBlackStep / 2) / kBlackStep * kBlackStep); };
            r.back().barMax = kBlackMax - kBlackMin;
            r.back().barStep = kBlackStep;
            r.back().off = [&c]() { return c.models == 1 ? std::string("The arcade models only (the PC models have no black level)") : std::string(); };
        }
        // crt (render/crt.h, worker "crt"): the preset here, the rest on its page; menu.cfg + save only (the frames
        // pick cfg.crt up)
        r.push_back({"CRT Filter", [&c]() { return std::string(crtPresetName(c.crt.preset)); },
                     [&c, save]() { c.crt.preset = (c.crt.preset + 1) % kCrtPresets; save(); },
                     "The CRT look: Off, Arcade Monitor, Consumer TV, Sharp Scanlines or Custom"});
        listed(r, namesOf(kCrtPresets, [](int i) { return std::string(crtPresetName(i)); }));
        r.push_back({"CRT Settings", []() { return page("Open"); }, [h]() { if (h.crtPage) h.crtPage(); },
                     "The CRT filter's own page: the Custom preset's scanlines, mask, curvature, bloom, brightness"});
        // menufb (user 2026-10-26: "clicking crosshairs takes them to a new page / firing range"): every player's own
        // crosshair on the Firing Range page (menuRangeRows), tried out on its targets
        r.push_back({"Crosshairs", []() { return page("Firing Range"); }, [h]() { if (h.rangePage) h.rangePage(); },
                     "Each player's crosshair (style, color, size, thickness), tried out on a firing range"});
        // gunfb (a light-gun player 2026-11-03): every crosshair off at once, for light guns (each player's own
        // Crosshair has Off too); the aim and the RELOAD prompts stay
        r.push_back({"Show Crosshairs", [&c]() { return onOff(c.showCrosshairs); },
                     [&c, save]() { c.showCrosshairs = !c.showCrosshairs; save(); },
                     "Off: no crosshairs drawn, as the arcade (for light guns); aiming and the prompts are unchanged"});
        break;
    case kCatAudio: {
        // (the rows in the order of the headings: Sound Effects Source under Sound, Music Source under Music)
        auto sourceRow = [&](bool music) {
            int* v = music ? &c.musicSource : &c.sfxSource;
            r.push_back({music ? "Music Source" : "Sound Effects Source",
                         [v]() { return std::string(*v == 1 ? "Arcade" : *v == 2 ? "PC" : "Auto"); },
                         [v, save, h]() {
                             *v = (*v + 1) % 3;
                             save();
                             if (h.menuMusicChanged) h.menuMusicChanged();   // (GitHub #105: the menu song follows the source)
                         },
                         music ? "The music: Auto / Arcade = the arcade's sound board, PC = the 1998 PC port's CD tracks"
                               : "Sound effects and voices: Auto / Arcade = the arcade's sound board, PC = the 1998 PC port's sounds"});
            listed(r, {"Auto", "Arcade", "PC"});
        };
        sourceRow(false);
        // spanish (3lc3z4r's copy, 2026-11-06; docs/spanish.md): the Spanish release's dub in every mode (the arcade
        // board's voice lines too); offered when a Spanish PC copy is there (the PC game folder or data\pc_spanish)
        // spanish2 (user 2026-11-06): Auto (the default) follows the language: the Spanish dub with Espa\xC3\xB1ol;
        // English / Spanish: always that one (voice= 0 Auto, 1 Spanish, 2 English)
        r.push_back({"Voice", [&c]() { return std::string(c.voice == 1 ? "Spanish (Spain)" : c.voice == 2 ? "English" : "Auto"); },
                     [&c, save, h]() {
                         c.voice = c.voice == 0 ? 2 : c.voice == 2 ? 1 : 0;
                         save();
                     },
                     "The voices: Auto (the Spanish dub with the language Espa\xC3\xB1ol, else English), English, or the Spanish dub (Castilian Spanish, Spain) of your Spanish PC copy, in every mode"});
        listed(r, {"Auto", "English", "Spanish (Spain)"});
        r.back().off = [h]() {
            return !(h.spanishVoices && h.spanishVoices())
                       ? std::string("The Spanish voices need your Spanish PC copy (the setup's Extras page: Options > System > Repair / Change Files)")
                       : std::string();
        };
        // spanish: the reload voice off, as the Spanish release (a light-gun / accessibility choice), any language
        r.push_back({"Reload Voice", [&c]() { return onOff(c.reloadVoice); }, [&c, save]() { c.reloadVoice = !c.reloadVoice; save(); },
                     "Off: no \"Reload!\" voice when you fire an empty gun (as the Spanish PC release); the RELOAD sign stays"});
        // sound2 (user 2026-11-09: players compare): the arcade sound chip's accuracy fixes on (Accurate) or MAME's own
        r.push_back({"Sound Chip", [&c]() { return std::string(c.soundChip == 1 ? "MAME" : "Accurate"); },
                     [&c, save]() { c.soundChip = c.soundChip == 1 ? 0 : 1; save(); },
                     "The arcade sound chip (with Arcade sound): Accurate (timing, FM and envelopes closer to the real board) or MAME (as before). Tell us which sounds right"});
        listed(r, {"Accurate", "MAME"});
        // (uxpolish: the volumes named as on Options, each beside its switch; the music's rows grey while it is off)
        r.push_back({"Sound Effects Volume", [&c]() { return std::to_string(c.sfxVolume) + "%"; },
                     [&c, save]() { c.sfxVolume = c.sfxVolume >= 100 ? 0 : c.sfxVolume / 5 * 5 + 5; save(); },
                     "The sound effects' volume in steps of 5%, after 100%: 0% (the Sound Effects slider on Options)"});
        volumeList(r, c.sfxVolume, save);
        r.push_back({"Music", [&c]() { return onOff(c.music); }, [&c, save]() { c.music = !c.music; save(); },
                     "The music on or off (the sound effects stay on)"});
        r.push_back({"Music Volume", [&c]() { return std::to_string(c.musicVolume) + "%"; },
                     [&c, save]() { c.musicVolume = c.musicVolume >= 100 ? 0 : c.musicVolume / 5 * 5 + 5; save(); },
                     "The music's volume in steps of 5%, after 100%: 0% (the Music slider on Options)"});
        volumeList(r, c.musicVolume, save);
        r.back().off = [&c]() { return c.music ? std::string() : std::string("The music is off (Music above)"); };
        sourceRow(true);
        r.back().off = [&c]() { return c.music ? std::string() : std::string("The music is off (Music above)"); };
        // (Menu Music is the first of them: the same picker since 2026-12-27)
        menuSongPickRows(r, c, h);
        break;
    }
    case kCatControls:
        // pads: each player's input (a gamepad: its Controller page; a light gun: F9 in the game calibrates)
        // (uxpolish: a light gun is experimental: the tag while one is chosen)
        r.push_back({"Player 1 Input", [&c]() { return std::string(c.p1Input == 2 ? "Gamepad" : c.p1Input == 3 ? "Light Gun" : "Mouse"); },
                     [&c, save]() { c.p1Input = c.p1Input == 0 ? 2 : c.p1Input == 2 ? 3 : 0; save(); },
                     "Player 1 aims with the mouse, a gamepad or a light gun (Experimental)"});
        listed(r, {"Mouse", "Gamepad", "Light Gun"});
        experimental(r, [&c]() { return c.p1Input == 3; });
        r.push_back({"Player 2 Input", [&c]() {
                         static const char* const k[4] = {"Mouse 2", "Keyboard", "Gamepad", "Light Gun"};
                         return std::string(k[std::clamp(c.p2Input, 0, 3)]);
                     },
                     [&c, save]() { c.p2Input = (c.p2Input + 1) % 4; save(); },
                     "Player 2: a second mouse, the keyboard, a gamepad or a light gun (the keys always work)"});
        listed(r, {"Mouse 2", "Keyboard", "Gamepad", "Light Gun"});
        experimental(r, [&c]() { return c.p2Input == 3; });
        // the experimental 4P mode (Players 3 / 4, docs/coop4.md): players 3 / 4's input (a gamepad each by default)
        // (1 = the keyboard only; its keys always work: player 3 W A S D / F / R / 3, player 4 I J K L / H / Y / 4)
        for (int p = 2; p < 4; ++p) {
            int& in = p == 2 ? c.p3Input : c.p4Input;
            r.push_back({"Player " + std::to_string(p + 1) + " Input (4P)", [&in, p]() {
                             const char* const k[4] = {p == 2 ? "Mouse 3" : "Mouse 4", "Keyboard", "Gamepad", "Light Gun"};
                             return std::string(k[std::clamp(in, 0, 3)]);
                         },
                         [&in, save]() { in = in == 2 ? 3 : in == 3 ? 0 : in == 0 ? 1 : 2; save(); },
                         p == 2 ? "Player 3 (4 players mode): a gamepad, a light gun, a mouse or the keyboard (W A S D aim, F fire, R reload, 3 start; Keys & Buttons)"
                                : "Player 4 (4 players mode): a gamepad, a light gun, a mouse or the keyboard (I J K L aim, H fire, Y reload, 4 start; Keys & Buttons)"});
            listed(r, {p == 2 ? "Mouse 3" : "Mouse 4", "Keyboard", "Gamepad", "Light Gun"});
            experimental(r);
        }
        // keybind (game/keybinds.h): every player's keyboard keys and gamepad buttons (uxpolish: right under the
        // inputs, before the per-player controller pages; its value says it opens a page, as every page row's does)
        r.push_back({"Keys & Buttons", []() { return page("Rebind"); }, [h]() { if (h.bindPage) h.bindPage(); },
                     "Change any player's keyboard keys and gamepad buttons (fire, reload, start, pause, aim)"});
        // padglyphs: whose buttons the prompts show (Auto: each pad its own model's, the keys after a key; else one
        // model's icons on any pad, or the keyboard's always)
        {
            r.push_back({"Button Icons", [&c]() { return std::string(kButtonIconNames[std::clamp(c.padPrompts, 0, 14)]); },
                         [&c, save]() { c.padPrompts = (c.padPrompts + 1) % 15; save(); },
                         "The buttons the menus and hints show. Auto: your controller's own (the keys after you type)"});
            indexed(r, std::vector<std::string>(kButtonIconNames, kButtonIconNames + 15), [&c]() { return std::clamp(c.padPrompts, 0, 14); },
                    [&c, save](int k) { c.padPrompts = k; save(); });
            r.back().clickBack = [&c, save]() { c.padPrompts = (c.padPrompts + 14) % 15; save(); };
            // the prompts' look: Xelu's icons (grey buttons, coloured letters), Kenney's (white), Simple (drawn caps)
            static const char* const kS[3] = {"Xelu", "Kenney", "Simple"};
            // padfix (user 2026-10-30: "There are no Xelu Switch 2 icons; if they don't exist the player should know"):
            // the styles without icons for the pad shown now (Button Icons' model, else the pad used last) are grey in
            // the list, and the help line says which one is drawn instead (Xelu -> Kenney -> Simple)
            int fam = promptChoiceStyle(c.padPrompts);
            if (fam == 0 && h.promptStyleNow) fam = h.promptStyleNow();
            std::string styleHelp = "The button pictures: Xelu's or Kenney's prompts (free CC0 packs), or Simple drawn keys";
            if (const int bs = std::clamp(c.buttonStyle, 0, 2); fam > 0 && !packHasIcons(bs, fam)) {
                const int used = packFor(bs, fam);
                styleHelp = std::string("No ") + kS[bs] + " icons for " + padStyleName(fam) + ": " +
                            (used == kPackKenney ? "Kenney's are shown" : "simple drawn buttons are shown");
            }
            // relmenu (user 2026-10-30: with Switch 2 / GameCube icons the row still said Xelu, and the menu could get
            // stuck until Reset to Defaults): the row shows the style really drawn (Xelu -> Kenney -> Simple), the steps
            // and the list go only through the styles this pad has, from the one shown
            // (the pad family read each time: Button Icons changed on this page counts at once)
            auto famNow = [&c, h]() {
                const int f = promptChoiceStyle(c.padPrompts);
                return f == 0 && h.promptStyleNow ? h.promptStyleNow() : f;
            };
            auto shown = [&c, famNow]() {
                const int bs = std::clamp(c.buttonStyle, 0, 2), f = famNow();
                return f > 0 ? packFor(bs, f) : bs;
            };
            auto stepStyle = [&c, save, famNow, shown](int dir) {
                const int f = famNow();
                int k = shown();
                for (int g = 0; g < 3; ++g) {
                    k = (k + dir + 3) % 3;
                    if (f <= 0 || packHasIcons(k, f))
                        break;
                }
                c.buttonStyle = k;
                save();
            };
            r.push_back({"Button Style", [shown]() { return std::string(kS[shown()]); }, [stepStyle]() { stepStyle(1); }, styleHelp});
            indexed(r, {"Xelu", "Kenney", "Simple"}, shown, [&c, save, famNow](int k) {
                const int f = famNow();
                if (f > 0 && !packHasIcons(k, f)) return;   // (a grey style: not picked)
                c.buttonStyle = k;
                save();
            });
            r.back().clickBack = [stepStyle]() { stepStyle(-1); };
            r.back().choiceOff = [famNow](int k) { const int f = famNow(); return f > 0 && !packHasIcons(k, f); };
            // menus3 (user 2026-10-28: "I personally liked the normal version better"): the light rim round Xelu's icons
            r.push_back({"Icon Outline", [&c]() { return std::string(c.iconOutline ? "On" : "Off"); },
                         [&c, save]() { c.iconOutline = !c.iconOutline; save(); },
                         "Xelu's button icons with a thin light rim, brighter on the dark red menus. Off: as Xelu drew them"});
            listed(r, {"Off", "On"});
            r.back().off = [shown]() { return shown() == 0 ? std::string() : std::string("Only for the Xelu button style"); };
            // the menus' bone hand from player 1's pad (menu_cursor.h): the touchpad, the gyro, their speed
            r.push_back({"Touchpad Cursor", [&c]() { return std::string(c.touchCursor ? "On" : "Off"); },
                         [&c, save]() { c.touchCursor = !c.touchCursor; save(); },
                         "In the menus, a DualSense / DualShock 4 touchpad moves the hand like a laptop's; its click clicks"});
            listed(r, {"Off", "On"});
            static const char* const kG[3] = {"Off", "While Holding ZL / L2 / LT", "Always"};
            r.push_back({"Gyro Cursor", [&c]() { return std::string(kG[std::clamp(c.gyroCursor, 0, 2)]); },
                         [&c, save]() { c.gyroCursor = (c.gyroCursor + 1) % 3; save(); },
                         "In the menus, tilt a pad with a gyro (Switch, Joy-Con, DualSense, DualShock 4, Steam Deck) to move the hand"});
            indexed(r, {"Off", "While Holding ZL / L2 / LT", "Always"}, [&c]() { return std::clamp(c.gyroCursor, 0, 2); },
                    [&c, save](int k) { c.gyroCursor = k; save(); });
            r.back().clickBack = [&c, save]() { c.gyroCursor = (c.gyroCursor + 2) % 3; save(); };
            // GitHub #36: the touchpad's and the gyro's cursor speed apart (was one Cursor Speed for both; the sticks /
            // d-pad move the menus' selection, not the hand). sens36: each its own % (100 %: the old speed 5), a bar
            using L = LaunchConfig;
            auto cursorSens = [&r, save](const char* name, int& v, const char* help) {
                static constexpr int lo = L::kCursorSensLo, hi = L::kCursorSensHi, st = L::kCursorSensStep;
                r.push_back({name, [&v]() { return std::to_string(std::clamp(v, lo, hi)) + "%"; },
                             [&v, save]() { v = v >= hi ? lo : std::min(hi, (v / st + 1) * st); save(); }, help});
                indexed(r, namesOf((hi - lo) / st + 1, [](int i) { return std::to_string(lo + i * st) + "%"; }),
                        [&v]() { return (std::clamp(v, lo, hi) - lo) / st; }, [&v, save](int k) { v = lo + k * st; save(); });
                r.back().clickBack = [&v, save]() { v = v <= lo ? hi : std::max(lo, ((v + st - 1) / st - 1) * st); save(); };
                r.back().barGet = [&v]() { return std::clamp(v, lo, hi); };
                r.back().barSet = [&v, save](int n) { v = std::clamp((n + st / 2) / st * st, lo, hi); save(); };
                r.back().barMax = hi;
            };
            cursorSens("Touchpad Cursor Sensitivity", c.touchCursorSens, "How fast the touchpad moves the hand in the menus");
            cursorSens("Gyro Cursor Sensitivity", c.gyroCursorSens, "How fast tilting a pad with a gyro moves the hand in the menus");
        }
        // GitHub #36: players 1 / 2's mouse sensitivity (100 %: the desktop cursor's own speed, as before)
        for (int p = 0; p < 2; ++p) {
            int& v = c.mouseSens[p];
            r.push_back({"Mouse Sensitivity: Player " + std::to_string(p + 1), [&v]() { return std::to_string(std::clamp(v, 5, 20) * 10) + "%"; },
                         [&v, save]() { v = v >= 20 ? 5 : std::max(5, v + 1); save(); },
                         "How fast player " + std::to_string(p + 1) + "'s mouse moves the crosshair. 100%: the desktop cursor's speed"});
            indexed(r, namesOf(16, [](int i) { return std::to_string((i + 5) * 10) + "%"; }), [&v]() { return std::clamp(v, 5, 20) - 5; },
                    [&v, save](int k) { v = k + 5; save(); });
            r.back().clickBack = [&v, save]() { v = v <= 5 ? 20 : std::min(20, v - 1); save(); };
            r.back().barGet = [&v]() { return std::clamp(v, 5, 20) * 10; };
            r.back().barSet = [&v, save](int n) { v = std::clamp((n + 5) / 10, 5, 20); save(); };
            r.back().barMax = 200;
        }
        // (padfix's Aim Sensitivity: Player 1-4 rows are gone, sens36 / GitHub #36: a master speed over the sticks, the
        // gyro and the trackpad doubled them by accident; each input's own speed is on the player's Controller page)
        for (int p = 0; p < 4; ++p) {
            r.push_back({"Controller: Player " + std::to_string(p + 1) + (p >= 2 ? " (4P)" : ""), []() { return page("Settings"); },
                         [h, p]() { if (h.padPage) h.padPage(p); },
                         "Player " + std::to_string(p + 1) + "'s gamepad: style, aiming, triggers, vibration" +
                             (p >= 2 ? std::string(" (4 players mode)") : std::string())});
            if (p >= 2) experimental(r);
        }
        // padpass: every seat's light gun (players 3 / 4 were missing), the gun's kind and its screen aids, and the
        // calibration from the menu (before: F9 in the game only)
        // ipolish (Light Guns: Assign): which gun / mouse is whose seat (before: the order first used only)
        // Keep Wii Remote setup beside Light Guns under Controls: it is a separate native HID input path,
        // but shares the frontend category and does not replace mouse/light-gun configuration.
        r.push_back({"Wii Remotes", []() { return page("Configure"); }, [h]() { if (h.wiimotePage) h.wiimotePage(); },
                     "Connect native Bluetooth Wii Remotes, check IR tracking and calibrate each player's aim"});
        experimental(r);
        r.push_back({"Light Guns", []() { return page("Assign"); }, [h]() { if (h.gunPage) h.gunPage(); },
                     "Give each player their own light gun or mouse: pull its trigger when the player's row waits"});
        experimental(r);
        for (int p = 0; p < 4; ++p)
            lightGunRow(r, "Light Gun: Player " + std::to_string(p + 1) + (p >= 2 ? " (4P)" : ""), c.gunCal[p], save);
        r.push_back({"Light Gun Type", [&c]() {
                         static const char* const k[3] = {"IR / Mouse Mode", "Sinden", "CRT Gun"};
                         return std::string(k[std::clamp(c.gunKind, 0, 2)]);
                     },
                     [&c, save]() { c.gunKind = (c.gunKind + 1) % 3; save(); },
                     "IR / Mouse Mode: Gun4IR, AimTrak, a Wii Remote (no flash needed). Sinden: a white border. CRT Gun: the arcade's shot flash"});
        indexed(r, {"IR / Mouse Mode", "Sinden", "CRT Gun"}, [&c]() { return std::clamp(c.gunKind, 0, 2); },
                [&c, save](int k) { c.gunKind = k; save(); });
        r.back().clickBack = [&c, save]() { c.gunKind = (c.gunKind + 2) % 3; save(); };
        experimental(r);
#ifdef _WIN32   // GitHub #115 (game/gun_feedback.h)
        r.push_back({"Light Gun Feedback", [&c]() { return std::string(c.gunFeedback == 1 ? "RS3 Reaper" : "Off"); },
                     [&c, save]() { c.gunFeedback = c.gunFeedback == 1 ? 0 : 1; save(); },
                     "Recoil on every shot, the slide locked when empty, the ammo LEDs and a rumble when hit. RS3 Reaper: over its COM port, found by itself"});
        indexed(r, {"Off", "RS3 Reaper"}, [&c]() { return std::clamp(c.gunFeedback, 0, 1); }, [&c, save](int k) { c.gunFeedback = k; save(); });
#endif
        r.push_back({"Shot Flash", [&c]() {
                         static const char* const k[3] = {"Auto", "Off", "On"};
                         return std::string(k[std::clamp(c.gunFlash, 0, 2)]) + (c.gunFlash == 0 ? (gunFlashOn(c) ? " (On)" : " (Off)") : "");
                     },
                     [&c, save]() { c.gunFlash = (c.gunFlash + 1) % 3; save(); },
                     "WARNING: flashing may cause seizures. The whole screen white for 4 frames on every shot, as the arcade did for its CRT guns. Auto: on for a CRT gun"});
        indexed(r, {"Auto", "Off", "On"}, [&c]() { return std::clamp(c.gunFlash, 0, 2); }, [&c, save](int k) { c.gunFlash = k; save(); });
        r.back().clickBack = [&c, save]() { c.gunFlash = (c.gunFlash + 2) % 3; save(); };
        experimental(r);
        r.push_back({"Gun Border", [&c]() {
                         static const char* const k[5] = {"Auto", "Off", "Thin", "Medium", "Thick"};
                         return std::string(k[std::clamp(c.gunBorder, 0, 4)]) + (c.gunBorder == 0 ? (gunBorderPx(c, 1080) ? " (On)" : " (Off)") : "");
                     },
                     [&c, save]() { c.gunBorder = (c.gunBorder + 1) % 5; save(); },
                     "A white frame round the screen for a Sinden gun to find the screen by (menus and play). Auto: on for a Sinden"});
        indexed(r, {"Auto", "Off", "Thin", "Medium", "Thick"}, [&c]() { return std::clamp(c.gunBorder, 0, 4); },
                [&c, save](int k) { c.gunBorder = k; save(); });
        r.back().clickBack = [&c, save]() { c.gunBorder = (c.gunBorder + 4) % 5; save(); };
        experimental(r);
        r.push_back({"Calibrate Light Guns", [&c]() { return std::string(c.calibrateNext ? "At Next Start" : "Off"); },
                     [&c]() { c.calibrateNext = !c.calibrateNext; },
                     "The next game starts with the calibration: shoot the two targets with each gun (also F9 in the game; Shift+F9 while shooting)"});
        r.back().off = [&c]() {
            return lightGunInPlay(c) ? std::string() : std::string("No player's input is a light gun (Player 1-4 Input above)");
        };
        experimental(r);
        break;
    case kCatGameplay:
        // (uxpolish: the play's own settings first, then the co-op ones, then the attract; "Blood Color" as the PC's
        // Options row spells it; the experimental ones tagged)
        r.push_back({"Blood Color", [&c]() {
                         static const char* const k[6] = {"Red", "Green", "Blue", "Purple", "Yellow", "Custom"};
                         return std::string(k[std::clamp(c.blood, 0, 5)]);
                     },
                     [&c, save]() { c.blood = (c.blood + 1) % 6; save(); },
                     packblood::creature().on ? "The blood color of HOTD1's creatures (a pack's: its Creature Blood); Custom: the bars below"
                                              : "The blood's color; Custom (Experimental): your own color, the bars below"});
        listed(r, {"Red", "Green", "Blue", "Purple", "Yellow", "Custom"});
        previewed(r, h, "blood");
        experimental(r, [&c]() { return c.blood == 5; });
        // spanish2: the Spanish PC copy as the only PC game: its CD has red and green blood only
        if (c.models == 1 && isSpanishRelease(c.pc)) {
            const char* note = "Your PC game is the Spanish CD: it has red and green blood only (Blue / Purple / Yellow show red); add your US / EU PC copy for every color.";
            r.push_back({note, nullptr, nullptr, note});
            r.back().off = [note]() { return std::string(note); };
        }
        // menufb (user 2026-10-26: "for custom blood color, players should pick a color via rgb in the main menu and
        // they should know that it does not affect arcade textures currently"): red / green / blue bars and the colour
        {
            auto channel = [&c, save](std::vector<X>& rr, const char* name, int shift) {
                rr.push_back({name, [&c, shift]() { return std::to_string((c.bloodRgb >> shift) & 255); },
                              [&c, save, shift]() {
                                  const int v = (((c.bloodRgb >> shift) & 255) / 16 * 16 + 16) & 255;
                                  c.bloodRgb = (c.bloodRgb & ~(255 << shift)) | (v << shift);
                                  save();
                              },
                              "The custom blood color's amount of this color (0-255): drag the bar"});
                rr.back().clickBack = [&c, save, shift]() {
                    const int v = std::max(0, (((c.bloodRgb >> shift) & 255) + 15) / 16 * 16 - 16);
                    c.bloodRgb = (c.bloodRgb & ~(255 << shift)) | (v << shift);
                    save();
                };
                rr.back().barGet = [&c, shift]() { return (c.bloodRgb >> shift) & 255; };
                rr.back().barSet = [&c, save, shift](int v) {
                    c.bloodRgb = (c.bloodRgb & ~(255 << shift)) | (std::clamp(v, 0, 255) << shift);
                    save();
                };
                rr.back().barMax = 255, rr.back().barStep = 1;
                rr.back().off = [&c]() { return c.blood == 5 ? std::string() : std::string("Choose Blood Color: Custom first"); };
            };
            channel(r, "Custom Red", 16);
            channel(r, "Custom Green", 8);
            channel(r, "Custom Blue", 0);
            r.push_back({"Custom Color", [&c]() {
                             char b[16];
                             std::snprintf(b, sizeof b, "#%06X", unsigned(c.bloodRgb & 0xFFFFFF));
                             return std::string(b);
                         },
                         [&c, save]() { c.blood = 5; save(); },
                         "Your blood color (Experimental), from the bars above; the arcade models' own textures keep theirs for now"});
            r.back().swatch = [&c]() { return uint32_t(c.bloodRgb & 0xFFFFFF); };
            r.back().off = [&c]() { return c.blood == 5 ? std::string() : std::string("Choose Blood Color: Custom first"); };
            // (the note the player should see without hovering: a grey line of its own)
            r.push_back({"Arcade textures keep their color for now", nullptr, nullptr,
                         "The custom blood color does not change the arcade models' own textures yet"});
        }
        r.push_back({"Blood Color on Wounds", [&c]() { return onOff(bloodwounds::on(c)); },
                     [&c, save]() { c.bloodWounds = bloodwounds::on(c) ? 0 : 1; save(); },
                     "On: wounds and gore take the blood color too. Off: as in the original HOTD1, only the sprays and pools change"});
        r.back().off = [&c]() { return c.blood > 0 && c.models != 1 ? std::string() : std::string(c.models == 1 ? "Arcade models only" : "Choose a Blood Color other than Red first"); };
        {   // Menu Color (user 2026-12-23): the menus' red, apart from the blood; Custom: its bars under it
            r.push_back({"Menu Color", [&c]() {
                             static const char* const k[6] = {"Red", "Green", "Blue", "Purple", "Yellow", "Custom"};
                             return std::string(k[std::clamp(c.menuColor, 0, 5)]);
                         },
                         [&c, save]() { c.menuColor = (c.menuColor + 1) % 6; save(); },
                         "The color of the menus' red parts; the blood keeps its own (Blood Color)"});
            listed(r, {"Red", "Green", "Blue", "Purple", "Yellow", "Custom"});
            static const struct { const char* name; int shift; } kBars[3] = {{"Menu Color: Red", 16}, {"Menu Color: Green", 8}, {"Menu Color: Blue", 0}};
            const auto off = [&c]() { return c.menuColor == 5 ? std::string() : std::string("Choose Menu Color: Custom first"); };
            for (const auto& b : kBars) {
                const int shift = b.shift;
                const auto put = [&c, save, shift](int v) {
                    c.menuColorRgb = (c.menuColorRgb & ~(255 << shift)) | (std::clamp(v, 0, 255) << shift);
                    save();
                };
                const auto get = [&c, shift]() { return (c.menuColorRgb >> shift) & 255; };
                r.push_back({b.name, [get]() { return std::to_string(get()); }, [get, put]() { put((get() / 16 * 16 + 16) & 255); },
                             "The color of the menus' red parts; the blood keeps its own (Blood Color)"});
                r.back().clickBack = [get, put]() { put(std::max(0, (get() + 15) / 16 * 16 - 16)); };
                r.back().barGet = get, r.back().barSet = put;
                r.back().barMax = 255, r.back().barStep = 1;
                r.back().off = off;
            }
        }
        // GitHub #30 (user 2026-11-03): the lives a player starts with and the most a life up / a chapter's bonus brings,
        // two settings (game/lives.h; the arcade's operator menu sets them as one of 12 pairs; the default 3 up to 5)
        {
            const auto setLives = [&c, save](int s, int m) { c.lives = livesCode(s, m); save(); };
            r.push_back({"Starting Lives", [&c]() { return std::to_string(livesStartOf(c.lives)); },
                         [&c, setLives]() { const int s = livesStartOf(c.lives) % kLivesCap + 1; setLives(s, std::max(s, livesMostOf(c.lives))); },
                         "The lives each player starts with (and gets again with a continue): every player, 3P / 4P too"});
            indexed(r, namesOf(kLivesCap, [](int i) { return std::to_string(i + 1); }), [&c]() { return livesStartOf(c.lives) - 1; },
                    [&c, setLives](int k) { setLives(k + 1, std::max(k + 1, livesMostOf(c.lives))); });
            r.back().clickBack = [&c, setLives]() {
                const int s = (livesStartOf(c.lives) + kLivesCap - 2) % kLivesCap + 1;
                setLives(s, std::max(s, livesMostOf(c.lives)));
            };
            r.push_back({"Max Lives", [&c]() { return std::to_string(livesMostOf(c.lives)); },
                         [&c, setLives]() { const int m = livesMostOf(c.lives) % kLivesCap + 1; setLives(std::min(m, livesStartOf(c.lives)), m); },
                         "The most lives a player can have: life-ups and a chapter's bonus stop there (the arcade's default: 5)"});
            indexed(r, namesOf(kLivesCap, [](int i) { return std::to_string(i + 1); }), [&c]() { return livesMostOf(c.lives) - 1; },
                    [&c, setLives](int k) { setLives(std::min(k + 1, livesStartOf(c.lives)), k + 1); });
            r.back().clickBack = [&c, setLives]() {
                const int m = (livesMostOf(c.lives) + kLivesCap - 2) % kLivesCap + 1;
                setLives(std::min(m, livesStartOf(c.lives)), m);
            };
        }
        // GitHub #65: Shot Damage (port/shot_damage.h)
        {
            static const int k[] = {25, 50, 75, 100, 125, 150, 200, 300, 400};
            constexpr int n = int(sizeof k / sizeof *k);
            r.push_back({"Shot Damage", [&c]() { return std::to_string(c.shotDamage) + "%"; },
                         [&c, save]() {
                             int i = 0;
                             while (i < n && k[i] <= c.shotDamage) ++i;
                             c.shotDamage = k[i % n];
                             save();
                         },
                         "Story and Horde: how hard your shots hit (100%: the arcade). Changed: no high scores. Online: the host's"});
            indexed(r, namesOf(n, [](int i) { return std::to_string(k[i]) + "%"; }),
                    [&c]() { for (int i = 0; i < n; ++i) if (k[i] == c.shotDamage) return i; return -1; },
                    [&c, save](int i) { c.shotDamage = k[i]; save(); });
            r.back().clickBack = [&c, save]() {
                int i = n - 1;
                while (i >= 0 && k[i] >= c.shotDamage) --i;
                c.shotDamage = k[i < 0 ? n - 1 : i];
                save();
            };
        }
        // GitHub #5 (user 2026-11-03: "Level retry ... like in the remake"): the pause's Retry Chapter and the game over's
        // question; the chapter from its start, each player's score and lives as the chapter began
        r.push_back({"Chapter Retry", [&c]() { return onOff(c.chapterRetry); }, [&c, save]() { c.chapterRetry = !c.chapterRetry; save(); },
                     "Pause and game over: Retry Chapter starts the chapter again, scores and lives as it began. Offline arcade games"});
        listed(r, {"Off", "On"});
        // GitHub #112: freeze / unfreeze a game with one key and no menu, so a light gun's shot cannot reach the pause's items
        r.push_back({"Freeze Key", [&c]() {
                         static const char* const k[5] = {"Off", "Pause / Break", "Scroll Lock", "F2", "F6"};
                         return std::string(k[std::clamp(c.freezeKey, 0, 4)]);
                     },
                     [&c, save]() { c.freezeKey = (c.freezeKey + 1) % 5; save(); },
                     "A key that freezes the game and lets it go on again, with no menu to hit by mistake (offline). Esc / P still open the pause"});
        indexed(r, {"Off", "Pause / Break", "Scroll Lock", "F2", "F6"}, [&c]() { return std::clamp(c.freezeKey, 0, 4); },
                [&c, save](int k) { c.freezeKey = k; save(); });
        r.push_back({"Auto Reload", [&c]() { return onOff(c.autoReload); }, [&c, save]() { c.autoReload = !c.autoReload; save(); },
                     "An empty gun reloads by itself (not in the originals): every player, 3P / 4P too; online the host's"});
        r.push_back({"Edge Reload", [&c]() { return onOff(c.edgeReload); }, [&c, save]() { c.edgeReload = !c.edgeReload; save(); },
                     "As The House of the Dead 2: moving the mouse crosshair onto the screen's edge reloads, no shot needed"});
        if (menuTouch) {   // mobile (docs/mobile.md): the touch screen's reload methods, independent
            r.push_back({"Touch: Off-screen Reload", [&c]() { return onOff(c.touchOffscreenReload); }, [&c, save]() { c.touchOffscreenReload = !c.touchOffscreenReload; save(); },
                         "A tap off the picture (the black bars) or a second finger reloads, as the arcade's off-screen shot. Off: a tap off the picture does nothing"});
            r.push_back({"Touch: Reload Button", [&c]() { return onOff(c.touchReloadButton); }, [&c, save]() { c.touchReloadButton = !c.touchReloadButton; save(); },
                         "A Reload button in the bottom right corner (never fires a shot)"});
            r.push_back({"Touch: Edge Reload", [&c]() { return onOff(c.touchEdgeReload); }, [&c, save]() { c.touchEdgeReload = !c.touchEdgeReload; save(); },
                         "As The House of the Dead 2's border reload: a tap on a thin strip along the left or right edge reloads instead of shooting"});
        }
        if (!menuQuest)   // (questui: the Quest's are on Controls)
            vrRows(r, c, h);
        // skipfix (user 2026-10-27): the hold-to-skip of the cut-scenes the arcade cannot skip (main.cpp)
        // feat29 (user 2026-10-29: "Add Free Play in the settings"): the Cheat screen's Free-Play (THOTD.EXE 0xD5B35C,
        // launcher.ini freeplay=): PC Mode's continues never run out. Arcade games are free play already (no coins)
        r.push_back({"Free Play", [&c]() { return onOff(c.freePlay); }, [&c, save]() { c.freePlay = !c.freePlay; save(); },
                     "On: PC Mode's continues never run out (as the 1998 PC's Cheat screen). Arcade games are always free play"});
        // smallfix (user 2026-11-09): the cheats (game::cheats(): this run only, Off at every start, not in launcher.ini;
        // never online: grey while this PC hosts / joins, off in every online game; a game with one on: no high scores)
        {
            auto offline = []() {   // (user 2026-11-09: also greyed in a game's pause Settings)
                return cheats().online ? std::string("Cheats are never used online")
                       : cheats().inGame ? std::string("Change cheats from the main menu, before a game") : std::string();
            };
            r.push_back({"Invincibility", []() { return onOff(cheats().invincible); },
                         []() { if (!cheats().online && !cheats().inGame) cheats().invincible = !cheats().invincible; },
                         "Cheat: no hit takes a life. Off at every start, never online, no high scores while on"});
            r.back().off = offline;
            r.push_back({"Infinite Ammo", []() { return onOff(cheats().infiniteAmmo); },
                         []() { if (!cheats().online && !cheats().inGame) cheats().infiniteAmmo = !cheats().infiniteAmmo; },
                         "Cheat: the gun never runs out, every weapon. Off at every start, never online, no high scores while on"});
            r.back().off = offline;
        }
        r.push_back({"Hold to Skip Cut-scenes", [&c]() { return onOff(c.holdSkip); }, [&c, save]() { c.holdSkip = !c.holdSkip; save(); },
                     "Hold the trigger 2 s to skip a cut-scene the arcade cannot skip (black bars up): a red ring fills. Offline"});
        // vr141 (#80, user 2026-11-12): the players' crosshairs while a cut-scene plays (Hud::cutSights), flat and VR
        {
            static const char* const kCut[3] = {"Hide", "Subtle", "Show"};
            auto setCut = [&c, save](int k) { c.cutCross = std::clamp(k, 0, 2); save(); };
            r.push_back({"Cut-scene Crosshairs", [&c]() { return std::string(kCut[std::clamp(c.cutCross, 0, 2)]); },
                         [&c, setCut]() { setCut((c.cutCross + 1) % 3); },
                         "The crosshairs while a cut-scene plays. Hide: none. Subtle: small and faint. Show: as in play"});
            indexed(r, {"Hide", "Subtle", "Show"}, [&c]() { return std::clamp(c.cutCross, 0, 2); }, setCut);
        }
        r.push_back({"Attract Gore", [&c]() { return onOff(c.attractGore); },
                     [&c, save]() { c.attractGore = !c.attractGore; hotd::port::gAttractGore = c.attractGore; save(); },
                     "The attract demo's shots blow off heads and limbs, as in the 1998 PC version. Off: as the arcade (Revision A)"});
        // scoredisp (tip: RUNESA): the arcade's hidden score line, normally the title code (left gun x3, right gun x2)
        r.push_back({"Score Display", [&c]() { return onOff(c.scoreDisplay); }, [&c, save]() { c.scoreDisplay = !c.scoreDisplay; save(); },
                     "The arcade's hidden SCORE line at the top (or at the title: left gun 3 times, right gun twice). Offline"});
        // spanish3 (3lc3z4r: the Spanish PC release drops the bosses' names): the boss title cards' name
        r.push_back({"Boss Names", [&c]() { return std::string(c.bossCodenames ? "Codenames Only" : "Full"); },
                     [&c, save]() { c.bossCodenames = !c.bossCodenames; save(); },
                     "Codenames Only: the boss cards show only the codename (TYPE 27), not the name, as the Spanish PC release"});
        listed(r, {"Full", "Codenames Only"});
        // subs (user 2026-11-09, after Tenome's Typing of the Dead EX: players' own subtitle files): the cut-scene
        // captions Off / Original / Custom (docs/subtitles.md: subtitles\<language>.txt) and their size
        r.push_back({"Subtitles", [&c]() { return std::string(subs::modeName(c.subtitles)); },
                     [&c, save]() { c.subtitles = (c.subtitles + 1) % 3; subs::configure(c.subtitles, c.subtitleSize); save(); },
                     "The cut-scene captions. Custom: your subtitle file's text, timing, size and place (docs/subtitles.md)"});
        indexed(r, {"Off", "Original", "Custom"}, [&c]() { return c.subtitles; },
                [&c, save](int k) { c.subtitles = k; subs::configure(c.subtitles, c.subtitleSize); save(); });
        r.back().clickBack = [&c, save]() { c.subtitles = (c.subtitles + 2) % 3; subs::configure(c.subtitles, c.subtitleSize); save(); };
        {
            auto stepOf = [&c]() {
                const std::vector<int>& s = subs::sizeSteps();
                for (size_t i = 0; i < s.size(); ++i)
                    if (s[i] == c.subtitleSize) return int(i);
                return -1;
            };
            auto setStep = [&c, save](int k) {
                const std::vector<int>& s = subs::sizeSteps();
                c.subtitleSize = s[size_t((k % int(s.size()) + int(s.size())) % int(s.size()))];
                subs::configure(c.subtitles, c.subtitleSize);
                save();
            };
            const int n = int(subs::sizeSteps().size());
            r.push_back({"Subtitle Size", [&c]() { return std::to_string(c.subtitleSize) + "%"; },
                         [stepOf, setStep]() { setStep(stepOf() + 1); },
                         "The captions' size. 100%: the game's own; another: the captions in a clear font at that size"});
            indexed(r, namesOf(n, [](int i) { return std::to_string(subs::sizeSteps()[size_t(i)]) + "%"; }), stepOf, setStep);
            r.back().clickBack = [stepOf, setStep]() { setStep(std::max(stepOf(), 0) - 1); };
            r.back().off = [&c]() { return c.subtitles == 0 ? std::string("Subtitles are Off") : std::string(); };
        }
        // charsel (user 2026-11-06): the character picks before a game (looks only; h2front: Survival, Boss Mode and TotD 0 too)
        r.push_back({"Character Select", [&c]() { return onOff(c.charSelect); }, [&c, save]() { c.charSelect = !c.charSelect; save(); },
                     "Before every game each player picks a character (looks only: the arcade's rules)"});
        // charmaker (the user's own idea, 2026-12-17): the Character Maker's pages (game/charmaker_page.h)
        if (h.charMakerPage) {
            r.push_back({"Character Creator", []() { return page("Open"); }, [h]() { h.charMakerPage(); },
                         "Experimental: your own character from the game's bodies and parts"});
            r.back().experimental = []() { return true; };
        }
        // Sonic Mode (game/sonic.h): play faster, cut-scenes at the normal speed; its own high scores
        r.push_back({"Sonic Mode", [&c]() { return std::string(sonicName(c.sonic)); },
                     [&c, save]() { c.sonic = (c.sonic + 1) % kSonicPresets; save(); },
                     "Faster play, cut-scenes at the normal speed, its own high scores (also on the main menu)"});
        listed(r, namesOf(kSonicPresets, [](int i) { return std::string(sonicName(i)); }));
        r.push_back({"Title / Attract", [&c]() { return onOff(c.title); }, [&c, save]() { c.title = !c.title; save(); },
                     "The arcade's title screen and attract before Chapter 1 and after 30 s idle in the menu"});
        // GitHub #114: a launcher for light-gun cabinets: the game starts by itself, as the arcade does at power-on
        r.push_back({"Start Straight Into Arcade", [&c]() { return onOff(c.autoPlay); }, [&c, save]() { c.autoPlay = !c.autoPlay; save(); },
                     "At the next launch the game waits in the attract demo like a cabinet: any button starts Arcade with the default characters, Esc opens the menu. Also --autoplay"});
        r.push_back({"FBI Screen", [&c]() { return onOff(c.fbi); }, [&c, save]() { c.fbi = !c.fbi; save(); },
                     "The attract's WINNERS DON'T USE DRUGS screen"});
        r.back().off = [&c]() { return c.title ? std::string() : std::string("Part of the attract: Title / Attract is off"); };
        // feat29 (user 2026-10-29: "the 1998 PC port's SEGA screen and the zombie artwork when you start the game. Off
        // by default"; pmpick, user 2026-10-30: On by default now): the PC's start-up window (THOTD.EXE 0x419FDC: SEGA
        // logo, then the title art) before the menu
        r.push_back({"PC Start-up Screens", [&c]() { return onOff(c.pcSplash); }, [&c, save]() { c.pcSplash = !c.pcSplash; save(); },
                     "The 1998 PC's SEGA screen and zombie title art when the game starts (a key or click skips them)"});
        // totdex (user 2026-11-09, after Tenome's Typing of the Dead EX): The Typing of the Dead 0's own page (its
        // live WPM line, the typing statistics)
        if (h.totdPage)
            r.push_back({"Typing of the Dead 0", []() { return page("Open"); }, [h]() { h.totdPage(); },
                         "The Typing of the Dead 0: the live WPM / accuracy line and your typing statistics"});
        // advopt (2026-10-21): the rarely changed rows on their own page (the tab strip has no room for a 7th tab)
        r.push_back({"Advanced", []() { return page("Open"); }, [h]() { if (h.advancedPage) h.advancedPage(); },
                     "Rarely changed settings: Game Speed, Music Numbering, Teammate Flashes, 4P Boss Hit Points, Guards"});
        break;
    case kCatMods:
        if (h.modsRows)
            r = h.modsRows();
        else
            r.push_back({"No mods found", []() { return std::string("data\\mods"); }, nullptr,
                         "Mods go in the data\\mods folder; how to make one: docs/modding.md"});
        break;
    case kCatSystem:
        // setup2 (v1.1.0): the setup's Game files page (choose / import the arcade ROMs and the PC game again)
        r.push_back({"Repair / Change Files", []() { return page("Setup"); }, [h]() { if (h.filesCheck) h.filesCheck(); },
                     "The setup's Game files page: check or change your arcade ROMs and PC game (an install imports them again)"});
        r.push_back({"Check for Updates", [&c]() { return onOff(c.updateCheck); },
                     [&c, save]() { c.updateCheck = !c.updateCheck; save(); },
                     "At start-up, ask GitHub whether a newer version is out; it is installed only when you press Update. Next start"});
        r.push_back({"What's New", []() { return page("Open"); }, [h]() { if (h.whatsNew) h.whatsNew(); },
                     "The changes in this version (CHANGELOG.txt)"});
        r.push_back({"Desktop Shortcut", [h]() { return h.shortcutValue ? h.shortcutValue() : std::string("Create"); },
                     [h]() { if (h.shortcut) h.shortcut(); }, "Put a shortcut to the game on the desktop (and the Start menu)"});
        // Add to Steam (util/steam_shortcut.h): its own page, the pictures to pick, then Add (Steam closed)
        r.push_back({"Add to Steam", []() { return page("Pictures"); }, [h]() { if (h.steamPage) h.steamPage(); },
                     "Add the game to Steam with its pictures (pick them on the next page; Steam closed)"});
        // lang (translations, docs/translating.md): English and every languages\<code>.txt, each by its own name
        // (the last row: the input test's walks count the rows above). menufb (user 2026-10-26: "Language needs ui
        // improvement"): its own page (menuLanguageRows): each language in its own script, a line of it to preview
        r.push_back({"Language", []() { return page(lang::displayName(lang::code()).c_str()); },
                     [h]() { if (h.languagePage) h.languagePage(); },
                     "The menus' language: each one in its own script with a line of it (files in data\\lang). F5 reloads it"});
        break;
    default:
        break;
    }
    if (category != kCatMods && category != kCatSystem)
        resetRow(r, h, category);   // (menufb: Reset to Defaults, asked first)
    if (category != kCatMods)
        questRows(r);   // (questui: the rows the Quest leaves out)
    menuSections(category, r);
    return r;
}

// setsplit (user 2026-12-20: the settings pages as the Mods page: a clean list): the groups of a category's rows (Extra::section,
// a small header on the list where one starts). A row's group: the first whose names it matches (a name ending in '*': a row
// starting with it; "(VR)": the VR rows); a row no group names stays in the group of the row before it. The rows' order is
// unchanged (the keys' Up / Down, the tests' walks)
void menuSections(int category, std::vector<Frontend::Extra>& rows)
{
    struct G {
        const char* name;
        std::vector<const char*> rows;
    };
    static const std::vector<G> kVideo = {
        {"Picture", {"Models", "Mixed Models", "Effects", "PC Renderer", "Aspect", "Widen 2D Screens"}},
        {"Menu", {"Menu Style", "ReWrithe Logo", "Live Background"}},
        {"Display", {"Display Mode", "Display", "Resolution", "Frame Rate", "Menu Frame Rate", "Vsync", "Smooth Motion", "VRR*"}},
        {"Effects", {"Blink Smoothing", "Hit Sparks", "Gun Muzzle Flash", "Shot Flash Size", "Blood Particles", "Hit Marks", "Transparency"}},
        {"Screen", {"Renderer", "Black Level", "CRT Filter", "CRT Settings"}},
        {"Crosshairs", {"Crosshairs", "Show Crosshairs"}},
    };
    static const std::vector<G> kAudio = {
        {"Sound", {"Sound Effects Source", "Voice", "Reload Voice", "Sound Chip", "Sound Effects Volume"}},
        {"Music", {"Music", "Music Volume", "Music Source", "Menu Music", "Chapter 1 Music", "Chapter 2 Music", "Chapter 3 Music",
                   "Chapter 4 Music", "Boss Music", "Magician Intro Music", "Magician Music", "Ending Credits Music", "Open Custom Soundtracks Folder"}},
    };
    static const std::vector<G> kControls = {
        {"Players", {"Player *"}},
        {"Keys & Buttons", {"Keys & Buttons", "Button Icons", "Button Style", "Icon Outline", "Touchpad Cursor", "Gyro Cursor"}},
        {"Mouse", {"Mouse Sensitivity*"}},
        {"Controllers", {"Controller:*"}},
        {"Light Guns", {"Wii Remotes", "Light Gun*", "Shot Flash", "Gun Border", "Calibrate Light Guns"}},
        {"VR", {"(VR)"}},
    };
    static const std::vector<G> kGameplay = {
        {"Blood", {"Blood Color", "Blood Color on Wounds", "Custom*", "Arcade textures*"}},
        {"Menu Style", {"Menu Color*"}},
        {"Game", {"Starting Lives", "Max Lives", "Shot Damage", "Chapter Retry", "Freeze Key", "Auto Reload", "Edge Reload", "Touch:*"}},
        {"VR", {"(VR)"}},
        {"Cheats", {"Free Play", "Invincibility", "Infinite Ammo"}},
        {"Cut-scenes", {"Hold to Skip Cut-scenes", "Cut-scene Crosshairs", "Attract Gore"}},
        {"HUD", {"Score Display", "Boss Names", "Subtitles", "Subtitle Size"}},
        {"Modes", {"Character Select", "Character Creator", "Sonic Mode"}},
        {"Start-up", {"Title / Attract", "Start Straight Into Arcade", "FBI Screen", "PC Start-up Screens"}},
        {"More", {"Typing of the Dead 0", "Advanced"}},
    };
    static const std::vector<G> kNone;
    const std::vector<G>& gs = category == kCatVideo      ? kVideo
                               : category == kCatAudio    ? kAudio
                               : category == kCatControls ? kControls
                               : category == kCatGameplay ? kGameplay
                                                          : kNone;
    if (gs.empty())
        return;
    auto matches = [](const std::string& n, const char* p) {
        const std::string s = p;
        if (s == "(VR)")
            return n.size() >= 4 && n.compare(n.size() - 4, 4, "(VR)") == 0;
        if (!s.empty() && s.back() == '*')
            return n.rfind(s.substr(0, s.size() - 1), 0) == 0;
        return n == s;
    };
    std::string cur;
    for (Frontend::Extra& e : rows) {
        if (e.name == "Reset to Defaults")
            cur = "Defaults";
        else
            for (const G& g : gs)
                if (std::any_of(g.rows.begin(), g.rows.end(), [&](const char* p) { return matches(e.name, p); })) {
                    cur = g.name;
                    break;
                }
        e.section = cur;
    }
}

// mods (docs/modding.md, 2026-10-26): the Mods page and each mod's Settings page
namespace {
bool sameId(const std::string& a, const std::string& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(uint8_t(x)) == std::tolower(uint8_t(y)); });
}
bool inList(const std::vector<std::string>& l, const std::string& id)
{
    return std::any_of(l.begin(), l.end(), [&](const std::string& s) { return sameId(s, id); });
}
} // namespace

// modsfolder (pack choices): the member of a choice group that is chosen: the setting's value (an option's name), else the default
std::string packChoiceId(const LaunchConfig& c, const ModPack& pack, const ModPack::Choice& ch)
{
    const auto it = c.modSettings.find(pack.id + "." + ch.key);
    if (it != c.modSettings.end())
        for (size_t i = 0; i < ch.optionNames.size(); ++i)
            if (ch.optionNames[i] == it->second) return ch.optionIds[i];
    return ch.defId;
}

// the mods log's lines about a pack's choices ("players: Kate"; "(default)" when never changed)
std::vector<std::string> packChoiceLines(const LaunchConfig& c, const ModPack& pack)
{
    std::vector<std::string> out;
    for (const ModPack::Choice& ch : pack.choices) {
        const std::string id = packChoiceId(c, pack, ch);
        std::string nm = id;
        for (size_t i = 0; i < ch.optionIds.size(); ++i)
            if (ch.optionIds[i] == id) nm = ch.optionNames[i];
        out.push_back(ch.label + ": " + nm + (id == ch.defId ? " (default)" : "") + "  [options: " + [&] {
            std::string s;
            for (const std::string& n : ch.optionNames) s += (s.empty() ? "" : ", ") + n;
            return s;
        }() + "]");
    }
    for (int part = 0; part < 2; ++part)   // (packblood)
        if (const packblood::Pick p = packblood::pickOf(c, pack, part); pack.blood[part].have) {
            char col[8];
            std::snprintf(col, sizeof col, "#%06X", unsigned(p.rgb));
            out.push_back(std::string(part ? "Player Blood: " : "Creature Blood: ") +
                          (p.kept ? "your Blood Color" : p.choice == packblood::kCustom ? "Custom" : pack.blood[part].label[p.choice]) + " " + col +
                          (p.rainbow ? " (Rainbow)" : ""));
        }
    return out;
}

std::vector<std::pair<const ModPack*, bool>> modOrder(const LaunchConfig& c, const std::vector<ModPack>& mods)
{
    auto same = sameId;
    std::vector<std::pair<const ModPack*, bool>> top;
    for (const std::string& id : c.modsOn)
        for (const ModPack& p : mods)
            if (p.parent.empty() && same(p.id, id) && std::none_of(top.begin(), top.end(), [&](const auto& q) { return q.first == &p; }))
                top.push_back({&p, true});
    for (const ModPack& p : mods) {
        if (!p.parent.empty() || std::any_of(top.begin(), top.end(), [&](const auto& q) { return q.first == &p; }))
            continue;
        bool off = !p.defaultOn;   // a mod not in mods= nor modsoff= yet: its mod.ini default
        if (p.type == "pack" && p.dir.empty())   // (the Example Mods, mods.cpp groupExamples: on with any of them)
            off = std::none_of(p.members.begin(), p.members.end(), [&](const std::string& m) { return inList(c.modsOn, m); });
        for (const std::string& id : c.modsOff) off |= same(p.id, id);
        top.push_back({&p, !off});
    }
    // modsfolder (mod packs): a pack's members follow it, in the pack's order; a member is on when its pack is on and it is not
    // switched off itself (modsoff= holds "<pack>/<mod>")
    std::vector<std::pair<const ModPack*, bool>> out;
    for (const auto& [p, on] : top) {
        out.push_back({p, on});
        for (const std::string& mid : p->members)
            for (const ModPack& m : mods)
                if (same(m.id, mid)) {
                    bool off = !m.defaultOn && !inList(c.modsOn, m.id);
                    off |= inList(c.modsOff, m.id);
                    for (const ModPack::Choice& ch : p->choices)   // a choice group: only the chosen option is on
                        if (std::find(ch.optionIds.begin(), ch.optionIds.end(), m.id) != ch.optionIds.end()) {
                            off = packChoiceId(c, *p, ch) != m.id;
                            break;
                        }
                    out.push_back({&m, on && !off});
                }
    }
    return out;
}

// modsfolder: the Mods page's mods without a pack's members (one row per pack)
std::vector<std::pair<const ModPack*, bool>> modOrderTop(const LaunchConfig& c, const std::vector<ModPack>& mods)
{
    auto l = modOrder(c, mods);
    l.erase(std::remove_if(l.begin(), l.end(), [](const auto& q) { return !q.first->parent.empty(); }), l.end());
    return l;
}

// modsfolder: saves the top-level order and on / off into mods= / modsoff=, keeping what is saved about pack members
void modStoreOrder(LaunchConfig& c, const std::vector<std::pair<const ModPack*, bool>>& l)
{
    std::vector<std::string> keepOn, keepOff;
    auto member = [&](const std::string& s) {   // ("<pack>/<mod>", or an example of the Example Mods pack: mods.cpp groupExamples)
        return s.find('/') != std::string::npos ||
               std::any_of(l.begin(), l.end(), [&](const auto& q) { return inList(q.first->members, s); });
    };
    for (const std::string& s : c.modsOn)
        if (member(s)) keepOn.push_back(s);
    for (const std::string& s : c.modsOff)
        if (member(s)) keepOff.push_back(s);
    c.modsOn.clear();
    c.modsOff.clear();
    for (const auto& [p, on] : l)
        if (p->parent.empty()) (on ? c.modsOn : c.modsOff).push_back(p->id);
    for (const std::string& s : keepOn) c.modsOn.push_back(s);
    for (const std::string& s : keepOff) c.modsOff.push_back(s);
}

// modsui (user 2026-12-20: "the mod pages look horrible and confusing": too many rows and too much text): the Mods page as a
// list and a detail panel. The list (col 0): Open Mods Folder | Open Mods Log, then one row per mod: its On / Off, name, kind
// tag and a warning flag. The panel (col 1) of the selected mod (*sel; none: the first): its card (picture, name, author,
// description, what it changes, its warnings), then its controls (menuModSettingRows)
namespace {
const ModPack* modById(const std::vector<ModPack>& mods, const std::string& id)
{
    for (const ModPack& m : mods)
        if (sameId(m.id, id)) return &m;
    return nullptr;
}
std::string modName(const std::vector<ModPack>& mods, const std::string& id)
{
    const ModPack* m = modById(mods, id);
    return m && !m->name.empty() ? m->name : id;
}
// the top-level entry a mod is on the list as (a pack's member: its pack)
std::string topIdOf(const std::vector<ModPack>& mods, const std::string& id)
{
    const ModPack* m = modById(mods, id);
    return m && !m->parent.empty() ? m->parent : id;
}
// a mod's tag on the list: its kind in one word (a second kind: "+1"), translated
std::string modTag(const ModPack& p)
{
    if (p.type == "pack") return lang::tr("Pack");
    if (p.type == "splash") return lang::tr("Splash screen");
    if (p.type == "arena") return lang::tr("Map");
    if (p.type == "scene") return lang::tr("Cut-scenes");
    if (p.type == "character") return lang::tr("Character");
    if (p.type != "textures") return lang::tr("Gameplay");
    const std::vector<std::string> k = modKinds(p);
    return lang::tr(k.empty() ? "Textures" : k[0]) + (k.size() > 1 ? " +" + std::to_string(k.size() - 1) : "");
}
// the asset conflicts (mods.log's CONFLICT lines) per pair of the list's entries, the winner first; cached by the On mods
struct TopOverlap {
    std::string winner, loser;
    int items = 0;
};
std::vector<TopOverlap> topOverlaps(const LaunchConfig& c, const std::vector<ModPack>& mods)
{
    const auto eff = modsInEffect(c, mods);
    std::string key = std::to_string(mods.size());
    for (const auto& [p, on] : eff) key += "|" + p->id + (on ? "+" : "-");
    static std::string cachedKey;
    static std::vector<TopOverlap> cached;
    if (key == cachedKey) return cached;
    std::vector<TopOverlap> out;
    for (const modlog::Overlap& o : modlog::overlaps(eff)) {
        const std::string w = topIdOf(mods, o.winner), l = topIdOf(mods, o.loser);
        if (sameId(w, l)) continue;
        auto it = std::find_if(out.begin(), out.end(), [&](const TopOverlap& t) { return t.winner == w && t.loser == l; });
        if (it == out.end()) out.push_back({w, l, o.items});
        else it->items += o.items;
    }
    cachedKey = key, cached = out;
    return out;
}
// the rules' issues of a list entry (a pack: its members' too, said as the pack's), the others as list entries
std::vector<ModIssue> entryIssues(const LaunchConfig& c, const std::vector<ModPack>& mods, const ModPack& p)
{
    std::vector<ModIssue> out = modIssues(c, mods, p);
    for (const std::string& mid : p.members)
        if (const ModPack* m = modById(mods, mid))
            for (ModIssue is : modIssues(c, mods, *m))
                if (is.kind != ModIssue::kIncompatible || p.incompatible.empty()) out.push_back(is);
    for (ModIssue& is : out)
        if (is.kind != ModIssue::kNeedsMissing) is.other = topIdOf(mods, is.other);
    std::vector<ModIssue> uniq;
    for (const ModIssue& is : out)
        if (std::none_of(uniq.begin(), uniq.end(), [&](const ModIssue& u) { return u.kind == is.kind && u.other == is.other; })) uniq.push_back(is);
    return uniq;
}
// the HOTD2 add-on made by an older importer than this game's (the setup builds it again)
bool olderAddon(const ModPack& p) { return p.id == hotd2::kPackFolder && hotd2::packOlder(p.dir); }
// the selected mod's card: its picture and texts (the mod's own words are not translated)
std::shared_ptr<const X::Card> modCard(const LaunchConfig& c, const std::vector<ModPack>& mods, const ModPack& p)
{
    auto k = std::make_shared<X::Card>();
    k->title = p.name.empty() ? p.id : p.name;
    k->picture = p.preview;
    if (p.builtin || p.author == "ReWrithe")
        k->byline = lang::tr("Built-in mod");
    else if (!p.author.empty())
        k->byline = lang::fmt("by {author}", {{"author", p.author}});
    if (!p.version.empty()) k->byline += std::string(k->byline.empty() ? "" : "   ") + "v" + p.version;
    k->about = !p.description.empty() ? p.description : p.type == "textures" ? lang::tr(modelPackOnly(p) ? "A model pack" : "A texture pack") : std::string();
    std::vector<std::string> kinds;   // (a pack: its members' kinds)
    auto addKinds = [&](const ModPack& m) {
        if (m.type == "pack") return;
        for (const std::string& s : m.type == "textures" ? modKinds(m) : std::vector<std::string>{m.type == "splash" || m.type == "arena" || m.type == "character" || m.type == "scene" ? modKinds(m)[0] : std::string("Gameplay")})
            if (std::find(kinds.begin(), kinds.end(), s) == kinds.end()) kinds.push_back(s);
    };
    addKinds(p);
    for (const std::string& mid : p.members)
        if (const ModPack* m = modById(mods, mid)) addKinds(*m);
    for (const std::string& uid : packUsesMods(p, mods))
        if (const ModPack* m = modById(mods, uid)) addKinds(*m);
    std::string list;
    for (const std::string& s : kinds) list += (list.empty() ? "" : ", ") + lang::tr(s);
    bool weapons = p.hasWeapons;
    for (const std::string& mid : p.members)
        if (const ModPack* m = modById(mods, mid)) weapons |= m->hasWeapons;
    k->changes = (list.empty() ? std::string() : lang::fmt("Changes: {what}", {{"what", list}})) +
                 (weapons ? "  (" + lang::tr("Same files on every PC") + ")" : "");
    // the warnings: the mod can't be used, the rules (requires / conflicts), the asset conflicts, its problems
    if (!p.incompatible.empty()) k->warnings.push_back(lang::fmt("Too new for this game: needs version {v}", {{"v", p.gameMin}}));
    if (olderAddon(p)) {
        const std::string menu = lang::tr("Options") + " > " + lang::tr("System") + " > " + lang::tr("Repair / Change Files");
        k->warnings.push_back(lang::fmt("Made by an older ReWrithe. To update it, open {menu}, then {page}.",
                                        {{"menu", menu}, {"page", lang::tr("HOTD2 Add-on")}}));
    }
    for (const ModIssue& is : entryIssues(c, mods, p)) {
        const std::string o = is.kind == ModIssue::kNeedsMissing ? is.other : modName(mods, is.other);
        switch (is.kind) {
        case ModIssue::kNeedsMissing: k->warnings.push_back(lang::fmt("Needs {mod}: not installed", {{"mod", o}})); break;
        case ModIssue::kNeedsOff: k->warnings.push_back(lang::fmt("Needs {mod}: it is off", {{"mod", o}})); break;
        case ModIssue::kHeld: k->warnings.push_back(lang::fmt("Held off: conflicts with {mod}", {{"mod", o}})); break;
        case ModIssue::kHolds: k->warnings.push_back(lang::fmt("Conflicts with {mod} (held off)", {{"mod", o}})); break;
        case ModIssue::kAllowed: k->warnings.push_back(lang::fmt("Conflicts with {mod} (both on)", {{"mod", o}})); break;
        default: break;
        }
    }
    for (const TopOverlap& o : topOverlaps(c, mods)) {
        if (sameId(o.winner, p.id))
            k->warnings.push_back(lang::fmt("Overrides {mod} ({n} shared)", {{"mod", modName(mods, o.loser)}, {"n", std::to_string(o.items)}}));
        else if (sameId(o.loser, p.id))
            k->warnings.push_back(lang::fmt("Overridden by {mod} ({n} shared)", {{"mod", modName(mods, o.winner)}, {"n", std::to_string(o.items)}}));
    }
    int probs = int(modlog::problemsFor(p).size());
    for (const std::string& mid : p.members)
        if (const ModPack* m = modById(mods, mid)) probs += int(modlog::problemsFor(*m).size());
    if (probs > 0) {
        std::vector<std::string> first = modlog::problemsFor(p);
        for (const std::string& mid : p.members)
            if (const ModPack* m = modById(mods, mid); m && first.empty()) first = modlog::problemsFor(*m);
        if (!first.empty()) k->warnings.push_back(first[0]);   // (the mod's own words: the log's line)
        if (probs > 1) k->warnings.push_back(lang::fmt("{n} more problems: see the mods log", {{"n", std::to_string(probs - 1)}}));
    }
    return k;
}
} // namespace

std::vector<X> menuModRows(LaunchConfig& c, const std::vector<ModPack>& mods, std::function<void()> changed,
                           std::function<void(const std::string& id)> openSettings, std::function<void()> openFolder, std::function<void()> openLog,
                           const std::string* sel)
{
    auto setOrder = [&c, changed](const std::vector<std::pair<const ModPack*, bool>>& l) {
        modStoreOrder(c, l);
        if (changed) changed();
    };
    auto title = [](const ModPack& p) { return p.name.empty() ? p.id : p.name; };
    auto about = [](const ModPack& p) {
        return !p.description.empty() ? p.description : p.type == "textures" ? std::string(modelPackOnly(p) ? "A model pack" : "A texture pack") : p.name;
    };
    std::vector<X> r;
    // leftovers (user 2026-10-26: "clicking ragdoll mod also turns on example: green blood"): each row finds its mod by
    // id, not by its place in the list: switching a mod on moves it up the list (the on ones first)
    auto at = [](const std::vector<std::pair<const ModPack*, bool>>& l, const std::string& id) {
        for (size_t k = 0; k < l.size(); ++k)
            if (l[k].first->id == id) return int(k);
        return -1;
    };
    const auto order = modOrderTop(c, mods);
    // the list's top: the folder and the log, side by side
    if (openFolder)
        r.push_back({"Open Mods Folder", []() { return std::string(); }, [openFolder]() { openFolder(); },
                     "The folder for your own mods (a mod is a folder with a mod.ini)"});
    if (openLog) {   // modsfolder: mods.log (what each mod changes and every problem), in the settings folder
        r.push_back({"Open Mods Log", []() { return std::string(); }, [openLog]() { openLog(); },
                     "mods.log: every mod, what it changes and what went wrong (a broken file, a conflict)"});
        if (openFolder) r[r.size() - 2].pair = 1, r.back().pair = 2;
    }
    std::vector<ModHold> held;
    const auto eff = modsInEffect(c, mods, &held);
    const std::vector<TopOverlap> over = topOverlaps(c, mods);
    bool anyFolderMod = false;
    for (const auto& [p, on] : order)   // (a mod of the player's own: not the game's built-in and example ones, which say ReWrithe)
        anyFolderMod |= !p->builtin && !p->dir.empty() && p->author != "ReWrithe";
    for (size_t i = 0; i < order.size(); ++i) {
        const ModPack& mp = *order[i].first;
        const std::string id = mp.id;
        r.push_back({title(mp), [&c, &mods, id, at]() {
                         const auto l = modOrderTop(c, mods);
                         const int k = at(l, id);
                         return onOff(k >= 0 && l[size_t(k)].second);
                     },
                     [&c, &mods, id, at, setOrder]() {
                         auto l = modOrderTop(c, mods);
                         const int k = at(l, id);
                         if (k < 0) return;
                         l[size_t(k)].second = !l[size_t(k)].second;
                         if (l[size_t(k)].second) modPlaceAfter(l, size_t(k));   // (compat: load_after = places it above those)
                         setOrder(l);
                     },
                     about(mp)});
        X& row = r.back();
        row.raw = true;   // (a mod's own name: not translated)
        row.id = id;
        row.tag = modTag(mp);
        // the flag: the worst thing about it (it can't be used, it is held off, a problem, its conflicts)
        bool isHeld = false;
        for (const ModHold& h : held) isHeld |= !h.incompatible && sameId(topIdOf(mods, h.mod->id), id);
        int conflicts = 0;
        for (const TopOverlap& o : over) conflicts += sameId(o.winner, id) || sameId(o.loser, id);
        for (const ModIssue& is : entryIssues(c, mods, mp)) conflicts += is.kind == ModIssue::kHolds || is.kind == ModIssue::kAllowed;
        bool problem = !modlog::problemsFor(mp).empty();
        for (const std::string& mid : mp.members)
            if (const ModPack* m = modById(mods, mid)) problem |= !modlog::problemsFor(*m).empty();
        if (!mp.incompatible.empty()) row.flag = lang::tr("Too new");
        else if (isHeld) row.flag = lang::tr("Held off");
        else if (problem || olderAddon(mp)) row.flag = "!";
        else if (conflicts > 0) row.flag = lang::fmt("Conflicts: {n}", {{"n", std::to_string(conflicts)}});
        (void)eff;
    }
    if (!anyFolderMod) {   // the empty state: only the game's own mods are here
        r.push_back({"No mods of your own yet: Open Mods Folder and drop a mod's folder into its category folder", nullptr, nullptr,
                     "The folder for your own mods (a mod is a folder with a mod.ini)"});
        r.back().note = 1;
    }
    if (!sel || order.empty()) return r;
    const ModPack* pick = order[0].first;   // (the selected one; gone or none yet: the first)
    for (const auto& [p, on] : order)
        if (sameId(p->id, *sel)) pick = p;
    X card{pick->name, nullptr, nullptr, pick->description.empty() ? pick->name : pick->description};
    card.col = 1;
    card.id = pick->id;
    card.raw = true;
    card.card = modCard(c, mods, *pick);
    r.push_back(card);
    if (openSettings && (pick->type == "pack" || pick->type == "hermithead")) {   // the pack's own page (game/pack_page.h)
        r.push_back({pick->type == "pack" ? "Pack Options" : "Mod Options", []() { return page("Open"); }, [openSettings, id = pick->id]() { openSettings(id); },
                     pick->type == "pack" ? "The pack's parts, its models and its blood" : "The mod's switch, with a live example"});
        r.back().col = 1;
    }
    for (X& x : menuModSettingRows(c, *pick, changed, &mods)) r.push_back(std::move(x));
    return r;
}

int modsPageTest()
{
    std::vector<ModPack> mods(3);
    mods[0].id = "example", mods[0].name = "Example: Green Blood", mods[0].type = "textures", mods[0].defaultOn = false;
    mods[1].id = "hd", mods[1].name = "HD Pack", mods[1].type = "textures", mods[1].defaultOn = false;
    mods[2].id = "ragdoll", mods[2].name = "Ragdoll", mods[2].type = "ragdoll", mods[2].defaultOn = false;
    LaunchConfig c;
    int checks = 0, failed = 0;
    auto isOn = [&](const std::string& id) {
        for (const auto& [p, on] : modOrder(c, mods))
            if (p->id == id) return on;
        return false;
    };
    auto expect = [&](const char* what, bool ex, bool rg, bool hd) {
        ++checks;
        const bool ok = isOn("example") == ex && isOn("ragdoll") == rg && isOn("hd") == hd;
        if (!ok) ++failed;
        std::printf("mods test: %-44s example %s ragdoll %s hd %s%s\n", what, isOn("example") ? "on " : "off",
                    isOn("ragdoll") ? "on " : "off", isOn("hd") ? "on " : "off", ok ? "" : "   FAILED");
    };
    // the rows built once (as the page shows them until it is built again): each click finds its own mod
    const std::vector<X> rows = menuModRows(c, mods, nullptr, nullptr);
    auto click = [&](const std::string& name) {
        for (const X& x : rows)
            if (x.name == name && x.click) return x.click(), true;
        return false;
    };
    auto shown = [&](const std::string& name) {
        for (const X& x : rows)
            if (x.name == name && x.value) return x.value();
        return std::string();
    };
    expect("at the start (defaults: all off)", false, false, false);
    click("Ragdoll");
    expect("Ragdoll clicked", false, true, false);
    ++checks;
    if (shown("Ragdoll") != onOff(true) || shown("Example: Green Blood") != onOff(false))
        ++failed, std::printf("mods test: the rows show another mod's value   FAILED\n");
    click("Ragdoll");
    expect("Ragdoll clicked again", false, false, false);
    click("HD Pack");
    expect("HD Pack clicked", false, false, true);
    click("Ragdoll");
    expect("Ragdoll clicked (HD on)", false, true, true);
    click("Example: Green Blood");
    expect("Example clicked", true, true, true);
    click("HD Pack");
    expect("HD Pack clicked (off)", true, true, false);
    // depthopt: mod.ini depth = switches the mod's items (assets/mods.h modDepthTest: 5 checks)
    checks += 5, failed += modDepthTest();
    // modelpacks: [model] sections, OBJ / glTF / GLB, game:<id>, malformed files (assets/mods.h modelPackTest)
    failed += modelPackTest(checks);
    failed += modelFitTest(checks);      // modelfit: lighting = / normals =, glTF NORMAL, colour-table pictures
    failed += modelSourceTest(checks);   // srclook: lighting = source, scene_tint =
    failed += modelAlphaTest(checks);    // srclook: glTF alphaMode BLEND / MASK
    failed += backPropModTest(checks);   // totd-typewriter: the Typing of the Dead 0 back prop
    failed += modAudioTest(checks);      // modkit: sounds\ / music\ file names and mod priority
    failed += civ::test(checks);         // civvoices: who speaks which file
    std::printf("mods test: %d checks, %d failed\n", checks, failed);
    return failed;
}

// modsui: the selected mod's controls under its card (the panel, col 1), short and in this order: what its warnings offer
// (Turn On a needed mod, Use Both, Move Above / Below a mod it conflicts with), a pack's choices, its settings, a pack's parts
// (a collapsible list of On / Off switches by their names), its priority (Move Up | Move Down and a line of what wins),
// Defaults. On / Off itself is the list's check
std::vector<X> menuModSettingRows(LaunchConfig& c, const ModPack& mod, std::function<void()> changed, const std::vector<ModPack>* all)
{
    std::vector<X> r;
    const std::string id = mod.id;
    auto moveTo = [&c, all, changed](const std::string& who, const std::string& other, bool above) {   // (who just above / below other)
        auto l = modOrderTop(c, *all);
        auto find = [&](const std::string& x) {
            for (size_t i = 0; i < l.size(); ++i)
                if (sameId(l[i].first->id, x)) return int(i);
            return -1;
        };
        const int k = find(who);
        if (k < 0 || find(other) < 0) return;
        const auto e = l[size_t(k)];
        l.erase(l.begin() + k);
        const int o = find(other);
        l.insert(l.begin() + (above ? o : o + 1), e);
        modStoreOrder(c, l);
        if (changed) changed();
    };
    if (all) {
        for (const ModIssue& is : entryIssues(c, *all, mod)) {
            const std::string other = is.other, nm = is.kind == ModIssue::kNeedsMissing ? other : modName(*all, other);
            if (is.kind == ModIssue::kNeedsOff)
                r.push_back({lang::fmt("Turn On {mod}", {{"mod", nm}}), []() { return std::string(); },
                             [&c, all, other, changed]() {
                                 modTurnOn(c, *all, other);
                                 if (changed) changed();
                             },
                             lang::fmt("Needs {mod}: it is off", {{"mod", nm}})});
            else if (is.kind == ModIssue::kHeld || is.kind == ModIssue::kAllowed)
                r.push_back({lang::fmt("Use With {mod}", {{"mod", nm}}), [&c, id, other]() { return onOff(modConflictAllowed(c, id, other)); },
                             [&c, id, other, changed]() {
                                 modAllowConflict(c, id, other, !modConflictAllowed(c, id, other));
                                 if (changed) changed();
                             },
                             lang::fmt("They say they conflict: On uses both anyway, Off keeps this one off while {mod} is on", {{"mod", nm}})});
            else
                continue;
            r.back().raw = true;
        }
    }
    // the choices of a pack, then the settings: a value stepped by a click / Left / Right
    for (const ModSetting& st : mod.settings) {
        const std::string key = id + "." + st.key;
        auto value = [&c, key, st]() {
            auto it = c.modSettings.find(key);
            const bool ok = it != c.modSettings.end() && std::find(st.choices.begin(), st.choices.end(), it->second) != st.choices.end();
            return ok ? it->second : st.def;
        };
        auto set = [&c, key, changed](const std::string& v) {
            c.modSettings[key] = v;
            if (changed) changed();
        };
        auto stepBy = [value, set, st](int dir) {
            const auto it = std::find(st.choices.begin(), st.choices.end(), value());
            const int n = int(st.choices.size()), k = it == st.choices.end() ? 0 : int(it - st.choices.begin());
            set(st.choices[size_t(((k + dir) % n + n) % n)]);
        };
        r.push_back({st.label, value, [stepBy]() { stepBy(1); }, st.help.empty() ? st.label : st.help});
        listed(r, st.choices);
        r.back().pick = set;
        r.back().clickBack = [stepBy]() { stepBy(-1); };
        // (a pack's own words; bossopt: a choice's label goes through the language files like its options' names do)
        r.back().raw = mod.type == "pack" && st.key.rfind("choice.", 0) != 0;
    }
    if (mod.type == "pack" && all) {   // the pack's parts: its members (not a choice's options) and the game's own mods it uses
        struct Part { std::string id, name, help; bool uses; };
        std::vector<Part> parts;
        for (const std::string& mid : mod.members) {
            const ModPack* m = modById(*all, mid);
            if (!m) continue;
            bool inChoice = false;   // (a member of a choice group is switched by its group, above)
            for (const ModPack::Choice& ch : mod.choices) inChoice |= std::find(ch.optionIds.begin(), ch.optionIds.end(), mid) != ch.optionIds.end();
            if (!inChoice) parts.push_back({mid, m->name.empty() ? mid : m->name, m->description.empty() ? m->name : m->description, false});
        }
        for (const std::string& uid : packUsesMods(mod, *all))
            if (const ModPack* m = modById(*all, uid)) parts.push_back({uid, m->name, m->description.empty() ? m->name : m->description, true});
        if (!parts.empty()) {
            static std::set<std::string> shut;   // (the packs whose parts are folded: this run's)
            const bool open = !shut.count(id);
            const ModPack* pk = &mod;
            auto memberOn = [&c, all](const std::string& mid) {
                const ModPack* m = modById(*all, mid);
                return inList(c.modsOn, mid) || (!inList(c.modsOff, mid) && m && m->defaultOn);
            };
            auto onCount = [&c, pk, parts, memberOn]() {
                int n = 0;
                for (const Part& p : parts) n += p.uses ? packUsePartOn(c, *pk, p.id) : memberOn(p.id);
                return n;
            };
            r.push_back({"Parts", [onCount, n = parts.size()]() { return lang::fmt("{on} of {n} on", {{"on", std::to_string(onCount())}, {"n", std::to_string(n)}}); },
                         [id]() { if (!shut.erase(id)) shut.insert(id); },
                         "The pack's parts, each its own switch (click: show or fold the list)"});
            if (open)
                for (const Part& p : parts) {
                    const std::string pid = p.id;
                    const bool uses = p.uses;
                    r.push_back({"  " + p.name, [&c, pk, pid, uses, memberOn]() { return onOff(uses ? packUsePartOn(c, *pk, pid) : memberOn(pid)); },
                                 [&c, pk, pid, uses, memberOn, changed]() {
                                     if (uses)
                                         packUsePartToggle(c, *pk, pid);
                                     else {
                                         const bool on = memberOn(pid);
                                         auto drop = [&](std::vector<std::string>& l) {
                                             l.erase(std::remove_if(l.begin(), l.end(), [&](const std::string& s) { return sameId(s, pid); }), l.end());
                                         };
                                         drop(c.modsOn), drop(c.modsOff);
                                         (on ? c.modsOff : c.modsOn).push_back(pid);
                                     }
                                     if (changed) changed();
                                 },
                                 p.help});
                    r.back().raw = true;
                }
        }
    }
    if (all) {   // the asset conflicts: a quick move above / below the other mod (by the priority, below)
        int moves = 0;
        for (const TopOverlap& o : topOverlaps(c, *all)) {
            if (moves >= 2) break;
            const bool loser = sameId(o.loser, id);
            if (!loser && !sameId(o.winner, id)) continue;
            const std::string other = loser ? o.winner : o.loser, nm = modName(*all, other);
            r.push_back({lang::fmt(loser ? "Move Above {mod}" : "Move Below {mod}", {{"mod", nm}}), []() { return std::string(); },
                         [moveTo, id, other, loser]() { moveTo(id, other, loser); },
                         lang::fmt(loser ? "Overridden by {mod} ({n} shared)" : "Overrides {mod} ({n} shared)", {{"mod", nm}, {"n", std::to_string(o.items)}})});
            r.back().raw = true;
            ++moves;
        }
    }
    if (all && (mod.type == "textures" || mod.type == "pack")) {   // priority: the mods with files; the higher one wins what both change
        auto place = [&c, all, id]() {
            const auto l = modOrderTop(c, *all);
            int k = -1, on = 0;
            for (size_t i = 0; i < l.size(); ++i) {
                on += l[i].second;
                if (l[i].first->id == id) k = int(i);
            }
            return std::make_pair(k, on);
        };
        auto swapWith = [&c, all, id, changed](int dir) {
            auto l = modOrderTop(c, *all);
            int k = -1;
            for (size_t i = 0; i < l.size(); ++i)
                if (l[i].first->id == id) k = int(i);
            const int to = k + dir;
            if (k < 0 || to < 0 || to >= int(l.size()) || !l[size_t(k)].second || !l[size_t(to)].second) return;
            std::swap(l[size_t(k)], l[size_t(to)]);
            modStoreOrder(c, l);
            if (changed) changed();
        };
        const auto [k, on] = place();
        if (k >= 0 && k < on) {   // (an Off mod has no place among the On ones)
            r.push_back({"Move Up", []() { return std::string(); }, [swapWith]() { swapWith(-1); }, "Priority"});
            r.back().off = [place]() { const auto [k2, on2] = place(); return std::string(k2 > 0 && k2 < on2 ? "" : "Priority"); };
            r.back().pair = 1;
            r.push_back({"Move Down", []() { return std::string(); }, [swapWith]() { swapWith(1); }, "Priority"});
            r.back().off = [place]() { const auto [k2, on2] = place(); return std::string(k2 >= 0 && k2 + 1 < on2 ? "" : "Priority"); };
            r.back().pair = 2;
            r.push_back({lang::fmt("Priority {k} of {n}: where two mods change the same thing, the higher one wins",
                                   {{"k", std::to_string(k + 1)}, {"n", std::to_string(on)}}),
                         nullptr, nullptr, "Priority"});
            r.back().note = 1;
            r.back().raw = true;
        }
    }
    if (!mod.settings.empty() && mod.type != "pack")
        r.push_back({"Defaults", []() { return std::string("Reset"); },
                     [&c, id, changed]() {
                         for (auto it = c.modSettings.begin(); it != c.modSettings.end();)
                             it = it->first.rfind(id + ".", 0) == 0 ? c.modSettings.erase(it) : std::next(it);
                         if (changed) changed();
                     },
                     "This mod's settings back to the mod's own defaults"});
    for (X& x : r) x.col = 1;
    return r;
}

// advopt (2026-10-21): the Advanced page (Gameplay's last row): the rows moved off Video, Audio and Gameplay, with
// the same values, cycles and launcher.ini keys
// menufb: the Firing Range page's rows for player `seat` (the Player row picks it): that player's crosshair, colour,
// size and thickness (the lists show each choice drawn in that player's colours), then Copy to Every Player
std::vector<Frontend::Extra> menuRangeRows(LaunchConfig& c, const MenuHooks& h, int& seat)
{
    const auto save = [h]() { if (h.save) h.save(); };
    std::vector<X> r;
    int* sp = &seat;
    auto S = [&c, sp]() -> SeatSight& { return c.sights[std::clamp(*sp, 0, 3)]; };
    r.push_back({"Player", [sp]() { return "Player " + std::to_string(*sp + 1); },
                 [sp]() { *sp = (*sp + 1) % 4; }, "Whose crosshair to change: every player has their own"});
    r.back().clickBack = [sp]() { *sp = (*sp + 3) % 4; };
    indexed(r, {"Player 1", "Player 2", "Player 3", "Player 4"}, [sp]() { return *sp; }, [sp](int k) { *sp = k; });
    const std::vector<CustomSight> sets = h.customSights ? h.customSights() : std::vector<CustomSight>{};
    // the sight for these settings, as the game draws it (game/sight_art.cpp; Auto follows the models)
    const auto art = [&c, h, sets](const SeatSight& s, int seatArt, int wh, SightArt& out) {
        const assets::PcSprites* pc = h.sightSprites && sightStyleKept(s.style) <= 2 ? h.sightSprites() : nullptr;
        seatSightArt(s, c.models == 1, pc, sets, seatArt, wh, out);
        return out.w > 0;
    };
    r.push_back({"Crosshair", [S]() {
                     const SeatSight& s = S();
                     return s.style == kSightCustom ? "Custom: " + s.custom : std::string(sightMenuName(s.style));
                 },
                 [S, save, sets]() {
                     nextSight(S().style, S().custom, sets);
                     save();
                 },
                 // feat29 (user 2026-10-29: "make sure the player knows they can add custom crosshairs"): the help
                 // names the folder the PNGs go in (no row of its own: the page's range needs its room). relmenu (user
                 // 2026-10-30: "people have different folders"): the folder's name only, no full path (the hook still
                 // makes the folder)
                 "A built-in style, or add your own crosshair PNGs to the Crosshairs folder"});
    if (h.crosshairDir)
        h.crosshairDir();   // (the settings folder's crosshairs made, so the player finds it)
    {
        std::vector<std::string> names;
        for (int k = 0; k < kSightListN; ++k) names.push_back(sightMenuName(kSightList[k]));
        for (const CustomSight& s : sets) names.push_back("Custom: " + s.name);
        indexed(r, names,
                [S, sets]() {
                    if (S().style == kSightCustom) {
                        const CustomSight* s = findSight(sets, S().custom);
                        return s ? kSightListN + int(s - sets.data()) : -1;
                    }
                    for (int k = 0; k < kSightListN; ++k)
                        if (kSightList[k] == sightStyleKept(S().style)) return k;
                    return -1;
                },
                [S, save, sets](int k) {
                    if (k < kSightListN)
                        S().style = kSightList[k], S().custom.clear();
                    else if (k - kSightListN < int(sets.size()))
                        S().style = kSightCustom, S().custom = sets[size_t(k - kSightListN)].name;
                    save();
                });
        r.back().art = [S, art, sets](int k, int seatArt, int wh, SightArt& out) {
            SeatSight s = S();
            if (k >= 0 && k < kSightListN)
                s.style = kSightList[k], s.custom.clear();
            else if (k >= kSightListN && k - kSightListN < int(sets.size()))
                s.style = kSightCustom, s.custom = sets[size_t(k - kSightListN)].name;
            return art(s, seatArt, wh, out);
        };
    }
    r.push_back({"Color", [S]() { return std::string(kSightColourNames[std::clamp(S().colour, 0, kSightColours - 1)]); },
                 [S, save]() { S().colour = (S().colour + 1) % kSightColours; save(); },
                 "The crosshair's color: the player's own (P1 red, P2 blue, P3 green, P4 yellow) or another"});
    r.back().clickBack = [S, save]() { S().colour = (S().colour + kSightColours - 1) % kSightColours; save(); };
    indexed(r, namesOf(kSightColours, [](int i) { return std::string(kSightColourNames[i]); }), [S]() { return S().colour; },
            [S, save](int k) { S().colour = k; save(); });
    r.back().art = [S, art](int k, int seatArt, int wh, SightArt& out) {
        SeatSight s = S();
        if (k >= 0) s.colour = k;
        return art(s, seatArt, wh, out);
    };
    r.push_back({"Size", [S]() { return capital(kSizeNames[std::clamp(S().size, 0, kSizeSteps - 1)]); },
                 [S, save]() { S().size = (S().size + 1) % kSizeSteps; save(); }, "The aim marker's size (the drawn styles)"});
    indexed(r, namesOf(kSizeSteps, [](int i) { return capital(kSizeNames[i]); }), [S]() { return std::clamp(S().size, 0, kSizeSteps - 1); },
            [S, save](int k) { S().size = k; save(); });
    r.back().art = [S, art](int k, int seatArt, int wh, SightArt& out) {
        SeatSight s = S();
        if (k >= 0) s.size = k;
        return art(s, seatArt, wh, out);
    };
    r.push_back({"Thickness", [S]() { return capital(kThickNames[std::clamp(S().thick, 0, kThickSteps - 1)]); },
                 [S, save]() { S().thick = (S().thick + 1) % kThickSteps; save(); }, "The aim marker's line thickness (the drawn styles)"});
    indexed(r, namesOf(kThickSteps, [](int i) { return capital(kThickNames[i]); }), [S]() { return std::clamp(S().thick, 0, kThickSteps - 1); },
            [S, save](int k) { S().thick = k; save(); });
    r.back().art = [S, art](int k, int seatArt, int wh, SightArt& out) {
        SeatSight s = S();
        if (k >= 0) s.thick = k;
        return art(s, seatArt, wh, out);
    };
    teamFlashRow(r, c, save);   // (the range: the mouse's player is "you", the others show it)
    r.push_back({"Copy to Every Player", nullptr, [&c, sp, save]() {
                     for (int k = 0; k < 4; ++k) c.sights[k] = c.sights[std::clamp(*sp, 0, 3)];
                     save();
                 },
                 "Give every player this player's crosshair (their own colors stay unless a color is chosen)"});
    resetRow(r, h, kResetRange);
    return r;
}

// menufb: the Language page: English and every languages\<code>.txt by its own name (in its own script), the one in
// use marked Current, a sample file marked Sample; the help line shows a line of each in it (Info::preview). A pick
// changes the language at once (the page again in it)
std::vector<Frontend::Extra> menuLanguageRows(LaunchConfig& c, const MenuHooks& h)
{
    const auto save = [h]() { if (h.save) h.save(); };
    std::vector<X> r;
    for (const lang::Info& i : lang::available()) {
        const std::string code = i.code;
        const bool sample = i.sample;
        // relmenu (user 2026-10-30: "players can't tell what each language is"): its own name and the English one
        r.push_back({menuLanguageName(i.name, i.english), [code, sample]() { return code == lang::code() ? lang::tr("Current") : sample ? lang::tr("Sample") : std::string(); },
                     [&c, h, save, code]() {
                         c.language = code;
                         lang::set(code);
                         if (h.languageChanged) h.languageChanged();
                         save();
                         if (h.languagePage) h.languagePage();
                     },
                     i.preview.empty() ? i.name : i.preview});
        r.back().raw = true;   // (its own name: not translated; sweep: its Current / Sample are, above)
    }
    // spanish2 (user 2026-11-06): what Espa\xC3\xB1ol gives with these files and models, one line when it is limited
    if (lang::code() == "es") {
        const bool copy = h.spanishVoices && h.spanishVoices();
        const char* note = !copy ? "The Spanish voices, signs and cards need your Spanish PC copy (the setup's Extras page)."
                           // (spanish3: the arcade models draw the Spanish CD's 2D pictures too; what has none stays)
                           : c.models == 0 ? "With the arcade models PRESS START BUTTON, FREE PLAY, the reload hint, two staff roll cards and the signs in the 3D world stay in English; choose PC models for those."
                                           : nullptr;
        if (note) {
            r.push_back({note, nullptr, nullptr, note});
            r.back().off = [note]() { return std::string(note); };
        }
    }
    return r;
}

// "한국어 (Korean)"; a right-to-left name in a left-to-right menu starts with a left-to-right mark (U+200E, not drawn)
// so it still reads "العربية (Arabic)" from the left
std::string menuLanguageName(const std::string& name, const std::string& english)
{
    if (english.empty() || english == name)
        return name;
    return (render::hasRtl(name) && !lang::rtl() ? "\xE2\x80\x8E" : "") + name + " (" + english + ")";
}

bool isMenuLanguageName(const std::string& text)
{
    const std::string t = text.rfind("\xE2\x80\x8E", 0) == 0 ? text.substr(3) : text;
    for (const lang::Info& i : lang::available())
        if (!i.english.empty() && t == i.name + " (" + i.english + ")")
            return true;
    return false;
}

// mixmodels (GitHub #49, user 2026-11-12): the Mixed Models page: each kind of model from the arcade's set or the PC's
std::vector<Frontend::Extra> menuMixedRows(LaunchConfig& c, const MenuHooks& h)
{
    const auto save = [h]() { if (h.save) h.save(); };
    std::vector<X> r;
    static const char* const kName[kMixCats] = {"Players and Humans", "Creatures", "Bosses", "World", "Effects", "HUD"};
    static const char* const kHelp[kMixCats] = {
        "Rogan, G, Sophie, the researchers and PC Mode's characters",
        "The zombies and the other enemies",
        "The Chariot, the Hangedman, the Hermit and the Magician",
        "The stages, the sky, doors and props; also the full-screen 2D screens (title, chapter cards, GAME OVER)",
        "Blood, shot flashes, sparks, hit marks and splashes",
        "The bullets, life torches, scores, messages and crosshairs over the game"};   // (the user 2026-11-12: a row of its own)
    for (int k = 0; k < kMixCats; ++k) {
        const int bit = 1 << k;
        r.push_back({kName[k], [&c, bit]() { return std::string((c.mixedPc & bit) ? "PC" : "Arcade"); },
                     [&c, save, bit]() { c.mixedPc ^= bit; save(); }, kHelp[k]});
        indexed(r, {"Arcade", "PC"}, [&c, bit]() { return (c.mixedPc & bit) ? 1 : 0; },
                [&c, save, bit](int v) { c.mixedPc = v ? (c.mixedPc | bit) : (c.mixedPc & ~bit); save(); });
        r.back().off = [&c]() { return c.models == 2 ? std::string() : std::string("For Models: Mixed"); };
    }
    // (user 2026-11-13) the PC rows' arcade fallback for what the real PC draws nothing for: the bodies' shadows and the
    // Chariot's armor pieces (GameView; ModelMix::extras)
    r.push_back({"Arcade Extras", [&c]() { return onOff(c.mixExtras); }, [&c, save]() { c.mixExtras = !c.mixExtras; save(); },
                 "On: the PC rows also get the arcade's body shadows and the Chariot's armor pieces, which the PC files lack. Off: as the 1998 PC"});
    listed(r, {"Off", "On"});
    r.back().off = [&c]() { return c.models == 2 ? std::string() : std::string("For Models: Mixed"); };
    resetRow(r, h, kResetMixed);
    return r;
}

std::vector<Frontend::Extra> menuAdvancedRows(LaunchConfig& c, const MenuHooks& h)
{
    const auto save = [h]() { if (h.save) h.save(); };
    std::vector<X> r;
    // rate: the logic's tick rate (arcade 57.52 Hz, what the Model 2 runs; 60 Hz, the PC port's)
    r.push_back({"Game Speed", [&c]() { return std::string(c.gameSpeed < 0 ? "Auto" : c.gameSpeed == 1 ? "60 Hz (PC)" : "Arcade (57.52 Hz)"); },
                 [&c, save]() { c.gameSpeed = c.gameSpeed < 0 ? 0 : c.gameSpeed == 0 ? 1 : -1; save(); },
                 "The game logic's rate. Auto: the arcade's 57.52 Hz, PC Mode the PC port's 60 Hz; or always one of them"});
    listed(r, {"Auto", "Arcade (57.52 Hz)", "60 Hz (PC)"});
    r.push_back({"Music Numbering", [&c]() {
                     static const char* const k[3] = {"Auto", "PC CD", "Saturn"};
                     return std::string(k[std::clamp(c.musicNumbering, 0, 2)]);
                 },
                 [&c, save]() { c.musicNumbering = (c.musicNumbering + 1) % 3; save(); },
                 "How your music files are numbered: Auto, the PC CD's tracks or the Saturn disc's"});
    listed(r, {"Auto", "PC CD", "Saturn"});
    teamFlashRow(r, c, save);
    // trailer (user 2026-10-21): for recording gameplay; F7 in play turns it on / off for that run only
    r.push_back({"Trailer Mode", [&c]() { return onOff(c.trailer); }, [&c, save]() { c.trailer = !c.trailer; save(); },
                 "On: no HUD, subtitles, crosshairs or cursor in play, only the picture (for recording). Key in play: F7"});
    r.push_back({"4P Boss Hit Points", [&c]() { return "+" + std::to_string(c.boss4p) + "% a player"; },
                 [&c, save]() {
                     static const int k[] = {0, 10, 15, 20, 25, 30, 40, 50, 75, 100};
                     int i = 0;
                     while (i < 10 && k[i] <= c.boss4p) ++i;
                     c.boss4p = k[i % 10];
                     save();
                 },
                 "The bosses' extra hit points for each player past two (4 players mode)"});
    {   // (optui: the steps as a list)
        static const int k[] = {0, 10, 15, 20, 25, 30, 40, 50, 75, 100};
        indexed(r, namesOf(10, [](int i) { return "+" + std::to_string(k[i]) + "% a player"; }),
                [&c]() { for (int i = 0; i < 10; ++i) if (k[i] == c.boss4p) return i; return -1; },
                [&c, save](int i) { c.boss4p = k[i]; save(); });
    }
    // cpuai (2026-10-26, user: "3P / 4P too easy"): the creatures take more shots with 3 / 4 players
    r.push_back({"4P Enemy Toughness", [&c]() { return "+" + std::to_string(c.enemy4p) + "% a player"; },
                 [&c, save]() {
                     static const int k[] = {0, 10, 15, 20, 25, 30, 40, 50, 75, 100};
                     int i = 0;
                     while (i < 10 && k[i] <= c.enemy4p) ++i;
                     c.enemy4p = k[i % 10];
                     save();
                 },
                 "The creatures take this many more shots for each player past two (4 players mode; 0: as with two)"});
    {
        static const int k[] = {0, 10, 15, 20, 25, 30, 40, 50, 75, 100};
        indexed(r, namesOf(10, [](int i) { return "+" + std::to_string(k[i]) + "% a player"; }),
                [&c]() { for (int i = 0; i < 10; ++i) if (k[i] == c.enemy4p) return i; return -1; },
                [&c, save](int i) { c.enemy4p = k[i]; save(); });
    }
    experimental(r);
    r.push_back({"Guards (Teaser Cuts)", [&c]() { return onOff(c.cuts); }, [&c, save]() { c.cuts = !c.cuts; save(); },
                 "On (best): the game never waits on a part not ported yet; Off: the original's waits (it may stop there)"});
    resetRow(r, h, kResetAdvanced);
    questRows(r);   // (questui)
    return r;
}

std::vector<Frontend::Extra> menuCoopRows(LaunchConfig& c, const MenuHooks& h)
{
    const auto save = [h]() { if (h.save) h.save(); };
    std::vector<X> r;
    // (uxpolish: the starts first, then the settings they use; the 4 players mode tagged Experimental everywhere)
    r.push_back({"Local 2 Players", []() { return std::string("Start"); }, [h]() { if (h.startCoop) h.startCoop(2); },
                 "Two players on this PC from Chapter 1 (Player 2's input: Options > Controls)"});
    r.push_back({"Local 4 Players", []() { return std::string("Start"); }, [h]() { if (h.startCoop) h.startCoop(4); },
                 "Four players on this PC from Chapter 1 (players 3 / 4: gamepads; Options > Controls)"});
    experimental(r);
    r.push_back({"Online Co-op", []() { return page("Host / Join"); }, [h]() { if (h.online) h.online(); },
                 "Two PCs over the internet or the LAN: host a game or join one (3-4 PCs: Experimental)"});
    // player 2 can also join with key 2; 3 / 4: the experimental 4P mode (docs/coop4.md)
    r.push_back({"Players in Arcade", [&c]() { return std::to_string(c.players); },
                 [&c, save]() { c.players = c.players % 4 + 1; save(); },
                 "How many play from the start of Arcade / Chapter Select (the others join with their start button)"});
    listed(r, {"1", "2", "3", "4"});
    experimental(r, [&c]() { return c.players >= 3; });
    // GitHub #29 (user 2026-11-03): one player in player 2's seat (G, the blue crosshair, the right HUD), as the arcade's
    // player 2 start button alone; at the title the start button pressed picks the seat by itself
    r.push_back({"Solo Player Seat", [&c]() { return std::string(c.soloSeat == 1 ? "Player 2" : "Player 1"); },
                 [&c, save]() { c.soloSeat = c.soloSeat == 1 ? 0 : 1; save(); },
                 "Which seat a 1-player game plays in: Player 2 is G with the blue crosshair (as pressing 2P start alone)"});
    listed(r, {"Player 1", "Player 2"});
    r.back().off = [&c]() { return c.players == 1 ? std::string() : std::string("Only for 1 player"); };
    // computer teammates (local play): player 2 (any game), players 3 / 4 (the 4P mode)
    for (int p = 1; p < 4; ++p) {
        r.push_back({"Player " + std::to_string(p + 1) + ": Human / CPU",
                     [&c, p]() {
                         static const char* const k[5] = {"Human", "CPU Easy", "CPU Normal", "CPU Hard", "CPU Expert"};
                         return std::string(k[std::clamp(c.seatBot[p], 0, 4)]);
                     },
                     [&c, save, p]() { c.seatBot[p] = (c.seatBot[p] + 1) % 5; save(); },
                     "Player " + std::to_string(p + 1) + " played by you or by the computer (local play" +
                         (p >= 2 ? std::string(", 4 players mode)") : std::string(")"))});
        listed(r, {"Human", "CPU Easy", "CPU Normal", "CPU Hard", "CPU Expert"});
        if (p >= 2) experimental(r);
    }
    return r;
}

std::vector<Frontend::Extra> menuBindRows(int p, LaunchConfig& c, BindCapture& cap, const MenuHooks& h)
{
    const auto save = [h]() { if (h.save) h.save(); };
    const auto padsChanged = [h]() { if (h.padsChanged) h.padsChanged(); };
    // the table the pad uses now (Auto: its style's buttons) and the pad's type (the buttons' names)
    const auto padNow = [&c, h](int q) {
        return c.padBinds[q].custom ? c.padBinds[q] : h.padDefaults ? h.padDefaults(q) : PadBinds{};
    };
    const auto padType = [h](int q) { return h.padType ? h.padType(q) : int(SDL_GAMEPAD_TYPE_UNKNOWN); };
    std::vector<X> r;
    const X player{"Player", [p]() { return "Player " + std::to_string(p + 1); },
                   [&cap, h, p]() {
                       cap.cancel("");
                       cap.message.clear();
                       if (h.bindPlayer) h.bindPlayer((p + 1) % 4);
                   },
                   "Whose keys and buttons these are (click: the next player)"};
    const X status{"Status", [&cap]() {
                       std::string m = cap.message.empty() ? std::string("Click a row") : cap.message;
                       if (cap.active())
                           m += " " + std::to_string(cap.secondsLeft(util::menuTicks())) + "s";
                       return m.size() > 22 ? util::utf8Head(m, 21) + "." : m;
                   }, nullptr,
                   "A key / button the row has is taken off, a new one added; ! = used twice"};
    // page 1: the keyboard (12 rows)
    r.push_back(player);
    r.push_back(status);
    for (int a = 0; a < kKeyActions; ++a)
        r.push_back({std::string("Key: ") + keyActionName(a), [&c, &cap, p, a]() {
                         if (cap.active() && !cap.pad() && cap.player() == p && cap.action() == a)
                             return std::string("Press a key");
                         const KeyBinds& k = c.keys[p];
                         bool clash = false;
                         for (int s = 0; s < kKeySlots; ++s)
                             clash = clash || (k.k[a][s] && !keyClash(c.keys, p, a, k.k[a][s]).empty());
                         return (clash ? "! " : "") + keyList(k, a);
                     },
                     [&cap, p, a]() { cap.start(p, a, false, util::menuTicks()); },
                     std::string("Player ") + std::to_string(p + 1) + "'s " + keyActionName(a) +
                         " keys (two at most): click, then press a key (Esc: cancel)" +
                         (a == kActPause ? "; Esc always pauses" : "")});
    r.push_back({"Reset Keys", [&c, p]() { return std::string(c.keys[p] == defaultKeys(p) ? "Defaults" : "Reset"); },
                 [&c, &cap, save, p]() {
                     c.keys[p] = defaultKeys(p);
                     cap.message = "P" + std::to_string(p + 1) + " keys: defaults";
                     save();
                 },
                 "This player's keys back to the defaults"});
    r.push_back({"Reset Everyone", []() { return std::string("Keys + Pads"); },
                 [&c, &cap, save, padsChanged]() {
                     for (int q = 0; q < 4; ++q) {
                         c.keys[q] = defaultKeys(q);
                         c.padBinds[q] = PadBinds{};
                     }
                     cap.message = "Everyone: defaults";
                     save();
                     padsChanged();
                 },
                 "Every player's keys and pad buttons back to the defaults"});
    // page 2: the gamepad
    r.push_back(player);
    r.push_back(status);
    for (int a = 0; a < kPadActions; ++a) {
        static const char* const kHelp[kPadActions] = {
            "shoot", "reload", "start / join / continue (in play: the pause)", "pause", "put the crosshair in the middle",
            "hold the gyro (the ratchet; a tap: the middle)", "slow the aim while held (precise)"};
        r.push_back({std::string("Pad: ") + padActionName(a), [&cap, padNow, padType, p, a]() {
                         if (cap.active() && cap.pad() && cap.player() == p && cap.action() == a)
                             return std::string("Press a button");
                         const PadBinds b = padNow(p);
                         uint32_t others = 0;
                         for (int o = 0; o < kPadActions; ++o)
                             if (o != a) others |= b.mask[o];
                         return ((b.mask[a] & others) ? "! " : "") + padList(b.mask[a], padType(p));
                     },
                     [&cap, p, a]() { cap.start(p, a, true, util::menuTicks()); },
                     std::string("The buttons that ") + kHelp[a] + ": click, then press one on the pad (Esc: cancel)"});
    }
    r.push_back({"Reset Pad", [&c, p]() { return std::string(c.padBinds[p].custom ? "Reset" : "Auto"); },
                 [&c, &cap, save, padsChanged, p]() {
                     c.padBinds[p] = PadBinds{};
                     cap.message = "P" + std::to_string(p + 1) + " pad: Auto";
                     save();
                     padsChanged();
                 },
                 "Auto: the buttons of the pad's control style (Controller page); click to undo every change"});
    bool pad = false;   // (setsplit: the list's groups: the keyboard's rows, then the gamepad's from its Player row)
    for (size_t i = 0; i < r.size(); ++i) {
        pad = pad || (i > 0 && r[i].name == r[0].name);
        r[i].section = pad ? "Gamepad" : "Keyboard";
    }
    return r;
}

const char* padFieldHelp(const char* key)
{
    static const struct { const char* key; const char* help; } k[] = {
        {"style", "How the pad aims: a stick, the gyro, the gyro + a stick, or the touchpad"},
        // sens36 (GitHub #36): each input its own whole speed (was speed / fine / aimsens / sticksens / gyrosens / touchsens)
        {"aimstick", "How fast the aiming stick moves the crosshair, on its own (100%: the default)"},
        {"aimfine", "How fast the fine-aim stick moves the crosshair, on its own (100%: the default)"},
        {"aimgyro", "How far the crosshair moves as you turn the pad, on its own (100%: the default)"},
        {"aimtouch", "How fast the trackpad moves the crosshair, on its own (100%: the default)"},
        {"vert", "The vertical sensitivity against the horizontal"},
        {"invert", "Turn the aim's horizontal or vertical direction around"},
        {"stick", "Which stick aims (or fine-aims)"},
        {"dead", "The sticks' dead zone in the middle"},
        {"curve", "The stick's response curve (Linear: no acceleration)"},
        {"smooth", "Smooth the gyro's tiny jitter (adds a little lag)"},
        {"space", "World: up stays up when the pad is tilted; Local: the pad's own axes"},
        {"shoot", "The button that shoots"},
        {"touch", "The touchpad: off, a pointer, or a trackpad"},
        {"touchclick", "The touchpad's click: reload or shoot"},
        {"trigger", "How far the trigger goes in before it fires"},
        {"adaptive", "DualSense: the trigger's gun-like resistance"},
        {"rumblehit", "Vibration when you are hit"},
        {"rumbleenemy", "Vibration when your shot hits an enemy"},
        {"rumblereload", "Vibration when you reload"},
    };
    for (const auto& e : k)
        if (key && std::strcmp(key, e.key) == 0)
            return e.help;
    return "A controller setting (click: the next value)";
}

} // namespace hotd::game

namespace hotd::game {

std::vector<std::string> menuRankingTables()
{
    std::vector<std::string> t;
    for (int four = 0; four < 2; ++four)
        for (int p = 0; p < kSonicPresets; ++p)
            t.push_back(four ? (p ? std::string("4 Players: ") + sonicName(p) : std::string("4 Players"))
                             : (p ? std::string("Sonic Mode: ") + sonicName(p) : std::string("Arcade Mode")));
    return t;
}

// menus3 (user 2026-10-28): the settings' pictures (preview_art.h): "models_<m>" / "blood_<k>" -> the in-memory key
// "<kind>|<models>|<blood colour 0xRRGGBB>|<sight>" (the sight: player 1's crosshair setting), "" for another name
std::string previewKey(const std::string& name, const LaunchConfig& c, bool pcOk)
{
    const size_t u = name.find('_');
    if (u == std::string::npos)
        return std::string();
    const std::string kind = name.substr(0, u);
    const int k = std::atoi(name.c_str() + u + 1);
    int m = c.models == 1 && pcOk ? 1 : 0;
    uint32_t blood = 0;
    if (kind == "models" && k >= 0 && k < 2)
        m = k;
    else if (kind == "blood" && k >= 0 && k < 6)
        blood = previewBloodRgb(k, c.bloodRgb);
    else if (kind == "marks" && k >= 0 && k < 2)   // fxux: "marks|<models>|<0 / 1>" (no crosshair: as the game drew it)
        return "marks|" + std::to_string(m) + "|" + std::to_string(k);
    else if (kind == "transp" && k >= 0 && k < 4 && m == 0) {   // fxux: the list's order Auto, Dots, Smooth, Dark Edges
        static const int kMode[4] = {2, 2, 1, 0};   // (Auto with the arcade models: Arcade Dots)
        return "transp|0|" + std::to_string(kMode[k]);
    } else
        return std::string();
    const SeatSight& s = c.sights[0];
    char b[160];
    std::snprintf(b, sizeof b, "%s|%d|%06X|%d,%d,%d,%d,%s", kind.c_str(), m, unsigned(blood), s.style, s.size, s.thick, s.colour,
                  s.custom.c_str());
    return b;
}

std::string previewBaseFile(const std::string& dir, int models, int kind, int variant)
{
    const std::string mm = models == 1 ? "pc" : "arcade";
    if (kind == kPreviewMarks || kind == kPreviewTransp)
        return dir + (kind == kPreviewMarks ? "/marks_" : "/transp_") + mm + "_" + std::to_string(variant) + ".png";
    if (kind == kPreviewSubs)
        return dir + "/subs_arcade_" + std::to_string(variant) + ".png";
    return dir + (kind == kPreviewModels ? "/bridge_" : "/base_") + mm + ".png";
}

std::string previewKeyFile(const std::string& dir, const std::string& key)
{
    const size_t a = key.find('|');
    if (a == std::string::npos)
        return std::string();
    const int m = std::atoi(key.c_str() + a + 1);
    const std::string kind = key.substr(0, a);
    const size_t b = key.find('|', a + 1);
    const int v = b == std::string::npos ? 0 : std::atoi(key.c_str() + b + 1);
    if (kind == "marks" || kind == "transp")
        return previewBaseFile(dir, m, kind == "marks" ? kPreviewMarks : kPreviewTransp, v);
    return previewBaseFile(dir, m, kind == "models" ? kPreviewModels : kPreviewBlood);
}

bool previewRender(const std::string& key, const std::string& dir, const LaunchConfig& c, const MenuHooks& h,
                   std::vector<uint8_t>& rgba, int& w, int& hgt)
{
    const size_t a = key.find('|');
    if (a == std::string::npos)
        return false;
    const int m = std::atoi(key.c_str() + a + 1);
    const size_t b = key.find('|', a + 1);
    const uint32_t blood = b == std::string::npos ? 0 : uint32_t(std::strtoul(key.c_str() + b + 1, nullptr, 16));
    // the bases read once per file (a new one: its time changed)
    static std::map<std::string, std::pair<std::filesystem::file_time_type, PreviewImg>> bases;
    const int kind = key.compare(0, 7, "models|") == 0 ? kPreviewModels : key.compare(0, 6, "marks|") == 0 ? kPreviewMarks
                     : key.compare(0, 7, "transp|") == 0 ? kPreviewTransp : kPreviewBlood;   // (prevbridge: Chapter 1's bridge)
    const std::string f = previewKeyFile(dir, key);
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(f, ec);
    if (ec)
        return false;
    auto it = bases.find(f);
    if (it == bases.end() || it->second.first != t) {
        PreviewImg img;
        std::string err;
        if (!readPngRgba(f, img.w, img.h, img.rgba, err) || img.w <= 0)
            return false;
        it = bases.insert_or_assign(f, std::make_pair(t, std::move(img))).first;
    }
    if (kind == kPreviewMarks || kind == kPreviewTransp) {   // fxux: the picture as the game drew it
        rgba = it->second.second.rgba, w = it->second.second.w, hgt = it->second.second.h;
        return w > 0;
    }
    SightArt art;
    std::vector<CustomSight> sets = h.customSights ? h.customSights() : std::vector<CustomSight>();
    seatSightArt(c.sights[0], m == 1, h.sightSprites ? h.sightSprites() : nullptr, sets, 0, it->second.second.h * 2, art);   // (the sight a little bigger than the game draws it, to be seen)
    PreviewImg o = previewCompose(it->second.second, blood, art, kind);
    rgba = std::move(o.rgba), w = o.w, hgt = o.h;
    return w > 0;
}

} // namespace hotd::game

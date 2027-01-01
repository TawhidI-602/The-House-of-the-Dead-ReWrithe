// ReWrithe's Gallery (ROADMAP "Future: gallery mode"; our own, not in either original): the game's characters, creatures,
// bosses, items and cut content one at a time in 3D, from the player's own files (arcade ROMs or the 1998 PC release,
// switchable), turning, zoom, their motions (the arcade's skeletons and motions, assets/arcade_anim.h, pose both
// sources: the PC creature meshes share the arcade's object IDs), an info panel (name, chapters, hit points, a short
// line of our own) and a choice of backgrounds (the game's own skies, plain colours). The front end draws the page
// around it (Frontend::screenGallery: the categories on the left, the Cut-scenes page is the last one); this class
// loads the models (the chapter stage each one appears in, per source), poses them and draws them into a window
// rectangle. (gallery2, 2026-10-21: categories, info panel, items, cut content, backgrounds, smooth turn / zoom.)
// (The PC release hides a simpler viewer of its own, Creature Test: Ctrl + CREATURE at the main menu, THOTD.EXE
// 0x422324; tip from YouTube commenter RUNESA. Its 1:1 port is separate; this is our own mode.)
#pragma once

#include "assets/arcade_anim.h"
#include "assets/arcade_loader.h"
#include "assets/pc_loader.h"

#include "assets/rig.h"
#include "assets/rig_mix.h"
#include "game/charmaker.h"

#include <cmath>
#include "game/cosmods.h"

#include "render/renderer.h"

#include <array>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace hotd::game {

// the Gallery's categories, in the page's order (the Cut-scenes page, Frontend::screenScenes, comes after them)
// gallery3 (user 2026-12-21: "hotd2 needs its own section"): the HOTD2 section's four categories come after Cut Content; they
// have entries only when an On mod provides HOTD2 content (galleryRegisterMods), so the Gallery with no mods is unchanged
enum GalleryCategory : int { kGalPlayers, kGalHumans, kGalCreatures, kGalBosses, kGalItems, kGalCut,
                             kGalH2Players, kGalH2Humans, kGalH2Creatures, kGalH2Bosses, kGalH2Items, kGalCategories };   // (h2front: kGalH2Items: mods' [item]s)
const char* galleryCategoryName(int c);   // "Players", "Humans", ... "Cut Content", "HOTD2 Players" ... (the info panel's group)
const char* galleryCategoryLabel(int c);  // the page's column label: "Players" ... (the HOTD2 section's too: its section says whose)
inline bool galleryIsHotd2(int c) { return c >= kGalH2Players && c < kGalCategories; }
// the Gallery's two sections: 0 HOTD1 (the first six categories), 1 HOTD2 (the last five; only with HOTD2 entries)
bool galleryHasHotd2();
// the categories a section's column lists (HOTD2: only the ones with entries) and the whole Tab / Q / E order (both sections)
std::vector<int> galleryCategoriesOf(int section);
std::vector<int> galleryCategoryOrder();
// the page's category column for the shown category: the section's categories' labels and numbers, the section (0 / 1), and
// whether the section switch is offered (HOTD2 entries exist)
void galleryColumnInfo(int category, std::vector<std::string>& names, std::vector<int>& ids, int& section, bool& sections);
// the category a Tab / Q / E step from `category` reaches in galleryCategoryOrder (dir +1 / -1); -1 past either end
int galleryStepCategory(int category, int dir);

struct GalleryEntry {
    const char* key;        // stable name for launcher.ini (gallery=): "t11", "coin" ...
    const char* name;       // the official name where one is known (docs/names.md), else the developers' (marked)
    int category;           // GalleryCategory
    int type;               // arcade creature type (assets/arcade_categories.cpp); -1: still models (`models`)
    int chapter;            // 0-3: the chapter stage its models / texture sets are loaded from
    const char* motions;    // motion name prefixes ("MO_z_ben_ MO_z_walk"): its own motions first; empty: every fitting one
    const char* where;      // the chapters it appears in ("1, 2"), "" not known
    const char* facts;      // hit points / notes from the decompilation ("" none)
    const char* text;       // the description (ours, plain; guesses say so)
    const char* models = "";   // still models: object IDs in hex, one per step ("D12 D13": the damage steps)
    int area = 0;              // still models: the arcade texture area they are drawn in (0: the model's own set)
    const char* rows = "";     // still models: the colour rows of that area ("row:entry ...", as GalleryLook)
    bool clay = false;         // drawn untextured in one light colour (cut types whose textures the game never loads)
    float yaw = 0, pitch = 0;  // still models: their front (degrees: a turn from the first view; the pitch, 0 the usual)
    bool spin = false;         // twgallery: the slow turn is on while this entry is shown (the typewriter: all its sides)
    // gallery3, the HOTD2 section: a mod's rig drawn on the body of `type` with its motions: rigKind 1 a mod [character]
    // (rigIndex: game/modchars.h list index), 2 a replacing [rig] (rigIndex: its place among the On mods' rigs, rigKey's)
    int rigKind = 0, rigIndex = -1;
    bool levelGun = false;     // a still gun model (muzzle -y, slide +z) laid level: muzzle +z, slide up
    const char* file = "";     // h2front: a mod's [item]: its model file (`models`: the ID it is given in the stage, kGalItemModel up)
};
constexpr uint32_t kGalItemModel = 0xF2170000u;   // h2front: + n: the On mods' [item]s, in the entries' order
// a mod item's models: each ID in `models` with its file (`file`: one a line); empty for the game's own entries
std::vector<std::pair<uint32_t, std::string>> galleryItemModels(const GalleryEntry& e);
const std::vector<GalleryEntry>& galleryEntries();
// the first chapter HOTD1's creature or person of type `type` appears in, by its entry's "Appears" line; 99: never (cut), 100: no entry
int galleryFirstChapter(int type);
// gallery3: the On mods' HOTD2 entries (franchise = HOTD2: a [character]'s own, or its mod's) after the HOTD1 ones: the
// mods' characters by their group (and their rig's HOTD2 file family: agents, bosses), the mods' replacing rigs on the
// HOTD1 body they replace. Call after the mods and modchars::load are set up (again when they change)
// (rigTypesOf: game/rigswap.h: the HOTD1 body types a [rig]'s replaces = name stands for)
void galleryRegisterMods(const std::function<std::vector<int>(const std::string&)>& rigTypesOf);

// the in-game look of a creature type (galleryLook, gallery.cpp): the arcade texture area it is drawn in (0: the model's own set)
// and the colour rows the event scripts swap in there ("row:entry ...", Runtime::colorRows' keys)
struct GalleryLook {
    int area = 0;
    const char* rows = nullptr;
};
GalleryLook galleryLook(int type);

// gallery blood (user 2026-11-03: "look at a creature in each blood colour"): the Gallery's own blood settings, seeded
// from Options (Blood Color, its custom colour, Blood Particles) and Mods (Rainbow Blood) each time the Gallery opens and
// never saved: what the player tries here does not change the game's settings
struct GalleryBlood {
    int color = 0;            // Options' Blood Color: 0 Red, 1 Green, 2 Blue, 3 Purple, 4 Yellow, 5 Custom
    int rgb = 0xFFFFFF;       // the custom colour 0xRRGGBB
    RainbowBloodSettings rainbow;   // Rainbow Blood (on, Colours, Speed, Creature Blood)
    bool particles = true;    // Blood Particles: the drips from the cut joints and the burst of a new damage step
    bool operator==(const GalleryBlood& o) const
    {
        return color == o.color && rgb == o.rgb && rainbow.on == o.rainbow.on && rainbow.together == o.rainbow.together &&
               rainbow.speed == o.rainbow.speed && rainbow.creature == o.rainbow.creature && particles == o.particles;
    }
};
const char* galleryBloodColorName(int c);      // "Red" ... "Custom"
// the Gallery's color from the game's own blood code (main.cpp bloodOf: Options' 0-4, or PcConfig::kBloodCustom | RGB, which
// an On pack's creature blood is): the Gallery shows what bleeds in play, not Options' row under a pack
void galleryBloodColor(GalleryBlood& gb, int code);
const char* galleryRainbowSpeedName(float s);  // "Still" / "Slow" / "Normal" / "Fast"
float galleryRainbowSpeedStep(float s, int dir);
const char* galleryCreatureBloodName(int c);   // "Own Colour Each" / "Rainbow Cycle" / "Off"

// gallery dismemberment (user 2026-11-03): the damage and part-loss models the game swaps in when a part is shot, from
// its own tables (part_hit 0x68010: part_replacement 0x11DFF0 by type and part class, the per-type damage routines
// 0xC66A0 that cut the head / arms off at their models, the head's blow-off step 0x135940), grouped by body part
enum GalleryPart : int { kPartHead, kPartRightArm, kPartLeftArm, kPartBody, kPartLegs, kGalleryParts };
const char* galleryPartName(int p);   // "Head", "Right Arm" ...

// the window's backgrounds (Gallery::background): 0 the dark default, then the game's skies, then plain colours
int galleryBackgroundCount();
const char* galleryBackgroundName(int b);

class Gallery {
public:
    struct Paths {
        std::string regions, dumps, texsets;   // the arcade's (GameView::init's), empty regions: no arcade source
        std::string pc;                        // the PC install, empty: no PC source
        int blood = 0;                         // PcConfig::blood
    };
    // the animations and the renderer (a GL context must be current); the stages load on first use
    // menulag (2026-12-22): false: the stages load without the mods (no mods' build at the upload, no rig slots): the PC
    // Mode extras' portraits, kept in the settings folder whatever mods are on, are the game's own (with the HOTD2 pack
    // its build made them take seconds of the menu's frames, and the kept pictures showed the pack's parts with it off)
    bool mods = true;
    // h2front: the On HOTD2 mods' pictures and models are left out (the Gallery page: its HOTD1 side stays HOTD1's; set before
    // open); the Character Maker's and the cards' own Galleries draw what a game draws
    bool ownHotd1 = false;
    bool open(const Paths& p, std::string& err);
    void close();   // GPU objects and every loaded stage
    bool isOpen() const { return open_; }

    int count() const { return int(galleryEntries().size()); }
    int index() const { return index_; }
    void select(int i);
    bool selectKey(const std::string& key);    // the entry with that key (false: none, nothing changes)
    // one model with its own mods (gallery_subject.cpp; the pack page's preview): loaded alone, in a stage of its own
    // that holds only what it needs, the last few kept
    struct SubjectAsk {
        std::string sig;                 // names it: the same sig, the same picture
        std::string entry;               // the entry whose body it is; "": the models of `still`
        std::vector<uint32_t> still;     // object IDs, the first one shown
        struct Beside { uint32_t id = 0; float pos[3] = {}; };
        std::vector<Beside> beside;      // models drawn with it, moved by pos (a car's door)
        bool spin = false;               // it turns slowly all round (the page does it)
        std::string rig;                 // a replacing rig's file among the view's ("": the body's own parts)
        std::vector<ModPack> view;       // the mods it is built with
        float yaw = 0;                   // the rig's front (game/h2idle.h)
        bool levelGun = false;           // GalleryEntry::levelGun
        std::string motion;              // one of HOTD1's motions it stands in first, a rig too ("": its own idle)
        bool blood = false;              // the pack page's Blood part: the blood's own models too, shown again and again (draw)
    };
    // the view nearer (dist: 1 the whole model), its middle that much higher (in the picture's heights)
    void look(float dist, float up) { wantDist_ = dist, wantPanY_ = up; }
    bool showSubject(const SubjectAsk& a);   // false: no such entry
    std::vector<uint32_t> entryModels(const GalleryEntry& e) const;   // its object IDs (a skeleton's, or a still entry's)
    // the models of the next looks, read ahead on a worker one at a time (poll: a frame's step of that)
    void prefetch(std::vector<SubjectAsk> next);
    void pollSubjects();
    // the sig of the subject the last draw() drew ("": none, not read yet)
    const std::string& drawnSubject() const { return drawnSubject_; }
    std::string key() const { return galleryEntries()[size_t(index_)].key; }
    // previous / next entry inside the current category (wraps)
    void step(int dir);
    // categories: the current one, the entry's place in it, another one (its last-seen entry, else its first)
    int category() const { return galleryEntries()[size_t(index_)].category; }
    int indexInCategory() const;
    int countInCategory(int c) const;
    void selectCategory(int c);
    // gallery3: the sections (0 HOTD1, 1 HOTD2): the one the shown entry is in, another one (its last-seen category, else its first)
    int section() const { return galleryIsHotd2(category()) ? 1 : 0; }
    void selectSection(int s);
    Source source() const { return source_; }
    bool hasSource(Source s) const { return s == Source::Arcade ? bool(arcade_) : bool(pc_); }
    void setSource(Source s);
    void toggleSource() { setSource(source_ == Source::PC ? Source::Arcade : Source::PC); }
    void nextMotion(int dir);
    // gallery3 (user 2026-10-21, a model viewer like Resident Evil Requiem's): the motion and the slow turn are off
    // until the player turns them on (Space / T); the object lives for the whole run, so the choice is kept for the
    // session (not saved)
    bool playing = false;    // the motion runs (false: holds its frame)
    bool autoTurn = false;   // the model turns slowly (turning it by hand stops it)
    // makerpolish (the Character Maker's turntable): the model sways from 3/4 left to 3/4 right through its front (as the
    // character cards face the player) instead of turning all the way round; turning it by hand stops it
    bool sway = false;
    float swayTime = 0;   // (seconds into the sway: 0 its front)
    // the front the sway turns about, degrees from the model's: the standing motions hold the body turned (measured
    // pictures, makerpolish: the players' stand and the zombies' stance face the camera at -40, the women at -20)
    float swayCenter = 0;
    // galanim (game/gallery_clips.h): a HOTD2 rig with clips of its own plays them (kGalAnimOwn, the default) or HOTD1's
    // motions retargeted (kGalAnimHotd1); kept for the session. ownClips: this entry shows its own clips now
    int animations = 0;
    bool hasOwnClips() const;
    bool ownClips() const;
    void cycleAnimations() { animations = (animations + 1) % 2, clipT_ = 0; }
    // h2front (testing: HOTD_GALLERY_CLIPAUDIT=<tsv>): every HOTD2 entry's own clips as drawn: per clip at its start, 1/3, 2/3 and
    // end the lean of the body (hips -> head) off the vertical in degrees and its lean toward its front; the lines written
    int clipAudit(const std::string& file);
    void setClipTime(float seconds) { clipT_ = seconds; }   // (testing: HOTD_GALLERY_CLIPTIME)
    float clipSpeed = 1;     // the own clips' speed (x their own rate)
    int light = 0;           // the light: 0 the game's (straight up), 1-8 from the side, 45 degrees apart round the view
    void nextLight() { light = (light + 1) % 9; }
    std::string lightLabel() const;   // "Game" / "Side 1" ...
    int background = 0;      // galleryBackgroundName
    bool clayCut = false;    // the cut creatures untextured, as the Gallery first drew them (key U; gallery_cut.h)
    void cycleBackground(int dir);
    // regallery (the Remake style's Gallery, Frontend::galleryRE): the plain backgrounds as a dark stage in the manner
    // of the Resident Evil remakes' galleries: a soft light on the wall behind the model and a pool of it on the floor,
    // a faint floor reflection, the model fading / sliding in on a new entry; rePanels (window pixels): the page's left
    // column's right edge, its file panel's left edge (>= the width: none) and its controls' top, shaded over it all
    bool reStage = false;
    float rePanels[3] = {};

    // dyaw / dpitch in radians; zoom: factor (>1 nearer). The view eases to the wanted angles / distance (smooth);
    // turnNow: the mouse drag, at once
    void turn(float dyaw, float dpitch);
    void turnNow(float dyaw, float dpitch);
    // the shown model's front (degrees from the first view, for faceYaw): an item's labelled side, a rig's idle way
    float frontYaw() const { return entryNow().yaw; }
    float rainbowPhase() const { return opt_.rainbow == 1 || opt_.rainbow == 2 ? opt_.rainbowPhase : -1.0f; }   // (the last picture's; -1: no rainbow)
    void faceYaw(float deg) { wantYaw_ = 3.14159265f + deg * 3.14159265f / 180.0f, autoTurn = sway = false; }   // makerpolish (testing): from the front
    float headOffDeg() const { return headOff_; }   // makerpolish (testing): the custom head's turn off its own motions' (-1 none)
    // makerpolish (testing): the view's turn from the model's front, degrees in -180..180
    float yawFromFrontDeg() const { return std::remainder(yaw_ - 3.14159265f, 6.2831853f) * 57.29578f; }
    void zoom(float factor);
    // pan: the model moved on the screen (dx right, dy down) in the rectangle's heights, eased; panPixels: by pixels
    // of the last drawn rectangle, at once (the mouse)
    void pan(float dx, float dy);
    void panPixels(float dx, float dy);
    void resetView();   // the front, the first zoom, no pan
    void settle() { yaw_ = wantYaw_, pitch_ = wantPitch_, dist_ = wantDist_, panX_ = wantPanX_, panY_ = wantPanY_, fadeIn_ = 1; }   // the view where it eases to, at once

    void update(float dt);
    // draws the model into the window rectangle (x, y from the window's top left, pixels); ww x wh the window.
    // gallery3: the plain backgrounds softly lit (brighter round the model, a shadow under its feet), a vignette over
    // every one; lift: the bottom part of the rectangle kept for text (a fraction: the model is framed above it)
    // frame (x, y, w, h, window pixels, optional): the model framed there instead, the backdrop still over (x, y, w, h)
    void draw(int ww, int wh, int x, int y, int w, int h, float lift = 0, const int* frame = nullptr);

    // ---- gallery3, the Remake layout (Frontend::screenGalleryRemake; optional, launcher.ini gallerylayout=1) ----
    // the entries' portraits for its grid: kThumbW x kThumbH RGBA (transparent round the model; Cut Content: a dark
    // silhouette), made a few per frame by makeThumbs (call before the frame is drawn: it draws in the window's corner)
    static constexpr int kThumbW = 50, kThumbH = 70;
    const std::vector<uint8_t>* thumb(int entry) const;
    void makeThumbs(int ww, int wh, int category, int most);
    // pmfix2: a portrait of creature type `type` (the PC Mode extras'; game/pm_portraits.cpp) drawn as entry `entry`
    // (its chapter stage; the type's own skeleton, motions `motions` and look), w x h RGBA, alpha 0 round the model; the
    // camera: yaw / pitch in degrees from its front, dist and panY as the window's view (1: the whole model framed)
    bool makePortrait(int type, int entry, const char* motions, int w, int h, float yawDeg, float pitchDeg, float dist,
                      float panX, float panY, std::vector<uint8_t>& rgba);
    // portraits2: makePortrait's head-aimed camera (the PC's portraits: the same head size and place for every body):
    // fovY in degrees; dist / panX / panY then in head heights from the head's middle; the head turned round the neck
    // (degrees, world axes), the motion's frame, the light (degrees round from the camera's side, its height; < 0:
    // straight down as the game's creatures)
    struct PortraitHead {
        bool on = false;
        float fovDeg = 30, headYaw = 0, headPitch = 0, headRoll = 0;
        int frame = 1;
        float lightDeg = -1, lightUp = 0.574f;
        float rigTop = 0.05f, rigHeight = 0;   // h2front: a rig's head: its top and its height in the picture's heights (0: by its neck)
        bool asPlaced = false;   // a rig with the body's own joints, number for number: each bone exactly where that part is drawn, the camera the body's
        float armDrop = 0, armDropX = 0;   // (the shoulders turned down: round the world z / x axes)
    };
    PortraitHead portraitHead;
    // creator: one of the backgrounds alone (galleryBackgroundName's number; no model), w x h RGBA, softened by `blur` pixels:
    // the game world behind the Character Creator's parts. false: not in the player's files
    bool makeWorld(int bg, int w, int h, float yawDeg, float pitchDeg, int blur, std::vector<uint8_t>& rgba);
    // charmaker (the Character Maker's preview, game/charmaker.h): a custom character drawn in place of the entry (its
    // body's skeleton and motions, each node's model from its slot's source type, the body shape, the colors), from
    // Chapter 4's stage (every texture area); null: the entries as before. A new body or group picks its motions again
    void setCustom(const charmaker::Preset* p);
    // rigchars: a rig mod character (game/modchars.h index; -1 none) drawn in place of the entry's parts, its rig posed by
    // the entry's placements (assets/rig.h): the Character Select cards' pictures (makePortrait)
    void setRigChar(int index);
    // gallery3: any entry's rig (GalleryEntry::rigKind / rigIndex; kind 0: none), drawn on the entry's own body
    void setRig(int kind, int index, int bodyType = -1);
    bool customOn() const { return customOn_; }
    // creator (user 12-22, the Character Creator's page): the model drawn over what the window shows (no backdrop, no
    // vignette: the page draws its own light and floor shadow), framed by the height alone: the body at 100 % fills
    // kOverlayFill of the rectangle's height round its middle, so a taller character is taller on the page
    bool overlay = false;
    float overlayGround = 0.02f;  // creator: where the ground he stands on is, as a share of the rectangle's height over its bottom (his shadow's middle)
    float overlayDeep = 0.022f;   // (how far under that ground a foot nearer the camera may be drawn: 8 units of the page)
    float overlayGap = 0, overlayLow = 0;   // (testing: his lowest point over that ground, in the world and as drawn; shares of the height)
    static constexpr float kOverlayFill = 0.93f, kOverlayFloor = 0.02f;   // (his feet that much of the height over its bottom)
    int mixSlot = -1;             // creator: onlySlot of a character of a pack's parts (rig::MixSlot; -1 all)
    int onlySlot = -1;            // creator: only this slot's parts drawn and framed (charmaker::Slot; -1 all): the Top / Bottom photographs
    uint32_t hideClasses = 0;     // (testing: parts of these part classes left out, a bit each)
    int portraitFrame = 0;        // (testing: makePortrait's motion frame without the head camera)
    bool oneSample = false;       // (testing: makePortrait without its 2 x 2 smoothing: each pixel one texel's color)
    int gameWound = -2;           // creator2: the wounds of a custom character on Default as the game draws them (0xRRGGBB, -1 red, charmaker::kBloodRainbow); -2: by the Gallery's own blood
    int flatColors = 0;           // (testing: 1 a recolored pixel is the chosen color itself: which pixels each color reaches; 2 / 3 its texel / its texture)
    bool slotColors = false;      // (testing: every pixel of a part in its slot's color, the skin too: who draws what)
    bool portraitShape = false;   // (testing: makePortrait with the custom character's height, build and head size)
    const CreatureAnimations& motionData() const { return anim_; }
    const StageData* customStage() { return stage(source_, 3); }   // (testing: the stage a custom character is drawn from)
    // the entry's weak-point card: the boss intro's own pictures (the arcade's sprites drawn from the PC files' copies;
    // null when the entry has none or there are no PC files)
    const std::vector<uint8_t>* card(int& w, int& h);
    // a 640 x 480 RGBA page drawn in three parts: [0, 200) at the window's left edge, [200, 440) in the middle, [440,
    // 640) at the right edge, at the window's height (4:3 and narrower: as one picture). splitRect: the parts' window
    // x and the scale (Frontend's coordinates -> window pixels)
    void drawSplit(const std::vector<uint8_t>& rgba, int ww, int wh);
    static void splitRect(float ww, float wh, float& scale, float x0[3], float& y0);

    std::string name() const;
    std::string text() const;
    std::string group() const;         // the category's name
    std::string where() const;         // "Chapters 1, 2" / "" not known
    std::string facts() const;
    std::string motionLabel() const;   // "3 / 12:  Walk  (z_walk_g)"; still models: "Step 2 / 4" or ""
    std::string sourceLabel() const;   // "Arcade" / "PC"
    std::string status() const { return status_; }   // empty, or why nothing is drawn

    // ---- gallery blood (GalleryBlood: the Gallery's own, seeded at open by the host) ----
    // what the open entry bleeds: the color picked here; until then HOTD1's own Blood Color for HOTD1's creatures, a pack's
    // Creature Blood for HOTD2's, a body's own (game/body_blood.h) for the recap's
    GalleryBlood blood() const;
    void startBlood(const GalleryBlood& b);   // as the Gallery opens: HOTD1's own color, nothing picked yet
    // a change shows at once: the arcade models' blood entry and wound rows next frame, the PC models' blood pages
    // reloaded when their colour changes (the PC loader tints them at the load, as the game does)
    void setBlood(const GalleryBlood& b);
    std::string bloodLabel() const;    // "Green", "Custom", "Rainbow"

    // ---- gallery dismemberment (GalleryPart; creatures only) ----
    // per body part a state: 0 whole, 1 .. damageSteps the game's damage models in order, damageSteps + 1 "Off" when
    // partCanGo (the part cut away, as the game's damage routines / the head's blow-off do). A body step the game ties
    // to a part loss (the zombies' last chest model: the head and both arms) takes those parts with it, as in play.
    // Every part whole again on a new entry
    bool hasDamage() const { return dmg_.any; }
    int damageSteps(int part) const;
    bool partCanGo(int part) const;
    int damageStates(int part) const { return damageSteps(part) + (partCanGo(part) ? 1 : 0); }   // (the last state)
    int damage(int part) const { return part >= 0 && part < kGalleryParts ? dmgStep_[part] : 0; }
    void stepDamage(int part, int dir);   // wraps
    void resetDamage();
    std::string damageLabel(int part) const;   // "Whole", "Damage 2", "Off", "-" (no models)
    std::string damageNote() const;            // "" or why there is nothing to change ("No damage models ...")
    int damagePart = 0;   // the part the keys step (Z: the next part, X / Shift+X: its state; Shift+Z: all whole)

private:
    struct Subject {
        std::string sig, models, motion;
        bool blood = false;
        std::vector<SubjectAsk::Beside> beside;
        GalleryEntry entry{};
        std::vector<ModPack> view;
    };
    struct Built {
        std::unique_ptr<StageData> sd;
        StageReplacements repl;
    };
    struct Job {
        std::shared_ptr<Subject> one;
        std::future<Built> built;
    };
    std::shared_ptr<Subject> subject_;
    std::map<std::string, std::unique_ptr<StageData>> subjects_;
    std::vector<std::string> subjectUse_;   // the kept stages, the longest unused first
    std::unique_ptr<ArcadeSource> ahead_;   // the worker's own reader
    std::unique_ptr<Job> job_;
    std::vector<SubjectAsk> next_;
    std::string drawnSubject_;
    const std::vector<ModPack>& view() const;   // the mods of what is drawn
    std::shared_ptr<Subject> makeSubject(const SubjectAsk& a) const;
    void startSubject(std::shared_ptr<Subject> one);
    const StageData* subjectStage(Source s, int chapter);
    void releaseSubject(StageData& sd);
    const StageData* keepSubject(const std::string& sig, std::unique_ptr<StageData> sd);
    void dropSubjects();
    std::unique_ptr<StageData> prepareStage(Source s, int chapter, AssetSource* src, ArcadeSource* arc, const Subject* one) const;
    void finishStage(Source s, int chapter, StageData& stage);
    const StageData* stage(Source s, int chapter);
    void pick();   // the entry's motions and framing
    bool open_ = false;
    Paths paths_;
    std::unique_ptr<ArcadeSource> arcade_;
    std::unique_ptr<PcSource> pc_;
    std::map<std::pair<int, int>, std::unique_ptr<StageData>> stages_;   // (source, chapter)
    std::set<std::pair<int, int>> failed_;
    CreatureAnimations anim_;
    Renderer renderer_;
    RenderOptions opt_;
    Source source_ = Source::Arcade;
    int index_ = 0;
    std::array<int, kGalCategories> lastInCategory_ = [] { std::array<int, kGalCategories> a; a.fill(-1); return a; }();
    std::vector<int> motions_;   // creatures: motion numbers; still models: object IDs (the steps)
    int motion_ = 0;      // index into motions_
    float frame_ = 1;
    int clip_ = 0;        // galanim: the rig's own clip shown (ownClips)
    float clipT_ = 0;     // its time, seconds
    float yaw_ = 0, pitch_ = 0, dist_ = 1;            // the view now
    float headOff_ = -1;
    float wantYaw_ = 0, wantPitch_ = 0, wantDist_ = 1;   // where it eases to
    float panX_ = 0, panY_ = 0, wantPanX_ = 0, wantPanY_ = 0;   // the pan, in the rectangle's heights
    int lastH_ = 1;       // the last drawn rectangle's height in pixels (panPixels)
    unsigned backProgram_ = 0, backVao_ = 0;   // the backdrop / vignette pass (gallery3)
    int uArea_ = -1, uBase_ = -1, uShadow_ = -1, uMode_ = -1, uStage_ = -1, uPanels_ = -1;
    float stage_[4] = {};    // regallery: the stage's light (window pixels from the bottom: the feet x, y, the model's height; alpha)
    float fadeIn_ = 1;       // regallery: a new entry's model fading in (0 .. 1)
    std::vector<Placement> mirror_;   // regallery: the floor reflection's placements
    bool backdropInit(std::string& err);
    // mode 0: the lit backdrop with the floor shadow (opaque); 1: the vignette (blended over)
    void backdropDraw(int mode, int ww, int wh, int x, int y, int w, int h, const float base[3], const float shadow[4]);
    float center_[3] = {}, radius_ = 10, halfH_ = 10;   // the framing box: centre, half width across, half height
    float tick_ = 0;      // frames since the Gallery opened (the hook models: wings, eyes, veins, the saw)
    std::map<std::pair<const StageData*, int>, std::string> xlatRows_;   // (stage, texture set) -> the colour rows in its translation
    static constexpr uint32_t kSkinKey = 0xF0000000;   // + type: the generated skin model of the arcade stages
    bool framed_ = false;
    bool autoTurnBefore_ = false, spinForced_ = false;   // twgallery: GalleryEntry::spin turned autoTurn on (and what it was)
    std::vector<Xform> scratch_;
    std::vector<Placement> placements_;
    std::vector<Placement> skyPlacements_;
    std::vector<Placement> roomPlacements_;   // gallery3: a room background's world models
    void thumbOverBlack(int w, int h, int x, int y, std::vector<uint8_t>& px);   // h2front
    bool thumbBlack_ = false;                 // h2front: thumbMode_ over black instead of the key colour
    bool thumbMode_ = false;                  // drawing a portrait: no backdrop, the key colour around it
    GalleryEntry portraitEntry_{};             // pmfix2: makePortrait's entry (its type / motions); used while portraitOn_
    bool portraitOn_ = false;
    bool customOn_ = false;
    float customFront_ = 0;   // the turn (degrees) that shows the custom character's front: a flying boss's idle is side-on
    void setCustomFront(float deg);
    std::shared_ptr<const rig::MixedRig> mix_;   // creator: a character of a pack's parts (rigKind_ 3): its rig, each mesh's key, its sizes
    charmaker::Preset mixPreset_;
    bool mixing_ = false;
    std::vector<Placement> mixPlace_;
    void setMix(const charmaker::Preset& p, std::shared_ptr<const rig::MixedRig> m);
    int rigChar_ = -1;                   // rigchars: setRigChar (gallery3: the rig's index of its kind)
    int rigKind_ = 0;                    // gallery3: 1 a mod character's rig (slots after every [rig]), 2 a replacing [rig]'s
    std::map<std::string, int> rigNodes_;   // gallery3: a replacing rig's node.<bone> = <node> lines (the node-by-node fit)
    void rigFromEntry(const GalleryEntry& e);   // gallery3: the entry's own rig (none: the plain HOTD1 parts)
    rig::RigModel rigModel_;
    std::map<int, rig::Fit> rigFits_;    // per body type
    std::map<int, rig::GameRig> rigGames_;
    bool rigHeadBox(const float r[3], const float u[3], const float f[3], float out[6]) const;   // h2front: the drawn head: bottom, top, middle across, middle along the view, width, depth
    std::vector<char> rigShown_;         // h2front: gallery_gun = off: per triangle 0 for the held gun (empty: all shown)
    float rigFloor_ = 0;                 // h2front: the floor (the feet's lowest point over the motion) above the framing box's bottom
    float floorUp() const { return rigDrawn_ && !portraitOn_ ? rigFloor_ : 0.0f; }
    std::string rigFramed_;              // h2front: the entry and motion the rig's framing was made for ("" none)
    std::vector<ImportSkin::Corner> rigLegCorners_;   // galanim: the weights the own clips skin with (rig::legFollowCorners)
    std::vector<float> rigMats_, rigPos_, rigNrm_;   // (smooth: rigNrm_ the posed normals)
    Placement rigPlace_;                 // (the skinned corners are in the world: an unturned placement)
    bool rigDrawn_ = false;              // (this frame's picture is the rig: the portrait camera aims at its head bone)
    float rigHead_[3] = {0, 0, 0};
    charmaker::Preset custom_;
    GalleryEntry customEntry_{};
    const GalleryEntry& entryNow() const;
    std::map<std::pair<int, int>, std::vector<uint8_t>> thumbs_;   // (source, entry) -> portrait (empty: none)
    std::map<std::string, std::vector<uint8_t>> cards_;            // entry key -> card (w, h first as 2 x u16)
    unsigned splitTex_ = 0;
    int uPos_ = -1, uUv_ = -1;
    bool roomDebug();   // testing: HOTD_GALLERY_RAIL (a room from a camera rail's frame)
    std::string status_;

    // gallery blood
    GalleryBlood blood_;
    bool bloodOwn_ = false;             // startBlood called: ownColor_ / ownRgb_ are the color nobody picked here
    int ownColor_ = 0, ownRgb_ = 0;
    bool bloodSet_ = false;             // setBlood called (else the models as before: Paths::blood, the stages' own colours)
    int pcBlood_ = 0;                   // the PcConfig::blood pc_ was made with
    int pcBloodWanted() const;          // the one blood_ asks for
    std::map<int, std::array<int, 4>> bloodRowEntries_;   // GGSET lists 0xC5A40: a red blood row entry -> per colour
    uint16_t bloodEntry_ = 0;           // polygon palette entry 1023 last sent (the blood colour, arcade models)
    uint32_t bloodRowMask_ = 0;         // polish: the shown look's blood rows (RenderOptions::bloodRowMask, as GameView's)
    std::string lookRows(const char* rows, std::set<int>& bloodRows) const;   // a look's rows in the blood colour
    // gallery dismemberment: the shown type's tables (pick), the parts' states, the effects
    struct DamageData {
        bool any = false;
        uint32_t chain[16][8] = {};   // part_replacement by part class: the model of each damage step (0: none)
        int len[16] = {};
        uint32_t routine = 0;         // part_damage_callbacks 0xC66A0: the type's damage routine (0 none)
        int before[16] = {};         // by class: the part's steps before its own begin (an arm: the hand's, the forearm's)
        int blowOff = 0;              // part_blow_off_step 0x135940: the head's step that knocks it off (0 none)
        int steps[kGalleryParts] = {};
        bool canGo[kGalleryParts] = {};
    } dmg_;
    int dmgStep_[kGalleryParts] = {};
    bool noDamage_ = false;   // (the framing: the whole body)
    std::map<std::pair<int, uint32_t>, std::vector<std::array<float, 3>>> corners_;   // creator: (source, model) -> its corners
    std::map<int, charmaker::FitTree> fitTrees_;   // creator
    bool worldOnly_ = false;  // creator: makeWorld
    bool plainShape_ = false; // creator: (the framing: the custom character at 100 %)
    void damageInit();
    // the models drawn for the nodes (0: none) and the cut points (nodes whose part is gone, their parent kept)
    void damageModels(const Skeleton& sk, std::vector<uint32_t>& model, std::vector<bool>& gone) const;
    int damageStepOf(int type, int joint) const;   // the step the part at a joint is at (0: whole)
    bool rigWounds(const StageData& sd, const Skeleton& sk, const rig::GameRig& g, rig::GamePose& pose) const;   // gallery_wounds.cpp
    struct Fx { int kind; float start; float pos[3]; int node; };   // kind 0 a burst (on node), 1 a drip (at pos)
    std::vector<Fx> fx_;
    std::vector<int> cutNodes_;   // the last drawn cut points (the drips)
    float nextDrip_ = 0;
    std::vector<Placement> fxPlacements_;
};

} // namespace hotd::game

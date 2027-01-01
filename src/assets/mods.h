// Texture packs (docs/mods.md): folders data\mods\<pack>\ with an optional mod.ini and textures\*.png named by texture
// ID; the renderer swaps a pack's picture in for that texture when it uploads a stage (Renderer::upload), the original
// where a pack has none. Visual only: nothing here touches game state (netplay: each PC may use its own packs).
//
// Texture IDs (the token at the end of a PNG's name, after its last '_'; anything before it is free text):
//   PC models:     p<page>       the BIGGER.VMC page number (256 x 256; world pages 512 and up), e.g. world_p0517.png
//   arcade models: <16 hex>      a hash of the texture's texels (4-bit shades) and size, the same in every texture area
//                                and chapter that holds the same picture, e.g. zonbi_kao_3f09c1d2aa804b17.png
// hotd --export-textures <folder> writes every texture of the chosen model source under these names.
#pragma once

#include "assets/assets.h"
#include "util/recolour.h"

#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace hotd {

// one picture a pack puts in (RGBA8, any size up to 2048 x 2048)
struct ReplImage {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
};

// the texture ID of an arcade rectangle (16 hex digits, above): what an exported material is named by
std::string arcadeHash(const TextureSet& ts, int sheet, int x, int y, int w, int h);

// what the renderer needs for one stage: the pictures, and per texture set its (shader key -> picture) entries.
// Shader key: PC = the layer (page slot) index; arcade = sheet << 17 | x/32 << 11 | y/32 << 6 | log2(w/32) << 3 | log2(h/32)
// Arcade pictures for one polygon colour only (<id>-c<palette entry>): the polygons of that texture in that palette
// entry get a virtual key kVirtualKey + n (n carried in Vertex::lodCoef bits 5-15 as n + 1, set by the renderer's
// upload); virtualKeys maps (arcade key << 10 | palette entry) -> n
constexpr uint32_t kVirtualKey = 1u << 18;
constexpr uint32_t kMaxVirtual = 2047;
struct StageReplacements {
    std::vector<std::shared_ptr<const ReplImage>> images;
    // per TextureSet: (key, picture, reference) - reference (arcade): the original's colours as exported (textureRgba), whose
    // brightness the shader compares with the game's own colour of the pixel; kNoRef on the PC
    // blood (bloodmask): arcade, the picture is a blood shape (its brightness times the game's blood colour); PC, `ref` is the
    // page's blood mask picture
    // native (modelfit, arcade custom models with lighting = native): `image` is the picture as colour-table indices
    // (xlatIndexPicture), drawn through the stage's colour table like the game's own texels
    struct Entry { uint32_t key, image, ref; bool additive = false; bool blood = false; bool native = false; bool source = false; bool wound = false; };   // additive: see renderer.cpp (arcade pack pictures)
    static constexpr uint32_t kNoRef = ~0u;
    std::vector<std::vector<Entry>> sets;
    std::map<uint64_t, uint32_t> virtualKeys;
    // custom models (models/<label>_o<object ID hex>.obj): model key -> its triangles (textured ones keyed like the
    // pictures: PC a layer past the set's pages, arcade a virtual key), drawn instead of the original's meshes
    std::map<uint32_t, std::vector<Vertex>> models;
    // rigswap: a rig's other slots: key -> the slot 0 whose triangles they have (one copy kept: the HOTD2 pack's 32 rigs x
    // 16 slots were 240 MB). The renderer only makes room for them: each is sent posed before it is drawn (RigSwap)
    std::map<uint32_t, uint32_t> sameAs;
    // the triangles drawn for a model key; null: the original's meshes
    const std::vector<Vertex>* custom(uint32_t key) const
    {
        const auto s = sameAs.find(key);
        const auto m = models.find(s != sameAs.end() ? s->second : key);
        return m != models.end() ? &m->second : nullptr;
    }
    // depthopt (2026-10-27): model key -> its depth mode (render/renderer.h DrawDepth: 0 Depth Buffer, 1 Arcade Sort) for
    // the models a mod draws (its custom model, or its pictures on the model's polygons), by that mod's mod.ini depth =
    // (auto: buffer for a custom model, none for pictures: the game's setting). The renderer draws each such item that
    // way whatever the game's Draw Depth is (Renderer::draw)
    std::map<uint32_t, int> modelDepth;
    // srclook: a custom model with glTF BLEND materials: the index of the first vertex of its soft fringe copies (at the
    // end of its triangles; the renderer draws them with the blended polygons)
    std::map<uint32_t, size_t> blendFrom;
    std::map<uint32_t, size_t> addFrom;     // rigfix (additive): a custom model's additive copies start here (after the BLEND fringe)
    // srcbright: model key -> its source_light = / brightness = (ambient, diffuse, brightness; -1 unset) where a lighting = source model sets any
    std::map<uint32_t, std::array<float, 3>> sourceLight;
    // fxanim: a custom model playing a loop (ModPack::ModelRepl frames / overlay): `models` holds its frame 0, these its
    // frames 1 .. N - 1 (N = size + 1), each with its own soft fringe / additive starts (as blendFrom / addFrom; the
    // vertex count when it has none). The renderer draws frame animFrameOf(RenderOptions::animFrame, N)
    struct AnimFrame { std::vector<Vertex> verts; size_t blendFrom = 0, addFrom = 0; };
    std::map<uint32_t, std::vector<AnimFrame>> animFrames;
    std::set<uint32_t> afterimageHotd2;   // bossopt: the model keys drawn in HOTD2's afterimage look (ModelRepl::afterimageHotd2)
    std::set<uint32_t> frontOnly;         // h2body: the model keys drawn from the side their normals show only (sides = front)
    std::set<uint32_t> flatHitOnly;       // bossopt: the model keys that keep only the hit flash of the game's flat draws (flat = hit)
    bool empty() const { return images.empty() && models.empty(); }
};
// bloodmask: the blood shape file names. stem = a lower case file name without ".png". None: not a blood shape name (a normal
// picture); Arcade: <id>-c1023.blood, id = "<16 hex>-c1023"; PcMask: p<page>.blood, id = "p<page>"; Bad: ends in .blood but
// is neither (id empty; mods.log says so and the file is left out)
enum class BloodShapeKind { None, Arcade, PcMask, Bad };
BloodShapeKind bloodShapeKind(const std::string& stem, std::string& id);
// the arcade shader key of a polygon (its first vertex)
uint32_t arcadeTextureKey(const Vertex& v);
// modelfit (lighting = native): a custom model's picture as colour-table indices for one arcade texture set, so the shader
// draws it like the game's own texels (renderer.cpp: the colour table at the polygon's light). Each texel is matched at
// full light (the colours the export writes: textureRgba) to a base colour and a brightness 0-63:
// - a palette entry the replaced model's polygons use (`entries`), when the picture is the model's own (most of its texels
//   within a few steps of one): those rows follow the scene's colour swaps as the original does (an export put back
//   draws as the original);
// - else the colour table's neutral rows (the even ones and 29 / 31, which no scene swaps), one per channel: the picture's
//   colours kept, lit with the table's curve.
// Texel out: R, G = the palette entry (G bit 7 set) or R, G, B = the three neutral rows; A = brightness | 128 when opaque
// (alpha >= 128). xlat: 3 x 32 x 256 (TextureSet::xlat), basePalette: TextureSet::basePalette
ReplImage xlatIndexPicture(const ReplImage& in, const std::vector<uint8_t>& xlat, const std::vector<uint16_t>& basePalette,
                           const std::vector<uint16_t>& entries);

// a mod's setting (mod.ini [settings]: <key> = <label> | <default> | <choice>, <choice> ... | <help>), shown on its
// page under Options > Mods; the value chosen is saved per PC (launcher.ini modset.<mod>.<key>=)
// totd-typewriter (2026-12-17): the Typing of the Dead 0 back prop (game/typewriter.h kTypewriterModel) as a [model] id: a pack
// replaces it with id = totd-typewriter. Its mesh: the typewriter's own space (y up, its keys at -z); lit like the typewriter
constexpr uint32_t kBackPropModelId = 0xF2007E57;
// the PC models have no lighting (THOTD.EXE draws flat colors), so the back prop's colors are shaded by the face's normal, the same
// light the built-in typewriter has (a fixed light from the carrier's up, hard steps like the arcade's flat-shaded polygons)
inline float backPropPcShade(const float n[3])
{
    const float l = n[0] * -0.25f + n[1] * 0.25f + n[2] * -0.93f;
    const float lit = l * 0.5f + 0.5f < 0 ? 0.0f : (l * 0.5f + 0.5f > 1 ? 1.0f : l * 0.5f + 0.5f);
    const float step = static_cast<int>(lit * 4.0f) / 3.0f;
    return 0.25f + 0.90f * (step > 1.0f ? 1.0f : step);
}

// rigswap (2026-12-19, docs/rigged_characters.md): a rig mod's posed copies are models of the stage under these keys:
// rig n (the active mods' rigs in order), slot s (one a body drawn at once)
constexpr uint32_t kRigKeyBase = 0xF3100000;
constexpr int kRigSlots = 16, kMaxRigs = 256;   // (rigfix: 64 -> 256: the HOTD2 pack has 32 replacing rigs and 58 characters)
constexpr uint32_t rigKey(int rig, int slot) { return kRigKeyBase + uint32_t(rig) * uint32_t(kRigSlots) + uint32_t(slot); }
constexpr bool isRigKey(uint32_t key) { return key >= kRigKeyBase && key < kRigKeyBase + uint32_t(kMaxRigs * kRigSlots); }
constexpr uint32_t rigBaseKey(uint32_t key) { return key & ~uint32_t(kRigSlots - 1); }

struct ModSetting {
    std::string key, label, def, help;
    std::vector<std::string> choices;
};

// fxanim (2026-12-21, the HOTD2 Magician's worms and veins): a model that plays a loop of files, one a game frame.
// A file name with a printf number (worms_%02d.glb) and a count N: frame f is that name with f (0 .. N - 1), drawn at
// game frame counter mod N (Runtime::frameCount: the same frame on every machine, in replays and online; draw only)
std::string frameFile(const std::string& pattern, int frame);   // the pattern with the number put in ("" when it has none)
constexpr int kMaxModelFrames = 240;
inline int animFrameOf(uint64_t counter, int count) { return count > 1 ? int(counter % uint64_t(count)) : 0; }
// rigfix: attach.<bone> = <file> (first = the bone or node number, second = the file, absolute); fxanim: frames > 1:
// the file is a pattern (frameFile) and attach_frames.<bone> = N plays its N files in turn
struct ModAttach {
    std::string first, second;
    int frames = 0;
};

struct ModPack {
    std::string id;                  // the folder name (what launcher.ini and --mod use)
    std::string dir;
    std::string category;            // modsfolder: the mods\ category folder it was found in ("" elsewhere)
    bool mixLooks = false;           // zombielook: [mod] mix_looks = on: the pack page offers HOTD1 | HOTD2 | Mixed (game/zombie_looks.h)
    std::vector<std::string> wholeTypes;   // [mod] whole_types = type4, ..: the creatures its [model] entries replace whole (as [rig] replaces = names them)
    int format = 1;                  // modsfolder: mod.ini format = <n> (missing: 1): the mod.ini format the mod is written for
    bool hasIni = false;             // a mod.ini was found (else the category decides the type)
    // modsfolder: a mod pack (mods\packs\<pack>\, type "pack"): one entry on the Mods page that switches its members as a unit; a member is
    // a mod of its own (id "<pack>/<mod>", parent = the pack's id) found in the pack's category folders, listed after the pack in the order
    std::string crosshair;           // h2front ([mod] crosshair = <set>): the set of its crosshairs\ folder every player has while it is On (game/mod_sights.h)
    std::string parent;
    std::string group;               // mod.ini group = <name>: the example mods' shared entry (mods.cpp groupExamples)
    std::string parentName;          // h2look: the pack's own name (pack.ini [pack] name =; the pack itself is never among the On mods)
    std::vector<std::string> members;
    // pack.ini [choice.<name>] label =, options = <mod>, <mod> ..., default = <mod>: exactly one option of a group is on (the pack's page shows
    // it as a setting "choice.<name>", the value its option's name; saved as modset.<pack>.choice.<name>=). Members in no group stay plain on / off
    struct Choice {
        std::string key, label;                 // key: "choice.<name>"
        std::vector<std::string> optionIds, optionNames;   // bossopt: an id "" = the option none (no member on: the game's own)
        std::string defId;
    };
    std::vector<Choice> choices;
    // pack.ini [blood.creature] / [blood.player] default = #RRGGBB, optional = #RRGGBB, labels =, start = (game/pack_blood.h)
    struct BloodSet {
        bool have = false;
        uint32_t rgb[2] = {0, 0};             // default, optional
        std::string label[2] = {"Default", "Optional"};
        int start = 0;                        // a fresh pack's pick: 0 default, 1 optional, 2 custom
    };
    BloodSet blood[2];                        // creature, player
    // pack.ini [part.<name>] label =, about =, members = <mod>, ..., choices = <choice>, ..., blood = yes, preview = <Gallery key>:
    // a line of the pack's options page (game/pack_page.h), in file order; preview.<choice> = <Gallery key>: that row's model
    struct PagePart {
        std::string label, about, preview;
        std::vector<std::string> members, choices;   // member ids, choice keys ("choice.<name>")
        bool blood = false, rainbow = false, rawLabel = false;   // (rainbow: the page's own, game/pack_page.cpp)
        std::map<std::string, std::string> choicePreview;
    };
    std::vector<PagePart> pageParts;
    std::vector<std::string> bossPlayers;        // h2play: pack.ini [pack] boss_players = <character name>, ...: players 1, 2 .. in Boss Mode when none is picked
    std::vector<std::string> choiceLog;          // (mods.log: "players: Kate (default)", filled by the game for the log's copy)
    std::vector<std::string> ruleLog;            // (compat: mods.log "held off: conflicts with X" ..., game/mod_rules.h modRuleLines; the same)
    std::string name, author, version, description;
    int bodyBlood = -1;  // [mod] blood = red | #RRGGBB: the blood of the bodies it replaces, at the default color (game/body_blood.h)
    int franchise = 0;   // gallery3: [mod] franchise = HOTD1 / HOTD2 (as [character]'s): the franchise of the mod's rigs and of its characters that say none
    // modsui (2026-12-20): preview.png in the mod's (or pack's) folder, the Mods page's picture ("": none)
    std::string preview;
    // subfont (docs/modding/fonts.md "Subtitle font"): mod.ini [font] subtitles = <TTF / OTF in the mod's folder>: the
    // subtitles (and the scenes' captions) drawn in it; a character it lacks from the game's own fonts ("": none)
    std::string subtitleFont;
    // compat (2026-12-20, docs/modding/mod-ini.md "Compatibility"): mod.ini / pack.ini game = <oldest game version>, requires =,
    // conflicts =, load_after = <mod id>, ... (game/mod_rules.h uses them). incompatible: why this game version cannot use the
    // mod ("" fine; findMods sets it, the mod then stays off and mods.log says why)
    std::string gameMin, incompatible;
    std::vector<std::string> needs, conflicts, loadAfter;
    // packuses (2026-12-20, docs/modding/packs.md "Using the game's own mods"): pack.ini [uses] <mod> = on | off and
    // <mod>.<setting> = <value>: the game's own mods a pack switches and sets while it is on (lower case keys, in file order)
    std::vector<std::pair<std::string, std::string>> uses;
    // docs/modding.md: the mod's type: "textures" (a texture pack: the default) or a built-in mod's code ("ragdoll");
    // defaultOn: on until the player switches it (mod.ini default = on / off; the built-in mods are off)
    std::string type = "textures";
    bool defaultOn = true;
    bool builtin = false;            // made by the game (no folder found for it)
    std::vector<ModSetting> settings;
    // depthopt: mod.ini depth = auto | sort | buffer: how this mod's models / pictures hide each other (-1 auto: a
    // custom model per pixel, pictures on arcade models as the game's setting; 0 buffer; 1 sort: render/renderer.h DrawDepth)
    int depth = -1;
    // modelfit (2026-12-19, docs/modding/models.md "Lighting and normals"): mod.ini lighting = native | flat (ModLighting: how
    // a custom model's own pictures are lit on arcade models) and normals = file | face (ModNormals); -1: the default
    int lighting = -1, normals = -1;
    float sceneTint = -1;            // srclook: mod.ini scene_tint = (lighting = source); -1: the default
    float srcAmbient = -1, srcDiffuse = -1, brightness = -1;   // srcbright: source_light = <ambient>,<diffuse> and brightness = <x> (lighting = source); -1: the default
    int targets = 3;               // bit 0: PC models, bit 1: arcade models (mod.ini models = pc / arcade / both)
    int nSounds = 0, nSongs = 0;     // modkit: the files in sounds\ and music\ (assets/mod_audio.h)
    bool hasWeapons = false;         // modkit: a weapons\ folder (weapons.ini and the weapons' sounds: Survival / Horde)
    bool hasHud = false;             // hudmods: a hud\ folder (game/hud_mods.h)
    std::map<std::string, std::string> pngs;   // texture ID (lower case) -> file
    // bloodmask (2026-12-19, docs/modding/textures.md "Blood shapes"): a picture named <id>-c1023.blood.png (arcade: its ID is
    // in pngs too, and here: drawn as the blood colour the player chose, times the picture's brightness) and
    // p<page>.blood.png (PC: the mask of a page picture's blood texels, ID -> file)
    std::set<std::string> bloodShapes;
    std::map<std::string, std::string> bloodMasks;
    std::map<uint32_t, std::string> objs;      // object ID -> models/<label>_o<hex>.obj (custom models, docs/mods.md)
    // modelpacks (2026-11-09, docs/modding.md "Model packs"): mod.ini [model] sections, one game model drawn as another
    // mesh each; they come before the objs above (which act as entries without a transform). Draw only
    struct ModelRepl {
        uint32_t id = 0;                       // the model (object ID) replaced
        std::string file;                      // an OBJ / glTF / GLB in the mod's folder (absolute); empty: gameId
        uint32_t gameId = 0;                   // file = game:<hex>: another model of the same stage (the player's own files)
        float scale[3] = {1, 1, 1}, offset[3] = {0, 0, 0}, rotation[3] = {0, 0, 0};   // scale, then rotate (degrees x, y, z), then move
        std::vector<ModAttach> attach;   // rigfix: a rig mesh's attachments (RigRepl::attach)
        int targets = 3;                       // models = pc / arcade / both (bit 0 PC, bit 1 arcade; within the pack's own)
        int line = 0;                          // the [model] section's line in mod.ini (messages)
        int lighting = -1, normals = -1;       // modelfit: lighting = / normals = for this model (-1: the pack's)
        float sceneTint = -1;                  // srclook: scene_tint = for this model (-1: the pack's)
        float srcAmbient = -1, srcDiffuse = -1, brightness = -1;   // srcbright: the same for this model (-1: the pack's)
        // fxanim: frames = <pattern> (absolute; frameFile) drawn in place of `file`, one a game frame, frame_count of them;
        // overlay = <file or pattern>: a second model drawn with it (a pattern: in turn by the same count)
        std::string frames, overlay;
        int frameCount = 0;
        // bossopt: afterimage = hotd2: this model (the Magician's afterimage, 0x1C20) is drawn in HOTD2's afterimage look
        // (Hod2.exe 0x47D580: its picture times HOTD2's colour for the phase, brighter while young; game/afterimage.h)
        bool afterimageHotd2 = false;
        // bossopt: flat = hit: of the game's flat draws of this model (DrawModel::flat) only the bosses' white hit flash
        // (palette entry 7) is kept; others (the HOTD1 Magician's arms drawn flat in entry 0x3BF: a dark red silhouette)
        // draw the model's own pictures. flat = all (default): every flat draw, as the original model
        bool flatHitOnly = false;
        bool frontOnly = false;   // h2body: sides = front
        bool gunFlashHotd2 = false;   // gunflash: gun_flash = hotd2 (game/gunflash.h)
        bool bloodEffectHotd2 = false;   // sprays: blood_effect = hotd2 (game/hotd2blood.h)
        bool worldHitsHotd2 = false;     // worldhits: world_hits = hotd2 (game/hotd2hits.h)
        bool nameEntryHotd2 = false;     // around: name_entry = hotd2 (game/hotd2nameentry.h)
    };
    std::vector<ModelRepl> modelRepls;
    // rigswap: a [rig] section, or a file in rig\ (its name: what it replaces). Draw only
    struct RigRepl {
        std::string file;                          // the rigged glTF / GLB (absolute)
        std::vector<std::string> replaces;         // character / creature names (lower case; docs/rigged_characters.md)
        float scale = 1, rotation[3] = {0, 0, 0};
        std::map<std::string, std::string> joints; // joint.<bone> = <role> (bone lower case)
        std::map<std::string, std::string> anims;  // anim.<game motion> = <clip> (step 2)
        std::map<std::string, std::string> variants; // rigfix: damage.<role> / stump.<role> = <mesh node> (wounds)
        std::map<std::string, float> roll;          // rigfix: roll.<bone> = <degrees>
        bool fold = false;                          // rigfix: fold = on (bent rest limbs rolled onto the game limb's plane)
        bool blend = true;                          // portraitfix: joint_blend = off (no neck / waist blend: rig.cpp smoothJoints)
        std::map<std::string, int> nodes;           // rigfix (item 6): node.<bone> = <game skeleton node> (node by node families)
        // rigfix: attach.<bone or node number> = <glb>: an unskinned model hung on that bone (moves with it rigidly; its file
        // in that bone's own space), e.g. the HOTD2 Hangedman's loose wing models
        std::vector<ModAttach> attach;
        std::vector<std::string> keep;              // keep = <role>, ...: the game's own models of these parts stay drawn (a weapon in its hand)
        std::map<std::string, int> attachFrames;   // fxanim: attach_frames.<bone> = N (also set on that bone's attach entries)
        int line = 0;
    };
    std::vector<RigRepl> rigs;
    // h2front (user 2026-12-22: "where are the items for the hotd2 gallery?"): mod.ini [item]: a model shown in the Gallery's
    // HOTD2 section under Items (a franchise = HOTD2 mod's): name = / file = <glb> / text = / chapter = (as [character]'s).
    // It replaces nothing: only the Gallery shows it
    struct ItemDef {
        std::string name, file, text;
        std::vector<int> chapters;
        // group = creature: listed under Creatures; step = <glb>: more models after file =, stepped through with Motion
        bool creature = false;
        std::vector<std::string> steps;
        int line = 0;
    };
    std::vector<ItemDef> items;
    // rigchars (docs/rigged_characters.md "Playable characters"): mod.ini [character]: a rigged glTF as a playable
    // character of its own in Character Select (every mode), drawn over the seat's base character's body; its hurt /
    // death cries from the mod's files. Drawing and sound only: online the others see and hear the seat's base character
    struct CharDef {
        std::string name;                          // the card's name (printable, at most 20 characters)
        std::string rig;                           // the rigged .glb / .gltf (absolute, inside the mod's folder)
        std::string group = "human";               // human / creature (the card's group line)
        // fe2 (game/charkind.h): category = player / human / creature / boss: the type Character Select's HOTD2 tab and the
        // Gallery file it under (0-3; -1: none said: its rig file's family); chapter = the chapters it appears in, a list
        // of 1-9, intro / recap / prologue (0), ending (10), training (11): the order inside its type (charkind::first)
        int kind = -1;
        std::vector<int> chapters;
        // h2front (user 2026-12-22: "all playable characters ... should be first in the list"): order = <1..999>: its place in
        // Character Select's HOTD2 tab: the numbered ones first, by number; 0 (no line): by type, then chapter, after them
        int order = 0;
        bool galleryGun = true;                    // h2front: gallery_gun = off: the gun it holds in play is not shown in the Gallery
        int base = 0;                              // the rules it plays by: 0 the seat's own (Rogan / G), else a PC character 1..6
        int blood = -1;                            // blood = red | #RRGGBB: this body's blood at the default color (game/body_blood.h)
        int franchise = 0;                         // charsel5: franchise = (series =): Character Select's tab: 0 Mods, 1 HOTD1, 2 HOTD2
        std::vector<std::string> hurt;             // hurt cries (absolute; several: taken in turn)
        std::string fall;                          // the scream when the Hangedman throws him down / knocks him flying; "" by voice, or a hurt one
        std::string death;                         // the big cry (knocked down / flying); "" the hurt ones
        // packroster (2026-12-22): voice = rogan / g: Rogan's / G's own cries when it has no hurt / death files (0: the seat's; man, woman, silent, magician, creature, large creature: port/hurt_set.h)
        int voice = 0;
        float tw[5] = {1.1f, 1.6f, 1.5f, 0.0f, 18.0f};   // the TotD0 typewriter on its back (scale, x, y, z, tilt)
        RigRepl opt;                               // the rig's own options (scale, rotation, joint., roll. ... lines)
        // portraitfix: card_roll / card_pitch / card_yaw = <degrees>: the head turned that much more on its Character
        // Select card (roll about the face's forward way, pitch about its right, yaw about its up; play is unchanged), for
        // a rig whose head the card cannot level by itself
        float card[3] = {0, 0, 0};
        // creator (docs/charmaker.md "A pack's characters", game/packparts.h): creator = male / female / creature: the Character Creator
        // offers it (charmaker::Group; -1 no); own bottom, keep belt, colors: how its parts go with others'
        int creatorGroup = -1;
        std::vector<std::string> creatorNot;   // creator_not = <rig>, ...: tops (their rig files' names) its bottom does not go with
        bool creatorOwnBottom = false, creatorKeepBelt = false, creatorWhole = false;
        int line = 0;
    };
    std::vector<CharDef> chars;
    bool castOnly = false;           // (castOf: the mod is Off, only its characters are here)
    struct Rule { std::string pattern; Recolour op; };
    std::vector<Rule> rules;         // [recolour] <pattern> = <op>, pattern on "<label>_<id>" (* and ? wildcards)
    int bloodRgb = -1;               // [recolour] blood = #RRGGBB: the blood colour (the Blood Color option's custom path)
};

// one texture of a stage as the packs name it (also the export's list)
struct TexEntry {
    int set = 0;
    uint32_t key = 0;                // shader key (StageReplacements)
    std::string id;                  // texture ID token
    std::string label;               // first model using it (sanitised), for file names / rules
    int width = 0, height = 0;
    int sheet = 0, x = 0, y = 0;     // arcade: where in the set's texture RAM
    bool translucent = false;        // arcade: drawn by translucent polygons (shade 15 = transparent)
    bool blood = false;              // arcade: drawn in the blood colour entry (palette 1023); PC: set by the export
    uint16_t palette = 0xFFFF;       // arcade: the most used polygon palette entry / luma curve (the export's colours)
    uint8_t lumaBase = 0;
    std::map<uint16_t, uint8_t> palettes;   // arcade: every palette entry its polygons use (-> its luma curve)
    std::set<std::string> users;     // model names (arcade) / object IDs (PC)
};

// every texture of a stage (arcade: each texture set's rectangles its models use)
// allSets false (the export): arcade, each model's own sets only (its valid variants, else its preferred one)
std::vector<TexEntry> listStageTextures(const StageData& stage, bool allSets = true);
// a texture as RGBA8: PC its page; arcade its shades through the entry's palette colour at full light, before the
// monitor curve (the colours an unchanged export puts back)
bool textureRgba(const StageData& stage, const TexEntry& e, ReplImage& out);

// modsfolder (2026-12-19, docs/modding.md "The mods folder"): where to look for mods. A plain root (data\mods, the settings
// folder's mods\, --mods-dir) holds one folder per mod; the game folder's mods\ is categorized: mods\<category>\<mod>\, the
// category giving the mod's type when it has no mod.ini
// the mod.ini format this game version reads (docs/modding.md "Format versions"): a mod with a higher format = still loads, what it
// uses that is newer is skipped and said in mods.log
constexpr int kModFormat = 1;
struct ModRoot {
    std::string path;
    bool categorized = false;
};
struct ModCategory {
    const char* folder;   // the category folder (mods\<folder>)
    std::string type;     // what a mod there is with no mod.ini ("": it must have one); a mod.ini's type = wins
    const char* what;     // the line of mods\README.txt
};
const std::vector<ModCategory>& modCategories();
// makes mods\ and its category folders (Options > Mods > Open Mods Folder); errors ignored (a folder that cannot be written)
void ensureModsFolders(const std::string& modsDir);

// the packs found in these folders (each sub-folder one pack), sorted by id
std::vector<ModPack> findModPacks(const std::vector<std::string>& roots);
// the mods: findModPacks, plus the built-in Ragdoll mod (type ragdoll, off) when no folder holds one
std::vector<ModPack> findMods(const std::vector<std::string>& roots);
std::vector<ModPack> findMods(const std::vector<ModRoot>& roots);   // (modsfolder: the folder order is the precedence: the first of a name wins)
std::vector<ModPack> findModPacks(const std::vector<ModRoot>& roots);
// compat: the game version findMods checks game = against ("1.5.0"; "": no check, the unit tests' default) and two versions
// compared number by number (-1 a older, 0 the same, 1 a newer; "1.5" == "1.5.0")
void setModGameVersion(const std::string& version);
int compareModVersions(const std::string& a, const std::string& b);
// depthopt: mod.ini depth = <value>: -1 auto, 0 buffer, 1 sort; -2 not one of them
int parseModDepth(const std::string& value);
// modelfit: mod.ini lighting = <value> (native: a custom model's pictures through the stage's colour table like the game's
// own textures; flat: only scaled by the polygon's light, as before v1.5.0) and normals = <value> (file: the glTF's NORMAL
// when it has them; face: each face's own). The parse gives the enum, -2 for a value that is not one of them
// srclook (2026-12-20, docs/modding/models.md "Lighting and normals"): source: the picture's full colour times a smooth light
// (ambient + diffuse from the file's normals and the scene's light direction) and a light tint of the scene's light colour
// (scene_tint = 0..1, default kSceneTintDefault): no colour-table quantization, no arcade monitor curve (HOTD2's look)
enum ModLighting { kLightingNative = 0, kLightingFlat = 1, kLightingSource = 2 };
constexpr float kSceneTintDefault = 0.25f;
// srclook: mod.ini scene_tint = <0..1> (how much of the scene's light colour a lighting = source model takes); -1 not a number in 0..1
float parseSceneTint(const std::string& value);
// the scene_tint a [model] gets: its own, else its pack's, else kSceneTintDefault
float modSceneTintFor(const ModPack& p, const ModPack::ModelRepl* m);
// srcbright: source_light = <ambient>,<diffuse> (each 0..2; false: not two such numbers) and brightness = <x> (0.1..4; -1: invalid)
bool parseSourceLight(const std::string& value, float& ambient, float& diffuse);
float parseBrightness(const std::string& value);
// the light a lighting = source [model] gets: its own, else its pack's, else -1 (the engine's default 0.65 / 0.70 / 1)
struct SourceLight {
    float ambient = -1, diffuse = -1, brightness = -1;
    bool any() const { return ambient >= 0 || diffuse >= 0 || brightness >= 0; }
};
SourceLight modSourceLightFor(const ModPack& p, const ModPack::ModelRepl* m);
enum ModNormals { kNormalsFile = 0, kNormalsFace = 1 };
int parseModLighting(const std::string& value);
int parseModNormals(const std::string& value);
// the setting a [model] gets: its own, else its pack's, else the default (lighting native, normals file)
int modLightingFor(const ModPack& p, const ModPack::ModelRepl* m);
int modNormalsFor(const ModPack& p, const ModPack::ModelRepl* m);
// depthopt: the depth mode a mod's items get (-1: the game's own): its custom models (model true) or its pictures
int modDepthFor(const ModPack& p, bool model);
// depthopt (hotd --mods-test): a mod's depth = switches the items it draws (a custom model on a small stage). Returns
// the failures
int modDepthTest();
// modelpacks (hotd --mods-test): [model] parsing, OBJ / glTF / GLB loading on a small stage, the transform, game:<id>,
// and malformed files / lines failing cleanly (no model, a message, no crash). Returns the failures; adds its checks
int modelPackTest(int& checks);
// modelfit (hotd --mods-test): lighting = / normals = parsing, glTF NORMAL, file / face normals, xlatIndexPicture. Returns the failures
int modelFitTest(int& checks);
// srclook (hotd --mods-test): lighting = source and scene_tint = parsing, the arcade build (source pictures, Kd, tint). Returns the failures
int modelSourceTest(int& checks);
// srclook (hotd --mods-test): glTF alphaMode BLEND (soft triangles, fringe copies) and MASK alphaCutoff on both model sources. Returns the failures
int modelAlphaTest(int& checks);
// totd-typewriter (hotd --mods-test): a [model] with id = totd-typewriter replaces the back prop, lit; Off / absent: untouched
int backPropModTest(int& checks);
// rigswap: one key of a [rig] section (file, replaces, scale, rotation, joint.<bone>, anim.<motion>); false: not understood
bool parseRigLine(const ModPack& p, ModPack::RigRepl& r, const std::string& key, const std::string& value);
// rigchars: one mod.ini [character] line (name, rig, group, base, hurt_sound, death_sound, typewriter, and every [rig]
// key for its rig); false: not understood. Sound files: the mod's sounds\ folder first, then the mod's folder
bool parseCharLine(const ModPack& p, ModPack::CharDef& c, const std::string& key, const std::string& value);
// a [settings] line's value (<label> | <default> | <choices> | <help>); false: not that form
bool parseModSetting(const std::string& key, const std::string& value, ModSetting& out);

class TexturePacks {
public:
    // the active packs, highest priority first (its picture wins where two packs have the same texture)
    void setActive(std::vector<ModPack> packs);
    const std::vector<ModPack>& active() const { return active_; }
    // hudmods: grows each setActive (game/hud_mods.h rebuilds its list of HUD pictures when it changes)
    uint64_t generation() const { return generation_; }
    void standsForNone() { generation_ = ~uint64_t(1); }   // (BaseGameScope)
    bool empty() const { return active_.empty(); }
    // the blood colour of the first active pack that sets one, else -1
    void forgetPictures() const;   // the pictures read so far (a stage that took one keeps its own; any thread)
    int bloodRgb() const;
    // the pictures for one stage (call while the stage still has its texel data, i.e. before the upload frees it)
    StageReplacements build(const StageData& stage) const;
    // modsfolder: one pack picture by its file (null: it fails to load: the problem is logged, the game's own picture stays)
    std::shared_ptr<const ReplImage> loadImage(const std::string& file) const { return load(file); }

private:
    std::vector<ModPack> active_;
    uint64_t generation_ = 0;
    mutable std::mutex mu_;
    mutable std::map<std::string, std::shared_ptr<const ReplImage>> cache_;   // file -> picture
    std::shared_ptr<const ReplImage> load(const std::string& file) const;
};

// the process's packs (main sets them from launcher.ini / --mod / --no-mods; the renderer reads them at upload)
// while one lives, this thread sees the game without any mod that adds or replaces models, pictures or blood (the Effects
// page's example: "what the base hotd1 looks like", user 2026-12-28); the code mods (Rainbow Blood ...) are not touched
struct BaseGameScope {
    BaseGameScope() { ++depth(); }
    ~BaseGameScope() { --depth(); }
    BaseGameScope(const BaseGameScope&) = delete;
    BaseGameScope& operator=(const BaseGameScope&) = delete;
    static bool on() { return depth() > 0; }
private:
    static int& depth();
};
TexturePacks& texturePacks();
// menulag (2026-12-22): the On mods' model files (main, when the mods are applied), read ahead by a view's prepare on its
// worker into the process's model-file cache (the GL part's mods build then finds them read)
void setModelWarmList(std::vector<std::string> files);
void warmModelFiles();
void forgetModelFiles();   // what was read of them (read again when asked for; any thread)

// fe2: an On mod is HOTD2's: its [mod] franchise = HOTD2, or one of its [character]s says so, or (a pack's member) another
// member of its pack does (the user's pack: its music, scene and sound members say nothing of their own). `active`: the
// On mods (texturePacks().active())
bool modIsHotd2(const ModPack& p, const std::vector<ModPack>& active);
// the HOTD2 characters of the packs that are installed but Off (user 2026-12-28: "if you have the hotd2 installed but turnt off
// then you should be able to play as the hotd2 characters and use the character maker with them"): each such pack's members with
// HOTD2 [character]s, stripped to those: they replace nothing. A pack that is On (its Characters row Off) gives none
std::vector<ModPack> castOf(const std::vector<ModPack>& all, const std::vector<ModPack>& active);

// hotd --export-textures: the textures of one stage to <folder>/<label>_<id>.png (each ID once over every stage: the
// index merges them); bloodLayers (PC): the layers holding blood texels. Returns the number of files written
struct ExportIndex {
    struct Row {
        std::string file;
        int width = 0, height = 0;
        bool translucent = false, blood = false;
        std::set<int> chapters;
        std::set<std::string> users;
        std::set<uint16_t> palettes;   // arcade: the polygon palette entries it is drawn in
        std::string bloodFile;         // arcade: the <id>-c1023 picture (the blood colour entry)
    };
    std::map<std::string, Row> rows;   // by texture ID
};
int exportStageTextures(const StageData& stage, const std::string& folder, ExportIndex& index,
                        const std::set<int>* bloodLayers = nullptr);
bool writeExportIndex(const ExportIndex& index, const std::string& file, const std::string& source);

} // namespace hotd

namespace hotd {
// hotd --export-textures <folder> [--models arcade|pc]: every texture of the chosen source (all chapters) to
// <folder>/<arcade|pc>/<label>_<id>.png and index.tsv; models 0 arcade (regions: the checked ROM regions), 1 PC.
// Returns the files written, -1 with err on failure
int exportTextures(const std::string& folder, int models, const std::string& regions, const std::string& pcDir, std::string& err);
} // namespace hotd

namespace hotd {
// hotd --export-models <folder> --model-ids <hex,...> [--models arcade|pc]: those models as OBJ + MTL + PNG in
// <folder>/<arcade|pc>/models/<label>_o<id>.obj (the start of a custom model; docs/mods.md). Returns the count
int exportModels(const std::string& folder, int models, const std::string& regions, const std::string& pcDir,
                 const std::vector<uint32_t>& ids, std::string& err);
} // namespace hotd

namespace hotd {
// hotd --export-all (docs/modding.md "Exporting everything"): every model of every stage as glTF (Blender opens it) + OBJ + PNG in
// <folder>/<arcade|pc>/models/, each object ID once; `index` gets one tab-separated row each (id, label, gltf, obj, triangles, stage).
// Returns the models written, -1 with err on failure
int exportAllModels(const std::string& folder, int models, const std::string& regions, const std::string& pcDir,
                    std::vector<std::string>& index, std::string& err);
} // namespace hotd

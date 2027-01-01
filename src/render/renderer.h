// OpenGL 3.3 renderer for StageData from any source. Two shading models side by side (ROADMAP: per-source shading):
//  - DirectRgba (PC): RGBA pages, alpha-tested, bilinear.
//  - Model2Indexed (arcade): per pixel, the Model 2 color pipeline from MAME's draw_scanline_tex (docs/formats.md §13):
//    4-bit shade (optionally bilinear-filtered) -> luma table [luma base * 128 + shade * 8] -> scaled by the polygon's lighting,
//    capped at 63 -> color translation table [channel][palette base value * 256 + brightness].
#pragma once

#include "assets/assets.h"
#include "assets/ground_patch.h"
#include "assets/mods.h"
#include "render/gl.h"
#include "render/slot_room.h"

#include <array>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace hotd {

struct Camera {
    float pos[3] = {0, 0, 0};
    float yaw = 0, pitch = 0;   // radians; yaw 0 looks along +z, positive yaw turns toward +x (left-handed world)
    float fovY = 0.80f;         // vertical field of view (radians); about 46 degrees like the arcade picture
    float nearZ = 1.0f;         // the perspective's near plane (depth clamp keeps what is nearer; the viewer's Free Cam: less)
    bool perPixelDepth = false; // Depth Buffer whatever Draw Depth says (the free camera: FreeCam::start, game/free_cam.h)
    // vrnull (user 2026-11-09: "the first zombie and researcher sink into the pavement" in VR): >= 0: the Depth
    // Buffer's key band (kKeyBand ...) instead of perPixelDepth's narrow kKeyBandFreeCam, and the mods' depth modes
    // kept: the VR eyes (per pixel, the game's own band: the feet stay over the opening's kerb as in the flat game)
    float keyBand = -1.0f;
    float shift[2] = {0, 0};    // the picture moved by (x, y) in normalised device units, the view unchanged (a moved
                                // projection centre: the hit screen shake, GameView::draw); not for the VR eyes
    void basis(float right[3], float up[3], float fwd[3]) const;
};

struct RenderOptions {
    bool lighting = true;        // per-polygon lighting from the normal (approximation; the real light setup is unknown)
    bool filter = true;          // bilinear filtering of arcade shades (the Model 2 filters texels)
    bool gamma = true;           // arcade: MAME's monitor curve (darker; MAME screenshots have it)
    bool cull = true;            // arcade: Model 2 back-face culling of single-sided polygons
    bool mipmap = true;          // arcade: Model 2 texture mip levels (with filtering on)
    bool pcBilinear = false;     // PC: Options > Video > PC Renderer: Direct3D (THOTD.EXE's Direct3D driver, bilinear; false: its software driver's point sampling; pcd3d #79)
    // team (2026-11-03): Options > Video > Transparency: 0 Smooth (the translucent texels cut at half their filtered
    // cover, as before), 1 Clean Edges (the same cut, the colour from the solid texels only: no fringe), 2 Dithered (the
    // cover stippled in a 4 x 4 screen-door pattern, the solid texels' colour)
    int transparency = 0;
    // mixmodels (#49): Transparency Auto with Models: Mixed: per texture set, Clean Edges (1) on the PC models' pages,
    // Dithered (2) on the arcade's (transparency is then the arcade's 2 for the passes without a set)
    bool transpAuto = false;
    float lightDir[3] = {0.3f, 0.8f, -0.5f};
    float ambient = 0.45f;
    float clear[3] = {0.02f, 0.02f, 0.04f};
    bool clearColor = true;      // false: the frame already holds what lies under the 3D (Hud::drawUnder), depth only
    // portraitfix: a glTF BLEND material cut at alpha 0.5 instead of its soft fringe (pictures over a key colour: the
    // Gallery thumbnails and the cards' portraits, where the fringe blended the key's magenta into the hair's edges)
    bool hardFringe = false;
    // the game's grey / sepia look (Runtime::greyPalette, palette_grey_build 0x1A400): arcade, the colour table entry
    // (base, luma) of channel c becomes sepia[avg of the three curves / 4][c] before the output curve; PC without brown
    // pages, the final colour's grey level L = (r + g + b) / 3 becomes sepia[L / 4] (0..255)
    bool grey = false;
    uint8_t sepia[64][3] = {};
    // cosmods: the Rainbow Blood mod (game/cosmods.h): 0 off; 1 each draw item (a splash, a body part) its own hue; 2 one
    // hue for all; 3 the custom Blood Color (bloodRgb) on the arcade creatures' painted wounds (user 2026-11-03: the same
    // recolour; entry 1023 already holds it). Arcade: polygon palette entry 1023 (the blood colour); PC: the blood
    // texels the loader marked (alpha kRainbowAlpha, PcConfig::kBloodRainbow). rainbowPhase: the hue now, 0..1
    int rainbow = 0;
    float rainbowPhase = 0.0f;
    // fxanim: the game's frame counter (Runtime::frameCount): a pack model's loop draws frame animFrameOf(animFrame, N)
    uint64_t animFrame = 0;
    float bloodRgb[3] = {1.0f, 0.0f, 0.0f};   // mode 3: the custom colour, 0..1
    // bloodmask: the Blood Color as a tint (max channel 1) for a pack page's blood mask texels (PC models): red, green, blue, purple, yellow or the custom colour
    float pcBloodTint[3] = {1.0f, 0.0f, 0.0f};
    // the game's own rainbow (user 2026-11-03: as the computer screens behind Curien, palette_animation 0x25310 cycles
    // the 90-colour table 0xAB120): its colours 0..1 when rainbowGame, else a plain hue
    bool rainbowGame = false;
    int rainbowSync = -1;   // Fast: the polygon palette entry (1009..1017, palette_animation's cycling ones) the blood entry takes
    float rainbowTable[90][3] = {};
    // rainbow2 (modes 1 / 2, arcade): the colour rows that hold the creatures' blood (Runtime::bloodRows, bit = row
    // 0..31): every shade of them takes the rainbow per pixel, as the custom colour's tintBloodRows does on the CPU
    uint32_t bloodRowMask = 0;
    // recap (scripted scenes, game/scene_player.h): the scene's own light and fog over every item, after its shading. Off
    // (the default): nothing changes. lit: color x (ambient + diffuse x max(n . -lightDir, 0)); fog: linear, view depth
    // fogNear -> fogFar (may start below 0), mixed toward fogColor
    bool sceneLook = false;
    float sceneAmbient[3] = {1, 1, 1}, sceneDiffuse[3] = {0, 0, 0}, sceneLightDir[3] = {0, -1, 0};
    bool sceneFog = false;
    float sceneFogColor[3] = {0, 0, 0}, sceneFogNear = 0, sceneFogFar = 1;
    // the actors' own light (DrawItem::sceneLight 1): the same terms
    float sceneActorAmbient[3] = {1, 1, 1}, sceneActorDiffuse[3] = {0, 0, 0}, sceneActorLightDir[3] = {0, -1, 0};
};
constexpr int kRainbowAlpha = 250;   // cosmods: a PC blood texel's alpha with Rainbow Blood on (drawn opaque)

// Decal layers inside one model: a triangle lying in the plane of an earlier triangle of the same mesh (same facing) and
// overlapping it (the blood and face layers of the creature parts: 598 arcade part models, a few PC ones) gets layer
// 1 + the layer below it (max 3, Vertex::flags bits 13-14). The Model 2 sorts polygons and has no depth buffer, so
// the later layer shows; with our depth buffer coplanar layers z-fought (the blood flickering on the zombies' faces and
// bodies as they moved). The renderer pulls each layer toward the camera by a small depth step. Returns the count.
// First, untextured triangles just in front of a translucent textured one (the heads' iris quads under the eye
// textures) are flattened onto it and put below it (renderer.cpp flattenUnderTranslucent; HOTD_NO_FLATTEN=1 off).
constexpr int kLayerShift = 13;
int markCoplanarLayers(Model& model);
// perf: every model of a stage, on the machine's threads (each model on its own: the same result as one by one)
// background: half the threads (a load ahead while the game runs: the game keeps its share)
int markCoplanarLayersAll(std::map<uint32_t, Model>& models, bool background = false);

// Draw Depth (Video option; --draw-depth): how arcade polygons hide each other. kDepthBuffer: a per-pixel depth
// buffer (with the decal / floor tweaks in renderer.cpp); kArcadeSort: as the Model 2 (MAME model2_v.cpp): every
// polygon at one depth, the min or max camera z of its corners by its own z-sort mode (attr bits 10-11), rounded like
// the hardware's 4.12 sort key, the later polygon in front on a tie. PC models keep the depth buffer in both. Every
// renderer reads it
enum DrawDepth { kDepthBuffer = 0, kArcadeSort = 1 };
// depthfix (2026-10-27): Depth Buffer's key band: each arcade polygon's depth moves toward its sort key by at most this
// share of its distance (renderer.cpp vertex shader), so near-touching surfaces resolve as the arcade, the rest per pixel
constexpr float kKeyBand = 0.2f;
// the viewer's Free Cam (Camera::perPixelDepth, whatever Draw Depth says): a narrower band, so crossings in close-ups
// stay per pixel
constexpr float kKeyBandFreeCam = 0.05f;
void setDrawDepth(int mode);
int drawDepth();
// prepass (2026-10-27): a depth-only pass before the opaque pass (the same discards), then the opaque pass shades each
// pixel about once with the EQUAL depth test (the same picture). Auto by the graphics (main.cpp depthPrepassAuto: on
// with integrated graphics); HOTD_PREPASS=0 / 1 overrides (comparisons)
void setDepthPrepass(bool on);
bool depthPrepass();

class Renderer {
public:
    // 4P (docs/coop4.md): the colour ramps a DrawItem::ramp maps its colours through (players 3 / 4: shadow .. white-hot)
    float rampStops[2][5][3] = {};
    bool init(std::string& err);
    // init's programs compiled in the current context and written as the driver's own bytes (false: it gives none), and such a
    // file taken for the next init, which makes its programs from it; both for the same driver (render/shader_warm.h). And
    // what they are, for its note of what this PC has compiled
    static bool writePrograms(const std::string& file);
    static void readPrograms(const std::string& file);
    static std::string programsKey();
    void shutdown();
    // Uploads a stage's meshes and texture sets. The StageData must stay alive while it's uploaded.
    void upload(const StageData& stage);
    // recap: the same with these replacements instead of the active mods' (a scripted scene's own models)
    void upload(const StageData& stage, const StageReplacements& own);
    void release(const StageData& stage);
    // Re-sends a model whose vertex positions changed (same vertex count as uploaded), e.g. a generated skin.
    void updateModel(const StageData& stage, const Model& model);
    // rigswap (assets/rig.h): a rig slot's posed corners (3 floats each, in the uploaded order; flat normals made from
    // them), over its uploaded vertices. False: the stage has no such rig model (or another count). normals (smooth):
    // the posed corners' own normals (3 floats each, the same order; rig::skinRig), used on the vertices uploaded with
    // kSmoothNormal (the mod's normals = file), the faces' normals on the others
    bool updateRigModel(const StageData& stage, uint32_t key, const std::vector<float>& pos, const std::vector<float>* normals = nullptr,
                        const std::vector<uint32_t>* from = nullptr);
    // the same for a rig with triangles hidden this frame (shown: 1 per triangle): only the shown ones are built and sent,
    // in their order, at the front of the mesh's ranges. Returns their number (DrawItem::rigShown), -1: not done
    int updateRigShown(const StageData& stage, uint32_t key, const std::vector<float>& pos, const std::vector<float>* normals,
                       const std::vector<char>& shown);
    // Re-sends one texture set's colour translation table (TextureSet::xlat layout), e.g. after color_row_set (s1).
    void updateXlat(const StageData& stage, int set, const std::vector<uint8_t>& xlat);
    // creator: a colour table of its own for some items (DrawItem::altXlat = n, 1..255; the same layout): a custom character's
    // parts from two creatures of one texture area, each in its own colours. hasAltXlat: sent already
    void setAltXlat(int n, const std::vector<uint8_t>& xlat);
    bool hasAltXlat(int n) const { return altXlat_.count(n) != 0; }
    void draw(const std::vector<DrawItem>& items, const Camera& cam, int width, int height, const RenderOptions& opt);
    // Renders into an offscreen framebuffer and returns RGB rows top to bottom.
    std::vector<uint8_t> drawToImage(const std::vector<DrawItem>& items, const Camera& cam, int width, int height,
                                     const RenderOptions& opt);
    std::vector<uint8_t> readBack(int width, int height);
    // Animated arcade palette entries (ArcadePaletteFx::compute): 1024 values, RGB555 | 0x8000 where set; null = none.
    void setPaletteAnimation(const uint16_t* entries);
    // Arcade models whose texture points scroll (u, v in texels per model key); replaces the previous set.
    void setUVScroll(std::map<uint32_t, std::array<float, 2>> scroll) { uvScroll_ = std::move(scroll); }
    // glDrawArrays calls so far (never reset; robust-2's --render statistics take differences)
    uint64_t drawCalls = 0;
    // perf: GL state calls in draw (uniforms, texture / vertex array binds; never reset, as drawCalls)
    uint64_t stateCalls = 0;
    // questsim (2026-11-10, the Quest 3 budget): triangles drawn so far (never reset, as drawCalls); the uploaded
    // stages' GPU memory now (estimated: textures with mipmaps, vertices)
    uint64_t triangles = 0;
    uint64_t textureBytes = 0, vertexBytes = 0;
    // polish3 (debugging, hotd --render with HOTD_ZFIGHT): added to the camera position, to find depth ties (z-fighting)
    // by rendering a frame twice with a sub-pixel camera move
    float debugJitter[3] = {0, 0, 0};
    // polish3 (debugging, HOTD_ZFIGHT): +1 / -1 moves every triangle's depth by 2e-6 (clip z / w) to a pseudo-random
    // side; a pixel whose winner changes between +1 and -1 is a depth tie between two surfaces (z-fighting). 0 = off
    int debugTie = 0;
    // mixmodels (#49): Models: Mixed: the PC stages uploaded while set get sort keys of their own (each triangle by its
    // nearest corner, as most arcade body polygons), drawn with them for DrawItem::pcKeyed (the arcade world's order)
    bool pcSortKeys = false;
    bool debugIds = false;                   // each item drawn in a flat colour = its index (debugNames: what it is)
    std::vector<std::string> debugNames;
    // flicker (testing, render/flicker.h): HOTD_FLICKER=1: the id drawn is index + debugIdBias (0 = nothing), and for every item
    // debugStable has what stays the same between frames (source, model, placement, variant) and debugGroup its placement
    int debugIdBias = 0;
    bool noTieBreak_ = std::getenv("HOTD_NO_TIEBREAK") != nullptr;   // (testing: the PC models' depth without the later-draw tie-break, for the before numbers)
    std::vector<std::string> debugStable;
    std::vector<uint64_t> debugGroup;
    // vr (2026-11-03, docs/vr.md): an explicit eye for the next draws instead of the Camera's view and symmetric
    // perspective: a world -> eye matrix (column-major, rows right / up / forward of the left-handed eye, +z ahead, as
    // draw builds from a Camera) and the frustum's edges as tangents (left / down negative: OpenXR's XrFovf angles'
    // tangents), the same near plane and far plane as a Camera. Null (always outside VR): the Camera's, unchanged.
    // The items' sideOnly strips are drawn whole with it (the 4:3 picture has no place in a headset's view)
    struct EyeView {
        float view[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        float tanLeft = -1, tanRight = 1, tanUp = 1, tanDown = -1;
        float nearZ = 1.0f;
    };
    const EyeView* eye = nullptr;
    // the view-projection the last draw used (column-major; vr: the eye's, for the overlays drawn over it)
    float lastViewProj[16] = {};

private:
    std::map<uint32_t, std::array<float, 2>> uvScroll_;
    gl::GLint uUVScroll_ = -1;
    struct Range { int first, count, set, variant; bool blend; bool add = false; };   // (rigfix: add: an additive copy range, in the blended pass)
    struct GpuSet {
        Shading shading;
        gl::GLuint layers = 0, layersBrown = 0, luma = 0, xlat = 0, pal = 0;   // layersBrown: PC, TextureSet::layersBrown   // pal: Model 2 polygon palette (TextureSet::basePalette)
        bool lightKnown = false;
        float lightDir[3] = {0, 1, 0}, diffuse[32] = {}, ambient[32] = {}, specScale[32] = {}, specCtl[32] = {};
        gl::GLuint replMap = 0;   // texture packs (assets/mods.h): 512 x 517 RGBA16UI, shader key -> atlas x | layer << 11, y, w, h
        gl::GLuint replRef = 0;   // texture packs, arcade: the same for the reference pictures (StageReplacements::Entry::ref)
        // perf: the PC pages' filter last set on layers / layersBrown (draw sets it only when it changes; -1 = not yet)
        mutable gl::GLint filterLayers = -1, filterBrown = -1;
        std::vector<float> brownRamp;   // h2look: TextureSet::brownRamp as uSepia (0..1), sent while this set's brown pages draw
    };
    struct GpuStage {
        gl::GLuint vao = 0, vbo = 0;
        std::map<uint32_t, std::vector<Range>> models;   // model key -> draw ranges
        // fxanim: a pack model's loop (StageReplacements::animFrames): per key, frames 1 .. N - 1's ranges (frame 0: models)
        std::map<uint32_t, std::vector<std::vector<Range>>> frameRanges;
        std::vector<GpuSet> sets;
        gl::GLuint replAtlas = 0;   // texture packs: the pack pictures, 2048 x 2048 RGBA8 layers (shelf-packed)
        std::map<uint64_t, uint32_t> replVirtual;   // texture packs: StageReplacements::virtualKeys
        std::set<uint32_t> afterimageHotd2;         // bossopt: pack models drawn in HOTD2's afterimage look (render/afterimage.h)
        std::set<uint32_t> frontOnly;               // h2body: pack models drawn from their front only
        std::set<uint32_t> flatHitOnly;             // bossopt: pack models keeping only the hit flash of the game's flat draws
        std::set<uint32_t> replModels;              // texture packs: model keys drawn from a pack's OBJ (updateModel leaves them)
        std::map<uint32_t, int> modelDepth;         // depthopt: a mod's items' own depth mode (StageReplacements::modelDepth)
        std::map<uint32_t, std::array<float, 3>> sourceLight;   // srcbright: a lighting = source model's own ambient / diffuse / brightness (-1: the default)
        struct RigParts { std::vector<uint32_t> before[2]; };   // creator: per triangle of a mixed rig, the soft / added corners before it
        std::map<uint32_t, RigParts> rigParts;
        std::map<uint32_t, std::vector<Vertex>> rigBase;   // rigswap: each rig's uploaded vertices (rigBaseKey), the posed ones built from them
        // P41 (DrawItem::ground): the kept triangles of StageData::groundModels, per model its loop's frames (one: no loop), per
        // frame its ranges; and the room at the buffer's end where the laid ones are written, draw by draw
        struct Kept { Range range; std::vector<Vertex> verts; Pieces pieces; };
        std::map<uint32_t, std::vector<std::vector<Kept>>> kept;
        int patchFirst = 0, patchRoom = 0;
        std::set<uint32_t> slotKeys;   // rigswap: the rigs' other slots (StageReplacements::sameAs): their ranges start in slotRoom, taken when sent
        SlotRoom slotRoom;
        gl::GLuint sortBuf = 0, sortTex = 0;        // Draw Depth "Arcade Sort": 4 RGBA32F texels per triangle (sortKeysOf)
    };
    // the triangles' sort keys: the key polygon's 4 corners (model space), texel 0's w = its mode (0 = none: the
    // per-pixel depth)
    static void sortKeysOf(const Mesh& m, size_t count, std::vector<float>& out, bool pcMin = false);
    bool updateRigParts(GpuStage& g, uint32_t key, const std::vector<Range>& ranges, const std::vector<Vertex>& base, size_t solid, size_t all,
                        const std::vector<float>& pos, const std::vector<float>* normals, const std::vector<uint32_t>& from);
    bool sendRig(const StageData& stage, uint32_t key, const std::vector<float>& pos, const std::vector<float>* normals,
                 const std::vector<uint32_t>* from, const std::vector<char>* shown, int* sent);
    std::map<const StageData*, GpuStage> stages_;
    std::map<const StageData*, std::pair<uint64_t, uint64_t>> gpuBytesOf_;   // questsim: textureBytes / vertexBytes' parts
    struct Resolved { const GpuStage* g = nullptr; const std::vector<Range>* ranges = nullptr; };
    std::deque<std::vector<Range>> patchRanges_;   // P41: this draw's laid models' ranges
    std::vector<Vertex> patchTmp_;
    void layItems(const std::vector<DrawItem>& items, uint64_t animFrame, const float viewProj[16]);
    uint64_t pictures_ = 0;            // draws so far (SlotRoom's `now`)
    std::vector<Resolved> resolved_;   // perf: draw's items -> their stage and model ranges (kept: no allocation a frame)
    gl::GLuint program_ = 0, palAnim_ = 0;
    // compat (2026-10-29, the GL debug output): 1x1 textures of each sampler type for the units a set leaves empty (the
    // shader's samplers always point at a complete texture of their own type; empty units are undefined on some drivers)
    gl::GLuint spareUint_ = 0, spareFloat_ = 0, spareArray_ = 0;
    gl::GLuint strands_ = 0;   // hairstrands: the game's picture of combed hair
    bool strandsOf_ = false;   // (it has been found)
    void strandsFrom(const TextureSet& ts);
    void makeSpareTextures();
    gl::GLuint programBand_ = 0;   // depthfix: the same shaders with KEY_BAND_FRAG (Depth Buffer's key band per pixel)
    gl::GLint uViewProj_ = -1, uOffset_ = -1, uShading_ = -1, uLighting_ = -1, uLightDir_ = -1, uAmbient_ = -1, uFilter_ = -1, uTransp_ = -1;
    gl::GLint uRot_ = -1;
    float sepiaOpt_[64 * 3] = {};            // h2look: RenderOptions::sepia as sent (0..1)
    const float* sepiaSent_ = nullptr;       // h2look: the ramp uSepia holds now (sepiaOpt_ or a set's brownRamp)
    gl::GLint uCull_ = -1, uMip_ = -1, uPcCullSign_ = -1, uClampUV_ = -1, uDepthBias_ = -1, uFloorY_ = -1, uFloorPull_ = -1, uPush_ = -1, uFade_ = -1, uDissolve_ = -1, uAlpha_ = -1, uFrontOnly_ = -1, uOwnLight_ = -1, uClipY_ = -1, uSideOnly_ = -1, uSideClip_ = -1, uGameVP_ = -1, uFlat_ = -1, uGrey_ = -1, uSepia_ = -1, uRainbow_ = -1, uRainbowPhase_ = -1, uBloodRgb_ = -1, uRainbowTable_ = -1, uRainbowGame_ = -1, uRainbowSync_ = -1, uBloodRows_ = -1, uTie_ = -1, uTieItem_ = -1, uIdMode_ = -1, uAdd_ = -1, uHardFringe_ = -1;
    gl::GLint uCamPos_ = -1, uM2Known_ = -1, uM2Light_ = -1, uM2Diffuse_ = -1, uM2Ambient_ = -1, uM2SpecScale_ = -1, uM2SpecCtl_ = -1, uCamFwd_ = -1, uM2Gamma_ = -1, uM2Black_ = -1, uSrcLight_ = -1;
    std::array<float, 3> srcLightDefault_{0.65f, 0.70f, 1.0f}, srcLightSent_{0.65f, 0.70f, 1.0f};   // srcbright: lighting = source's light (default, last sent)
    gl::GLint uHasRepl_ = -1, uPcFilter_ = -1, uGreyRepl_ = -1, uSort_ = -1, uSortItem_ = -1, uPrepass_ = -1, uHybrid_ = -1, uKeyless_ = -1, uPcKeys_ = -1, uProj_ = -1, uBiasScale_ = -1;
    // render5: the zone's coverage (alpha) copied after its passes, for the neighbouring zones' side-strip pieces (draw)
    gl::GLuint coverTex_ = 0;
    int coverW_ = 0, coverH_ = 0;
    gl::GLint uSideCover_ = -1, uCover_ = -1;
    gl::GLint uPcBloodTint_ = -1, uPalOver_ = -1, uBloodOver_ = -1, uPcTint_ = -1, uModTint_ = -1, uRamp_ = -1, uRampStops_ = -1, uBodyHue_ = -1;
    std::map<int, gl::GLuint> altXlat_;   // (creator)
    gl::GLint uKeyPush_ = -1;
    gl::GLint uCharRef_ = -1, uCharThird_ = -1, uHair_ = -1;
    gl::GLint uMarkColor_ = -1, uMarkEntry_ = -1, uCharMode_ = -1, uCharSkin_ = -1, uCharOther_ = -1;   // (charmaker)
    gl::GLint uSceneSel_ = -1, uSceneAmb2_ = -1, uSceneDiff2_ = -1, uSceneLight2_ = -1;   // (recap: the actors' light)
    gl::GLint uScene_ = -1, uSceneAmb_ = -1, uSceneDiff_ = -1, uSceneLight_ = -1, uSceneFog_ = -1, uSceneFogColor_ = -1, uSceneFogRange_ = -1;   // (recap)
    // sinkfix: the members whose uniform sits at another location in programBand_ (that location), swapped in while
    // the band program draws (init / draw)
    std::vector<std::pair<gl::GLint*, gl::GLint>> bandLocs_;
    bool sortFragDepth_ = false;   // earlyz: Arcade Sort through gl_FragDepth (HOTD_SORT_FRAGDEPTH / _EXACT), else vertex depth
    std::vector<size_t> order_, orderArcade_;   // draw: the items' order in the depth-writing passes (kept: no allocation)
    std::vector<Vertex> rigTmp_;                // rigswap: updateRigModel's posed vertices (kept: no allocation a frame)
    void uploadReplacements(const StageReplacements& rp, GpuStage& g);
    void uploadWith(const StageData& stage, const StageReplacements* own);
    // the mesh's vertices with the virtual keys of colour-only pictures (StageReplacements::virtualKeys) in lodCoef
    static const Vertex* replPatched(const GpuStage& g, const Mesh& m, std::vector<Vertex>& tmp);
};

} // namespace hotd

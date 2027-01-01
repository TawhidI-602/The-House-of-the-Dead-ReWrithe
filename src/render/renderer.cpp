#include "render/renderer.h"
#include "render/shader_warm.h"

#include "render/hair_strands.h"
#include "assets/ground_patch.h"

#include "render/blood_mark_color.h"

#include "assets/mods.h"
#include "render/afterimage.h"
#include "render/gamma.h"
#include "render/packflat.h"
#include "render/gl_backend.h"

#include <SDL3/SDL.h>
#include <fstream>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unordered_map>

namespace hotd {

namespace {

const char* kVertexShader = R"(#version 330 core
// visfix (a friend's run on an AMD Radeon 610M: pop-ins and fades): the depth pre-pass (integrated graphics) draws
// depth only, then the colours with EQUAL. Drivers build a position-only copy of this shader for the depth-only draws;
// without invariance its depth may differ in the last bits from the colour draw's, and EQUAL then drops those pixels
// (what lies behind shows through, flickering from frame to frame). invariant: both draws compute the same depth
invariant gl_Position;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec3 aNrm;
layout(location = 3) in uvec4 aRect;
layout(location = 4) in uvec2 aFlagsLayer;
layout(location = 5) in uvec4 aColor;
layout(location = 6) in uint aPal;
layout(location = 7) in uint aLodCoef;
flat out uint vLodCoef;
uniform usampler2D uPalAnim;   // 1024 x 1: animated polygon palette entries (RGB555, bit 15 = set)
uniform usampler2D uSetPal;    // 1024 x 1: the drawn Model 2 set's polygon palette (TextureSet::basePalette, RGB555)
uniform int uShading;          // 1: Model2Indexed (the base colour comes from uSetPal)
uniform int uGrey;             // RenderOptions::grey (the polygon palette greyed: palette_bank2_upload)
uniform mat4 uViewProj;
uniform vec3 uOffset;
uniform mat3 uRot;
uniform vec3 uUVScroll;        // xy: texels added to the texture points (scrolling water); z 1: this model scrolls
uniform float uDepthBias;      // DrawItem::depthBias
uniform vec3 uCamPos;
uniform float uFloorY;         // DrawItem::floorY / floorPull (polish2)
uniform int uFloorPull;
uniform float uKeyPush;        // creator: DrawItem::push of a mixed rig's part, in the sorted depth too (which takes no other push)
uniform float uPush;           // DrawItem::push: world units away from the camera (depth only)
uniform float uTie;            // Renderer::debugTie
uniform int uTieItem;
uniform int uFlat;              // DrawItem::flat (arcade): every polygon untextured in this palette entry, -1 = off
uniform int uSort;              // Draw Depth "Arcade Sort" (drawDepth())
uniform int uSortItem;          // the item's place in the list (0-127): ties go to the earlier model
uniform samplerBuffer uSortKeys;   // Renderer::sortKeysOf: 4 texels per triangle of the stage's buffer
uniform vec3 uCamFwd;
uniform float uHybrid;          // depthfix: Depth Buffer's key band (renderer.h DrawDepth), 0 = off
uniform int uKeyless;           // depthopt: the item drawn per pixel under Arcade Sort (a mod's depth = buffer): its keys unread
                                // (srclook: 2 = a mod's item: its depth per pixel (below); 1 = faceatt's heads: one key a polygon, as before)
uniform int uPcKeys;            // mixmodels (#49): Models: Mixed: 1 a PC model with its own sort keys (DrawItem::pcKeyed), 2 an arcade model by its plain depth (keyless)
uniform vec2 uProj;             // depthfix: the projection's depth terms: ndc z = uProj.x - uProj.y / view z
uniform float uBiasScale;       // depthfix: the near plane (the NDC biases were tuned at near 1; Free Cam 0.1)
uniform int uRainbow;           // cosmods: RenderOptions::rainbow (0 off, 1 per item, 2 one hue, 3 the custom colour)
uniform vec3 uBloodRgb;         // cosmods: RenderOptions::bloodRgb (mode 3)
uniform float uRainbowPhase;
uniform vec3 uRainbowTable[90];  // cosmods: the game's rainbow (the Chapter 4 screens: palette_animation, 0xAB120), 0..1
uniform int uRainbowGame;       // 1: vRainbow from uRainbowTable, 0: a plain hue
uniform int uRainbowSync;       // cosmods: the animated palette entry the blood takes (the screens' own colour), -1 none
uniform int uPalOver;           // v1.3.1: DrawItem::palOver (entry 583's colour for this item; 0 none)
uniform int uBloodOver;         // DrawItem::bloodEntry (the blood entry 1023's colour for this item; 0 the frame's)
uniform vec4 uMarkColor;        // blood marks (game/blood_marks.h): rgb the color, a 1: this item has one
uniform int uMarkEntry;         // and the game polygons' palette entry that is the mark, + 1 (0 none)
uniform float uBodyHue;         // cosmods: DrawItem::bloodHue (-1 none; 0..1 a creature's own hue; 2..3 cycling with an offset; 4..5 the same, blood rows only; 6..7 the same, wounds as painted)
flat out vec3 vRainbow;         // cosmods: the rainbow colour of this item (PC: the marked blood texels times it)
flat out float vRainbowPal;     // cosmods: 1 = this polygon is the blood entry 1023 in the rainbow colour (fragment: no row lookup)
out vec3 vWorld;
out vec3 vModel;                // (hairstrands: the corner in the model's own space)
out vec2 vUV;
flat out uvec4 vRect;
flat out uvec2 vFL;
flat out uvec4 vColor;
flat out vec3 vNrm;
out vec3 vNrmS;                // modelfit: the corners' normals interpolated (kSmoothNormal polygons: their light)
flat out ivec2 vSortDbg;
flat out float vSortDepth;   // Arcade Sort: the polygon's depth (its key), written as it is by every pixel (-1: none)
flat out float vSortKz;   // debugging (HOTD_IDSHOT with HOTD_IDSHOT_TRI): the triangle and its sort mode
flat out float vKeyBand;   // depthfix (KEY_BAND_FRAG): the polygon's rounded key for the fragment's band (-1: none)
out float vBandAdj;        // and the depth tweaks' offset (the pulls / biases, view units)
void main() {
    vModel = aPos;
    vWorld = uRot * aPos + uOffset;
    gl_Position = uViewProj * vec4(vWorld, 1.0);
    // DrawItem::depthBias, plus the polygon's decal layer inside its model (markCoplanarLayers, flags bits 13-14)
    float layer = float((aFlagsLayer.x >> 13) & 3u);
    gl_Position.z -= (uDepthBias + layer * 1e-5) * uBiasScale * gl_Position.w;
    // polish2: a decal layer's depth is also taken 0.05 model units nearer along the view ray (the screen position
    // stays): the Model 2 sorts polygons, so a decal drawn after its base shows whole even where it dips a little
    // behind it. The zombie's eyeball (zonbichana_kao 0x781) lies up to 0.014 behind the face's black socket, which
    // hid all but a crescent ("huge pupils"; MAME snap 0028: a white eyeball)
    // polish2: feet drawn over the ground. The game stands creatures on the floor height (0x51EA40, -25 in Chapter 1's
    // courtyard, as in MAME) while some ground models have parts above it (hei01_03a's kerb top at -23, 2 units up:
    // the researchers walk through it), so the feet sank into it (user play-test). The Model 2 sorts polygons and draws
    // the ground first, so in MAME (snaps 0023 / 0024) the feet show whole. Vertices up to 3 units above the floor get
    // their depth from the point along the view ray where a 2.2-unit dip under a level surface would surface again (at
    // most 14 units; fading out from 1.5 to 3 units up).
    // Floor decals (the _DD shadows, blood pools; uFloorPull 2) the same for a 0.3-unit dip (at most 3 units): the
    // Chariot room's floor lies at 1.05, the shadows at the floor height 1.00 (no shadows; MAME 0155 has them).
    // UNVERIFIED (teaser): a depth tweak standing in for the Model 2's polygon sort
    // polish3: the floor pull and the decal layer's pull ADD UP along the view ray (one projection). They used to be two
    // projections, the layer's replacing the floor's, so a decal layer in a pulled body lost the floor pull (up to 14
    // units) while its base polygons kept it: lying Sophie after the Chariot (sofatama_CT13a, uFloorPull 3) showed
    // her green iris quads (layer 0, flattenUnderTranslucent) in front of the eye texture (layer 1, user play-test
    // 2026-10-16 6:22, frames 4096+ of --event 19 --autofire)
    vec3 toCam = uCamPos - vWorld;
    float dist = length(toCam);
    float pull = 0.0;
    if (uFloorPull != 0 && (vWorld.y < uFloorY + 3.0 || uFloorPull == 3)) {
        // feet4: a body lying on the ground (uFloorPull 3: under 6 units tall) is pulled WHOLE by the full kerb dip,
        // every vertex the same (w 1): its world position is right (the lying researcher's lowest vertex 0.2-0.7 under
        // the floor -25, the kerb / ground top 2 units above it), but feet3's 2.5-unit cap is only ~0.5 unit of height
        // at the opening's low camera, so most of him stayed under the ground. A uniform pull keeps his own parts'
        // order (the photo / hand stay behind the face, which the height-faded pull broke)
        float w = uFloorPull == 3 ? 1.0 : clamp((uFloorY + 3.0 - vWorld.y) / 1.5, 0.0, 1.0);
        float dip = uFloorPull == 2 ? 0.3 : 2.2, cap = uFloorPull == 2 ? 3.0 : 14.0;
        pull = min(dip / max(abs(toCam.y) / max(dist, 1e-6), 0.1), cap) * w;
    } else if (uFloorPull == 2 && uShading == 1) {
        // glitch: an arcade decal away from the floor gets the same 0.3-unit dip along its own polygon's normal. Chapter
        // 3's security card (sekom01a 0x16CE, flat) lies 0.1-0.24 units UNDER the console's top (st3_card01a 0x16D0):
        // the Model 2 sorts polygons (MAME model2_v.cpp: the console's big polygon sorts by its own min / max z, the
        // small card's nearer), so the card shows (MAME snap 0351); our depth test hid it whole. PC models untouched
        vec3 n = uRot * aNrm;
        float nl = length(n);
        if (nl > 1e-3)
            pull = min(0.3 / max(abs(dot(toCam, n / nl)) / max(dist, 1e-6), 0.1), 3.0);
    }
    if (layer > 0.0) pull += layer * 0.05 * length(uRot[0]);
    pull -= uPush;
    if (pull != 0.0) {
        float d = min(pull, dist * 0.5);
        vec4 q = uViewProj * vec4(vWorld + toCam / max(dist, 1e-6) * d, 1.0);
        gl_Position.z = (q.z / q.w - (uDepthBias + layer * 1e-5) * uBiasScale) * gl_Position.w;
    }
    // Draw Depth "Arcade Sort" (clipfix, 2026-10-26): the Model 2 has no depth buffer. It sorts whole polygons by one
    // z each (MAME model2_3d_process_polygon: attr bits 10-11 pick the min or max camera z of the corners, 0 = the
    // previous polygon's) into 16-bit keys (float_to_zval: 4.12, the mantissa rounded to 12 bits) and fills the
    // screen near to far, a pixel once. Here every polygon's depth is its key (one depth for all its pixels): key x 256
    // + the item's place in the list (uSortItem), so on a tie the earlier model wins and, inside one model, the later
    // polygon (LEQUAL in draw order). That tie rule matches MAME in the four places compared (2026-10-26): Cyril's
    // waistband under his shirt (attract), Chapter 3's grey wall over the door (snap 354), Chapter 2's room corner
    // (snap 225: the next room's wall stays behind) and that room's window bars (the backdrop stays behind them). The
    // depth tweaks above are replaced (they stood in for the sort). Polygons without a key (pack models): their own z
    vSortDbg = ivec2(gl_VertexID / 3, 0);
    vKeyBand = -1.0;
    vBandAdj = 0.0;
    vSortKz = -1.0;
    vSortDepth = -1.0;
    float kz = 0.0;
    int kMode = -1;   // (v150fix B2: the polygon's sort mode: 0 = its corners' own z, kz per vertex)
    if ((uSort != 0 || uHybrid > 0.0) && ((uShading == 1 && uPcKeys != 2) || uPcKeys == 1)) {
        int t = gl_VertexID / 3;
        vec4 k0 = texelFetch(uSortKeys, t * 4);
        int mode = uKeyless != 0 ? 0 : int(k0.w);
        kMode = mode;
        vSortDbg = ivec2(t, mode);
        kz = dot(vWorld - uCamPos, uCamFwd);
        if (mode != 0) {
            vec3 k1 = texelFetch(uSortKeys, t * 4 + 1).xyz, k2 = texelFetch(uSortKeys, t * 4 + 2).xyz, k3 = texelFetch(uSortKeys, t * 4 + 3).xyz;
            vec4 z = vec4(dot(uRot * k0.xyz + uOffset - uCamPos, uCamFwd), dot(uRot * k1 + uOffset - uCamPos, uCamFwd),
                          dot(uRot * k2 + uOffset - uCamPos, uCamFwd), dot(uRot * k3 + uOffset - uCamPos, uCamFwd));
            kz = mode == 1 ? min(min(z.x, z.y), min(z.z, z.w)) : mode == 2 ? max(max(z.x, z.y), max(z.z, z.w)) : 1e10;
        }
        kz += uKeyPush;
        vSortKz = kz;
        // depthfix (2026-10-27): Depth Buffer = per-pixel depth, but every arcade polygon's depth is drawn to its sort key
        // as far as uHybrid x its distance: surfaces that lie that close (bodies / stones on the ground, a door in its
        // wall, a waistband under the shirt, the car at the pillar) resolve as the Model 2's sort does, things farther
        // apart and true crossings in close-ups stay per pixel. The pulls / biases above stay on top as an offset.
        // Linear in 1 / z when the band holds the whole polygon (as the projection), so per-vertex is exact there
        // The key as the arcade rounds it (float_to_zval: 12-bit mantissa), and inside one key step the arcade's tie
        // order: the earlier model first, inside a model the later polygon (here the step is split 128 ways by the
        // item's place, each part by the triangle's index mod 256)
        if (uSort == 0 && gl_Position.w > 1e-4) {
            float w0 = gl_Position.w;
            float kq = kz;
            if (kz >= 4.0 && kz < 1e9) {
                float e = exp2(floor(log2(kz)));
                float step = e / 4096.0, c = floor((kz - e) / step + 0.5) * step + e;
                float tie = (float(127 - min(uSortItem, 127)) + float(t % 256) / 256.0) / 128.0;
                kq = c - 0.5 * step + step * (1.0 - tie) * 0.98;
            }
            // the tweaks' offset without the floor pulls (they stood in for the sort the band now does: a door's foot
            // pulled 14 units nearer took its whole leaf over Chapter 2's bullet holes): the decal layer, uPush, the bias; the
            // decals' / shadows' own small pull stays (drawn late without depth writes, they lie under the floor's band).
            // sinkvr (user's PC VR / Quest recording 2026-11-11, 4:54-5:12): a lying body's whole pull (feet4,
            // uFloorPull 3) stays too. The opening's dying researcher lies 2-2.7 units under the slab's top beside him;
            // with the band alone (20 % of the distance: his pixels and the slab's clamped the same way) he stayed under
            // it, so the slab's top cut through his body in every VR eye (and the flat game's Depth Buffer); the Arcade
            // Sort draws him whole. Uniform for the whole body, so his own parts keep their order
)"  // (MSVC: the raw string's size limit)
R"(
            float d2 = min(uFloorPull == 2 || uFloorPull == 3 ? pull :(layer > 0.0 ? layer * 0.05 * length(uRot[0]) : 0.0) - uPush, dist * 0.5);
            vec4 q2 = uViewProj * vec4(vWorld + toCam / max(dist, 1e-6) * d2, 1.0);
            float adj = uProj.y / max(uProj.x - (q2.z / q2.w - (uDepthBias + layer * 1e-5) * uBiasScale), 1e-9) - w0;
#ifdef KEY_BAND_FRAG
            // the band per pixel (fragment shader): a polygon spanning much depth (a door leaf, a floor) clamped
            // per vertex and interpolated drifted from its own surface (Chapter 2's bullet holes hidden)
            vKeyBand = mode != 0 || (k0.w != 0.0 && uKeyless == 0) ? kq : -1.0;
            vBandAdj = adj;
#else
            float s = clamp(kq, w0 * (1.0 - uHybrid), w0 * (1.0 + uHybrid)) + adj;
            gl_Position.z = (uProj.x - uProj.y / max(s, 1e-3)) * w0;
#endif
        }
    }
    if (uSort != 0 && ((uShading == 1 && uPcKeys != 2) || uPcKeys == 1)) {
        // float_to_zval with the z-sort register's value: HOTD sends 4.0 (geometry command 0x04000808 in every display
        // list of the fullgame_bufram dumps; MAME raster command 0x08, z_adjust), so the exponent counts from 2: keys
        // 2^-10 .. 2^17 units apart, below 4 units with less precision (depthcmp, 2026-10-27; before: 1.0 assumed).
        // HOTD_SORT_EXACT: the key unrounded (24 bits, no item order)
        float key;
        uint zv = 0u;
        if (uSort == 2) {
            key = clamp(log2(max(kz, 1e-4)) + 13.0, 0.0, 28.0) / 28.0 * 16777215.0;
        } else {
            uint u = floatBitsToUint(kz);
            int e = int((u >> 23) & 255u) - 127 - 2;
            uint m = (u & 0x7FFFFFu) + 0x400u;
            if (m > 0x7FFFFFu) { e++; m = (m & 0x7FFFFFu) >> 1; }
            m >>= 11;
            zv = kz <= 0.0 ? 0u : e < -12 ? 0u : e < 0 ? (m | 0x1000u) >> uint(-e) : e < 15 ? (uint(e + 1) << 12) | m : 0xFFFFu;
            key = float(zv * 256u + uint(min(uSortItem, 127)) * 2u + 1u);   // (odd steps of 2: the float rounding stays inside)
        }
#ifdef SORT_FRAGDEPTH
        // zfight (#66 / #129): the rasterised depth stays 64 keys (a quarter of a depth step) NEARER than the key the fragment shader writes
        // (the fragment shader's depth_greater promise: the GPU's early test on the rasterised depth stays valid)
        gl_Position.z = ((key - 64.0) * 2.0 - 16777215.0) / 16777215.0 * gl_Position.w;
        // depthcmp (2026-10-27): every pixel of the polygon gets this depth bit for bit (fragment shader). Through
        // z / w the interpolated depth wobbled by a step across the polygon, so two polygons with one key were decided
        // per pixel by rounding instead of by draw order (Chapter 2, the Hangedman intro: a checker polygon of the
        // building showed over its wall; MAME render_polygons: one bucket per key, the later polygon in front, as
        // LEQUAL in draw order here)
        vSortDepth = key / 16777215.0;
        // a mod's item close to the camera (uKeyless 3): a surface with a corner beside or behind it (HOTD2's car's rear fender,
        // user 2026-12-29: "is black") lay at a wrong depth between its corners, its dark inside came through: the fragment
        // shader gives each pixel its own. The rasterised depth stays before all of it (its depth_greater promise)
        if (uKeyless == 3) {
            gl_Position.z = -0.9999 * gl_Position.w;
            vSortDepth = -2.0;
        } else
        // srclook (2026-12-20, ENGINE2.md #3, James's cut-scene head): a mod's item drawn per pixel (uKeyless 2) took
        // the provoking corner's key for the whole triangle (vSortDepth is flat), so a custom model's surfaces that lie
        // close (HOTD2's hair cards over the skull) hid each other a triangle at a time: skin patches through the hair.
        // Its depth is now its own z per pixel in the same key scale (the mantissa unrounded where the key has one)
        if (uKeyless == 2) {
            float kf = key;
            if (uSort == 1 && kz >= 4.0) {
                uint u = floatBitsToUint(kz);
                int e = int((u >> 23) & 255u) - 127 - 2;
                if (e < 15) kf = (float((e + 1) << 12) + float(u & 0x7FFFFFu) / 2048.0) * 256.0 + float(min(uSortItem, 127) * 2 + 1);
            }
            gl_Position.z = (kf * 2.0 - 16777215.0) / 16777215.0 * gl_Position.w;
            vSortDepth = -1.0;
        } else if (kMode == 0) {
            // v150fix (B2, QA 2026-12-21: face / skin polygons through hair and hats, Chapter 2 frames 20640 / 25680): a
            // polygon of sort mode 0 (no min / max z of its own: MAME takes the previous polygon's; here each corner's own
            // z, as the human heads' keyless polygons, faceatt) has a key per corner. The flat key took the provoking
            // corner's for the whole triangle, so a face triangle jumped in front of the hair above it. Such a polygon's
            // depth goes from corner to corner as the earlyz path (v1.4.1) drew it, in this path's key scale; the
            // polygons with one key (min / max z: the windows and decals of #66 / #129) keep their exact flat key
            gl_Position.z = (key * 2.0 - 16777215.0) / 16777215.0 * gl_Position.w;
            vSortDepth = -1.0;
        }
#else
        // earlyz (2026-10-27): the same order from the vertex depth alone (no gl_FragDepth, so the GPU's early depth
        // test stays on). The 16-bit key zv only, at (zv + 0.25) / 2^24 in the depth buffer: the keyed draws use the
        // depth range 0 .. 2^-8 (Renderer::draw), so near 0 the float error of z * w / w and of the interpolation
        // stays under 0.02 of a 24-bit step and every pixel of the polygon rounds to the same stored value (ties exact,
        // as the gl_FragDepth path). The item's place is not in the depth: the items are drawn last-first instead
        // (Renderer::draw), so on a tie the earlier model, drawn later, wins by LEQUAL, inside one model the later
        // polygon. (zv * 2^-15 + 2^-17 - 1 is exact in a float.)
        gl_Position.z = (float(zv) * (1.0 / 32768.0) + (1.0 / 131072.0) - 1.0) * gl_Position.w;
#endif
    }
    if (uTie != 0.0) {   // Renderer::debugTie
        uint h = uint(gl_VertexID / 3) * 2654435761u + uint(uTieItem) * 40503u;
        gl_Position.z += uTie * (((h >> 15) & 1u) == 0u ? 1.0 : -1.0) * 2e-6 * gl_Position.w;
    }
    vUV = aUV + uUVScroll.xy; vRect = aRect; vFL = aFlagsLayer; vColor = aColor; vNrm = uRot * aNrm; vLodCoef = aLodCoef;
    // (#59: a scrolled polygon leaves its texture's rectangle, so it repeats like the board's: INSIDERECT (128, set
    // from the still texture points) would clamp it to the edge texels, the canal's water drawn out in long streaks)
    if (uUVScroll.z != 0.0) vFL.x &= ~128u;
)"  // (MSVC: the raw string's size limit)
R"(
    if (uShading == 1) {
        // chandshadow: HOTD runs the geometrizer without normals (boot: command 7's mode word & 3 = 2, MAME
        // geo_parse_nn_ns): each polygon's normal is the cross product of its transformed corners, normalized, and it
        // decides the face (culling), the light and the texture level. With a regular matrix that is the stored normal
        // turned (uRot * aNrm); a squashed one (the shadow pass: the model projected onto the floor, a singular matrix)
        // turns the corners' normal by the cofactor matrix instead: +-the floor's normal by the side the polygon faces
        // the shadow light, 0 for one seen edge-on. Polygons facing away from the light are rear faces and culled (MAME
        // 0164: the hall's chandelier leaves one blob under its middle, not the whole squashed model)
        vec3 c0 = uRot[0], c1 = uRot[1], c2 = uRot[2];
        float sc = length(c0) * length(c1) * length(c2);
        // (rellook 2026-10-30: singular against the biggest column cubed, not the product of the column lengths. The
        // hall's chandelier copy, diag(1.3, 0, 1.3) as the game builds it, has a middle column of float dust (or exactly 0)
        // pointing anywhere: against its own length that column did not look small, so in most frames the test failed, the normals stayed sideways (culled by the camera's side, drawn at the coarsest level) and
        // the copy drew hard black trapezoids instead of MAME's round blobs (MAME fullgame_us snap 0072). Every matrix
        // the old test caught still passes: sc <= m^3)
        float m = max(length(c0), max(length(c1), length(c2)));
        if (abs(dot(c0, cross(c1, c2))) <= 1e-3 * m * m * m) {
            vec3 g = aNrm.x * cross(c1, c2) + aNrm.y * cross(c2, c0) + aNrm.z * cross(c0, c1);
            float gl = length(g);
            vNrm = gl > 1e-5 * pow(sc, 2.0 / 3.0) ? g / gl : vec3(0.0);
        }
    }
    vNrmS = vNrm;   // (this corner's own: interpolated; vNrm is the provoking corner's)
    // flash: the model drawn with a flat header of the header RAM (Runtime::header_ram_flat; MAME draw_scanline_solid):
    // the polygon's texture, translucency, checker and mirror bits gone, its base colour = the palette entry; its light
    // parameter and double-sidedness are the polygon's own (attribute bits)
    uint pal = aPal;
    if (uFlat >= 0 && uShading == 1) {
        pal = uint(uFlat);
        vFL.x &= ~(1u | 2u | 4u | 8u | 16u);
    }
    if (pal < 1024u) {
        if (uShading == 1) {
            uint b = texelFetch(uSetPal, ivec2(int(pal), 0), 0).r;
            vColor.rgb = uvec3(b & 31u, (b >> 5) & 31u, (b >> 10) & 31u);
            // the grey look (palette_grey_build 0x1A400): palette bank 2, the polygon palette, is uploaded greyed
            // (palette_bank2_upload 0x1A300), entries 0-7 and 24-1023: (r + g + b) / 3, even, in all three channels.
            // The animated entries below are written ungreyed every vblank (palette_anim_copy 0x24E90), as there
            if (uGrey == 1 && (pal < 8u || pal >= 24u)) {
                uint g = ((vColor.r + vColor.g + vColor.b) / 3u) & 0x1Eu;
                vColor.rgb = uvec3(g);
            }
        }
        // cosmods: Rainbow Blood in step with the Chapter 4 screens (Fast): the blood entry takes their animated entry
        int palIdx = uRainbowSync >= 0 && uRainbow != 0 && uRainbow != 3 && pal == 1023u ? uRainbowSync : int(pal);
        uint p = texelFetch(uPalAnim, ivec2(palIdx, 0), 0).r;
        if (uPalOver != 0 && pal == 583u) p = uint(uPalOver);   // (v1.3.1: this afterimage's own colour, DrawItem::palOver)
        if (uBloodOver != 0 && pal == 1023u) {   // (a body's own blood: greyed as the bank is in the grey look)
            p = uint(uBloodOver);
            if (uGrey == 1) p = 0x8000u | ((((p & 31u) + ((p >> 5) & 31u) + ((p >> 10) & 31u)) / 3u) & 0x1Eu) * 0x421u;
        }
        if ((p & 0x8000u) != 0u) vColor.rgb = uvec3(p & 31u, (p >> 5) & 31u, (p >> 10) & 31u);
    }
    // cosmods: Rainbow Blood (RenderOptions::rainbow): the hue now, per draw item (its place) or one for all; arcade the
    // blood entry 1023 in it (not in the grey look: the game greys the blood too), PC the marked texels (fragment)
    vRainbow = vec3(1.0);
    vRainbowPal = 0.0;
    if (uRainbow == 3) vRainbow = uBloodRgb;   // the custom Blood Color: the wounds only (entry 1023 has it already)
    else if (uRainbow != 0) {
        // the splashes: a broad wave over the world (an RGB keyboard's: one rainbow in ~250 units, so a flying drop
        // changes colour slowly; was ~20 units and flickered); a body's parts: one colour, cycling (DrawItem::bloodHue)
        float h = uRainbowPhase + (uRainbow == 1 ? dot(uOffset, vec3(0.0043, 0.0029, 0.0061)) : 0.0);
        if (uBodyHue >= 0.0 && uBodyHue < 1.0) h = uBodyHue;   // a creature's own colour
        else if (uBodyHue >= 2.0 && uRainbow == 1) h = uRainbowPhase + fract(uBodyHue);   // cycling with the body's own offset (Together: one colour for all)
        if (uRainbowGame == 1) {   // the game's own rainbow (palette_animation's 90-colour table 0xAB120), blended
            float s = fract(h) * 90.0;
            int i = int(s) % 90;
            vRainbow = mix(uRainbowTable[i], uRainbowTable[(i + 1) % 90], s - floor(s));
        } else
            vRainbow = clamp(abs(fract(h + vec3(0.0, 2.0, 1.0) / 3.0) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
        if (uShading == 1 && pal == 1023u && uGrey == 0 && uRainbowSync < 0) vRainbowPal = 1.0;
    }
    // a blood mark's polygon (vRainbowPal -1): the game's by its entry, a mod model's by kBloodMarkPalette (2047)
    if (uMarkColor.a > 0.0 && (pal == 2047u || (uShading == 1 && int(pal) + 1 == uMarkEntry))) vRainbowPal = -1.0;
}
)";

const char* kFragmentShader = R"(#version 330 core
#ifdef HOTD_CONSERVATIVE_DEPTH
#extension GL_ARB_conservative_depth : enable
#ifdef GL_ARB_conservative_depth
layout (depth_greater) out float gl_FragDepth;
#endif
#endif
in vec3 vWorld;
in vec3 vModel;
in vec2 vUV;
flat in uvec4 vRect;
flat in uvec2 vFL;
flat in uvec4 vColor;
flat in vec3 vNrm;
in vec3 vNrmS;
flat in uint vLodCoef;
flat in ivec2 vSortDbg;
flat in float vSortKz;
flat in float vSortDepth;
flat in float vKeyBand;
in float vBandAdj;
flat in vec3 vRainbow;
flat in float vRainbowPal;
uniform vec3 uPcBloodTint;   // bloodmask: a pack page's blood mask texels: this colour (the Blood Color) times their brightness; Rainbow Blood: vRainbow
uniform int uPcTint;   // v1.3.1: DrawItem::pcTint (RGB555, R low; 0 none): a PC model's texels in that colour (the afterimages)
uniform int uRainbow;
uniform float uBodyHue;
uniform int uBloodRows;         // rainbow2: RenderOptions::bloodRowMask (bit = colour row 0..31)
// charmaker (game/charmaker.h): a custom character's part colors (DrawItem::charMode / charSkin / charOther). A pixel
// is skin, hair / clothes or neither by its part (charKind: charmaker::partKind) and its own color; charMode bit 0 recolors
// the skin, bit 1 the hair / clothes
// recap (scripted scenes): RenderOptions::sceneLook: the scene's own light and fog (0: off, nothing changes)
uniform int uScene;
uniform int uSceneSel;           // DrawItem::sceneLight: 1 the actors' light (uSceneAmb2 ...)
uniform vec3 uSceneAmb2;
uniform vec3 uSceneDiff2;
uniform vec3 uSceneLight2;
uniform vec3 uSceneAmb;
uniform vec3 uSceneDiff;
uniform vec3 uSceneLight;
uniform int uSceneFog;
uniform vec3 uSceneFogColor;
uniform vec2 uSceneFogRange;
uniform int uShading;            // 0 = DirectRgba, 1 = Model2Indexed
uniform int uCharMode;
uniform vec4 uMarkColor;   // blood marks (vRainbowPal -1: this polygon is one); w over 1.5: a custom character's own blood, 2 + his wounds' typical brightness
uniform vec3 uCharSkin;
uniform vec4 uCharThird;   // creator2: DrawItem::charThird (w 0: none)
uniform vec3 uCharOther;
uniform sampler2D uStrands;  // hairstrands: the game's own picture of combed hair (Renderer::strandsFrom): brightness about its middle
uniform vec4 uHair;          // hairstrands: the head's middle in its own space, 1 / its radius (w 0: no strands)
uniform vec3 uCharRef;   // creator: x the skin's, y the other pixels' own mean brightness on this model (charmaker::ownColor), z charKind (charmaker::PartKind)
// creator (user 12-23: "you have to be careful how you color the textures where it does affect the baked in texture shading"): the
// chosen color is the area's typical tone (`med`: the median brightness of its own texels, charmaker_colors.cpp); darker texels
// are darker by the same ratio, lighter ones lighter by it as far as there is room, then rolled off (a log curve that ends where
// the texture's white would: no two brightnesses become one), paler instead of clipped. Black and white leave room for the folds
// the Blood Color's presets (charmaker::bloodPreset) as the game's own tables / pages paint a red wound, per unit of its red
// (measured in the Gallery, arcade and PC models); any other color: itself
vec3 woundOfBlood(vec3 t, bool pc) {
    ivec3 k = ivec3(t * 255.0 + 0.5);
    if (k == ivec3(0x1E, 0x8A, 0x12)) return pc ? vec3(0.171, 0.514, 0.175) : vec3(0.007, 0.464, 0.0);
    if (k == ivec3(0x16, 0x30, 0xB4)) return pc ? vec3(0.155, 0.169, 0.901) : vec3(0.291, 0.605, 1.243);
    if (k == ivec3(0x7C, 0x12, 0x9E)) return pc ? vec3(0.845, 0.0, 1.191) : vec3(1.128, 0.595, 1.12);
    if (k == ivec3(0xB0, 0x9A, 0x10)) return pc ? vec3(1.071, 0.824, 0.0) : vec3(0.875, 0.751, 0.049);
    return t;
}
float gPale = 0.45;   // (how far a light part goes toward white; the Magicians' armor: hardly, or red came out pink: user 2027-01-01)
vec3 charTone(vec3 t, float l, float med) {
    const vec3 Y = vec3(0.299, 0.587, 0.114);
    const float kTop = 0.98;
    // (black hair, a black suit: steps nobody sees in the dark do not become white strands on red: levels under 8 count as one)
    float kDust = 0.004 + 0.031 * (1.0 - smoothstep(0.0, 0.15, med));
    float yt = dot(t, Y), y0 = clamp(yt, 0.045, 0.80);
    t = mix(t, vec3(yt), 0.04);   // (a full blue or yellow leaves its channels a little room too)
    t = yt < y0 ? t + (y0 - yt) : t * (y0 / yt);
    float x = (l + kDust) / (med + kDust), y = y0 * x;
    if (x < 1.0) y += 0.005 * (1.0 - x);   // (black: the deepest folds one step over nothing)
    // (light parts of a dark area, a white blouse in a dark jacket, bright flesh on dark legs: no nearer to white than they are in the
    // texture itself, so they keep their own folds instead of all becoming white)
    else y = min(y, y0 + (kTop - y0) * pow(clamp((l - med) / max(1.0 - med, 1e-3), 0.0, 1.0), 0.42));
    vec3 c = t * (y / y0);
    float m = max(c.r, max(c.g, c.b));
    if (m > 1.0) {
        c /= m;
        float yc = dot(c, Y);
        // (paler, but still the color: light folds on pale trousers came out as white blotches)
        c = mix(c, vec3(1.0), gPale * (1.0 - exp(-max(y - yc, 0.0) / max(1.0 - yc, 1e-4) / 0.45)));
    }
    return clamp(c, 0.0, 1.0);
}
)"  // (MSVC: the raw string's size limit)
R"(
// hairstrands (user 12-29: "the custom coloring on hair can be better"): the game paints hair in its darkest shades, all of them black on
// the screen: in a light color it was one flat patch. Such hair is shaded by what is under the black: the texel's own shade before
// the color tables (gTexel 0..1, -1 unknown), the light on its polygon, and, where the texture is plain black, the game's own picture
// of combed hair laid round the head
float gTexel = -1.0;
float hairStrand() {
    if (uHair.w <= 0.0) return 0.0;
    vec3 p = (vModel - uHair.xyz) * uHair.w;
    // (the level by the position: the angle jumps at the back of the head)
    float lod = log2(max(length(fwidth(p)) * 61.0, 1e-3));
    return textureLod(uStrands, vec2(atan(p.y, p.x) * 0.9549297, p.z * 0.8), lod).r * 2.0 - 1.0;   // (a head stands along its z)
}
// Samson's beard and moustache on his face's picture (128 x 128, the nose at the left): the shaggy patch along the jaw and the black
// band over his teeth (user 12-29, drawn on a picture); his mouth stays. 0 .. 1, the edge in single hairs (s: hairStrand)
float samsonBeard(vec2 u, float s) {
    float jaw = min(u.y - 101.0 + 0.36 * max(u.x - 10.0, 0.0), 86.0 - u.x) + 5.0 * s;
    float mouth = (length((u - vec2(21.0, 91.0)) / vec2(12.5, 6.8)) - 1.0) * 6.8;
    float lip = min(min(u.y - 80.5 - 0.5 * max(u.x - 26.0, 0.0), mouth), max(91.0 - u.y, u.x - 33.0)) + 1.5 * s;
    return smoothstep(-1.5, 2.5, max(jaw, 1.6 * lip));
}
// (its own light brown paint, and the black over it: the strands on all of it, or it is one white patch)
float samsonShade(float own, float s) { return mix(0.70, 0.92, own) + 0.42 * s; }
// (the people's pictures of nothing but hair: its red-brown strands are no skin (user 12-29: Rogan's white hair kept "the red brown shading"))
bool charAllHair() {
    int k = (int(vRect.x) >> 3) | (int(vRect.y) >> 3) << 9 | (int(vFL.y) & 1) << 18;
    return uShading == 1 && (vFL.x & 1u) != 0u && (k == 8356 || k == 28812 || k == 55320);   // (the beards)
}
vec3 charHair(vec3 t, float l, float med) {
    vec3 painted = charTone(t, l, med);
    float dark = 1.0 - smoothstep(0.08, 0.24, med);
    if (dark <= 0.0) return painted;   // (light hair has its strands in the open)
    float own = gTexel >= 0.0 ? smoothstep(0.0, 0.55, gTexel) : smoothstep(0.0, 0.14, l);
    float lit = 0.86 + 0.14 * dot(normalize(vNrm + vec3(0.0, 1e-4, 0.0)), normalize(vec3(0.35, 0.85, -0.4)));
    float y = lit * (mix(0.86, 1.18, own) + 0.50 * hairStrand() * (1.0 - own) * (1.0 - own));
    // (Samson's beard is painted light brown: its strands would fade out in one white patch)
    if (uShading == 1 && (vFL.x & 1u) != 0u && ((int(vRect.x) >> 3) | (int(vRect.y) >> 3) << 9 | (int(vFL.y) & 1) << 18) == 16548)
        y = lit * samsonShade(own, hairStrand());
    return mix(painted, clamp(charTone(t, med, med) * y, 0.0, 1.0), dark);
}
// the texture a pixel comes from (arcade: its rectangle on the sheets, PC: its page's own number) and the texel in it
int charTexKey() { return uShading == 1 ? (int(vRect.x) >> 3) | (int(vRect.y) >> 3) << 9 | (int(vFL.y) & 1) << 18 : int(vColor.r) | int(vColor.g) << 8; }
ivec2 charTexel() { return ivec2(mod(floor(vUV), vec2(vRect.zw))); }
)"  // (MSVC: the raw string's size limit)
R"(
// a person's head: the texels of a face, an ear or glasses, which are never hair (user 12-23: glasses, brows, lashes and lips never
// take the hair color; by hue and brightness a black lash is black hair). The faces' own rectangles, measured from the unwrapped
// textures: the hair on them is the top rows and the sideburns
bool charFace() {
    int k = charTexKey();
    ivec2 p = charTexel();
    if (uShading == 1) {
        if ((vFL.x & 1u) == 0u) return true;                                             // (glasses' arms and lenses)
        if (k == 2112 || k == 4212 || k == 8380 || k == 10444 || k == 16516 || k == 278696 || k == 301144)   // (the faces from the front)
            return p.y >= 30 && (p.y >= 44 || (p.x >= 10 && p.x <= 118));
        return k == 8372 || k == 278688 || k == 10304 ||                                       // (ears, a cheek)
               k == 16580 || k == 45136 || k == 30924 || k == 282816 || k == 293060 ||         // (eyes)
               k == 59500 || k == 286744;                                                      // (glasses)
    }
    if ((vFL.x & 1u) == 0u) return (vFL.x & 4096u) != 0u;                                // (kThin: glasses' arms)
    if (k == 551) return p.y >= 220 || (p.y < 62 ? p.x >= 128 && (p.x - 128) % 48 < (p.y >= 19 ? 42 : 30) && p.y >= 14 && p.y <= 31 : p.y >= 142 && p.y <= 159 && p.x < 192 && p.x % 48 < (p.y >= 147 ? 42 : 30)) ||
                       (p.x >= 176 && p.x < 192 && p.y >= 43 && p.y < 53) || (p.x >= 144 && p.x < 160 && p.y >= 171 && p.y < 181);
    if (k == 552) return p.y >= 220 || (p.y < 128 && p.x < 192 && p.x % 64 >= 32);
    if (k == 560) return (p.x >= 4 && p.x <= 56 && p.y >= 10 && p.y < 64) || (p.x >= 228 && p.x <= 240 && p.y >= 8 && p.y <= 20);
    if (k == 565) return (p.x >= 70 && p.x <= 122 && p.y >= 78 && p.y < 128) || (p.x >= 186 && p.x <= 205 && p.y >= 183 && p.y <= 194);
    if (k == 570 || k == 583) return p.x < 64 && p.y >= 10 && p.y < 64;
    if (k == 576) return (p.x >= 134 && p.x <= 186 && p.y >= 14 && p.y <= 32) || (p.x >= 176 && p.x <= 222 && p.y >= 112 && p.y <= 140);
    if (k == 581) return (p.x >= 70 && p.x <= 122 && p.y >= 14 && p.y < 64) || (p.x >= 176 && p.x <= 226 && p.y >= 14 && p.y < 64) ||
                        (p.x >= 32 && p.x <= 96 && p.y >= 142 && p.y <= 172) || (p.x >= 4 && p.x <= 20 && p.y >= 118 && p.y <= 136);
    return false;
}
// a creature's head: where its hair, beard or moustache is on its textures (user 12-28: "the hotd1 creatures white hair affacets
// the shading on the creature's faces"): every dark texel was hair, the hollows of the cheeks and round the eyes too. The heads are
// painted from the side, the nose at the left; measured from the unwrapped textures
// Simon's shaved sides and back: grey stubble, not black: all of it (the black alone was spots)
bool charStubble(float mx, ivec2 p) {
    if (uShading != 1 || (vFL.x & 1u) == 0u || charTexKey() != 24700) return false;
    return (p.x >= 76 && p.y < 104) || (p.x >= 48 && p.y < 60 && mx < 0.55);
}
bool charHairZone(ivec2 p) {
    if (uShading != 1 || (vFL.x & 1u) == 0u) return true;   // (a flat black piece: the cap of hair. The PC's pages: as before)
    int k = charTexKey();
    if (k == 24700) return p.y < 32 || (p.x >= 80 && p.y < 104);                                          // Simon: his flat top, the back
    if (k == 28768) return (p.x >= 84 && p.y < 108) || (p.x >= 74 && p.y < 56) || (p.x >= 40 && p.y < 28);   // Neil, Cyril
    if (k == 292976) return (p.x >= 52 && p.y < 46) || (p.x >= 86 && p.y < 112);                          // Kageo, Bourbon
    if (k == 16548) return false;                                                                         // Samson: samsonBeard
    if (k == 286844) return p.x >= 84 || (p.x >= 64 && p.y < 58) || p.y < 34 || (p.x >= 12 && p.x <= 42 && p.y >= 79);   // Harris: his moustache too
    if (k == 18668) return p.y < 10;                                                                      // Robert: the iron half, the other
    if (k == 20572) return p.x >= 76 || (p.x >= 44 && p.y < 48);
    if (k == 305240 || k == 282860) return p.x >= 60 && p.y < 108;                                        // Debu, Bentley (both halves)
    return k == 311376 || k == 40984 || k == 32776 || k == 311320 || k == 16472 || k == 286940;   // hair alone
}
// how much of a creature's head is hair here, 0 .. 1: over a few texels at the hair's edge, and from its black paint into the skin beside it
// (user 12-29: "the hair color issues i have is with the creatures": the hair ended in hard corners)
float charHairShare(float mx, bool redHair) {
    ivec2 p = charTexel();
    if (uShading == 1 && (vFL.x & 1u) != 0u && charTexKey() == 16548) {   // (Samson)
        return samsonBeard(mod(vUV, vec2(vRect.zw)), hairStrand());
    }
    float n = 0.0;
    for (int i = -2; i <= 2; ++i)
        for (int j = -2; j <= 2; ++j) {
            ivec2 q = p + ivec2(i, j) * 3;
            n += charStubble(mx, q) ? 1.0 : charHairZone(q) ? (redHair ? 1.0 : 1.0 - smoothstep(0.08, 0.30, mx)) : 0.0;
        }
    return smoothstep(0.15, 0.85, n / 25.0);
}
// the hips of Rogan, G and Dr. Curien (charmaker::hemColor): the texels of the trousers under the jacket
bool charHem() {
    int k = charTexKey();
    ivec2 p = charTexel();
    if (uShading == 1)
        return k == 20604 || (k == 224 && p.y >= 73) || (k == 278608 && (float(p.y) >= 90.0 - 0.22 * float(max(p.x - 70, 0)) || float(abs(p.x - 63)) < 0.3 * float(p.y - 58)));
    return (k == 560 && p.x < 80 && p.y >= 224) || (k == 565 && p.x >= 128 && p.y >= 101 && p.y < 128) || (k == 576 && p.x < 64 && p.y >= 36 && p.y < 64) ||
           (k == 581 && ((p.x >= 212 && p.y >= 160 && p.y < 180) || (p.x < 100 && p.y >= 176 && p.y < 200)));
}
// the shirt under a jacket (user 12-24: a garment's color stays on it): HOTD1's suits, Sophie's blouse, Dr. Curien's: the collar,
// the front and the tie, by their own places on the textures (a tie's V: its half width down from the collar)
float charVee(float y, float top, float y1, float y2) { return y < y1 ? mix(top, 4.0, y / y1) : y < y2 ? 4.0 : 0.0; }
bool charShirt(float sat, float mx) {
    int k = charTexKey();
    ivec2 p = charTexel();
    float x = float(p.x) + 0.5, y = float(p.y);
    if (uShading == 1) {
        if (k == 208) return abs(x - 64.0) < (y < 30.0 ? 23.5 : y < 70.0 ? mix(23.5, 12.0, (y - 30.0) / 40.0) : max(0.0, 12.0 * (116.0 - y) / 46.0));
        if (k == 278592 || k == 278608) return sat < 0.15 && mx > 0.6;
        return k == 28784 || k == 284792 || k == 36988 || k == 311304 || k == 309372 || k == 307216 || (k == 282688 && sat < 0.3);
    }
    if (k == 565) return y >= 70.0 && abs(x - 32.0) < 11.0 * clamp((120.0 - y) / 50.0, 0.0, 1.0);
    if (k == 560) return abs(x - 96.5) < charVee(y, 11.5, 35.0, 55.0) && x < 130.0 && y < 60.0;
    if (k == 581) return abs(x - 32.0) < charVee(y, 11.0, 35.0, 54.0) && y < 60.0;
    if (k == 576) return abs(x - 96.0) < charVee(y, 11.0, 38.0, 50.0) && y < 60.0;
    return (k == 570 || k == 583) && sat < 0.15 && mx > 0.45;   // (Sophie's white blouse)
}
)"  // (MSVC: the raw string's size limit)
R"(
vec3 charRecolor(vec3 c) {
    if (uCharMode >= 64) {   // (testing: where on which texture)
        int k = charTexKey();
        ivec2 p = charTexel();
        return uCharMode >= 128 ? vec3(float(k & 255), float((k >> 8) & 255), float(k >> 16)) / 255.0 : vec3(float(p.x & 255), float(p.y & 255), float((p.x >> 8) | (p.y >> 8) << 4)) / 255.0;
    }
    float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b));
    float sat = mx > 0.0 ? (mx - mn) / mx : 0.0, h = 0.0;
    if (mx > mn) {
        if (mx == c.r) h = mod((c.g - c.b) / (mx - mn), 6.0);
        else if (mx == c.g) h = (c.b - c.r) / (mx - mn) + 2.0;
        else h = (c.r - c.g) / (mx - mn) + 4.0;
        h /= 6.0;
    }
    int kind = int(uCharRef.z + 0.5), part = kind & 7;
    if (vRainbowPal < -0.5) return c;   // (a mark: markTint's already)
    float share = -1.0;   // (a creature's head: charHairShare)
    bool pc = uShading == 0, skin = false, keep = false;
    // the people's skin: the arcade's faces are orange to pale yellow, the PC's near white in the light
    bool people = pc ? (mx > ((kind & 128) != 0 ? 0.72 : 0.55) && ((sat < 0.2 && mx > 0.75) || ((h < 0.12 || h > 0.93) && sat < 0.86) || (h < 0.18 && sat < 0.45 && mx > 0.8)))
                     : ((mx > 0.66 || (mx > 0.4 && h < 0.10)) && (h < 0.17 || h > 0.95) && sat > 0.12 && !(h > 0.10 && sat > 0.80));
    bool red = (h < 0.045 || h > 0.95) && sat > 0.5, cold = h > 0.5 && h < 0.68;
    if (pc && (kind & 8) != 0) {   // (the PC's pages have their blood in the Blood Color, or Rainbow Blood's, from the load on)
        vec3 b = (uRainbow == 1 || uRainbow == 2) ? vRainbow : uPcBloodTint;
        if (b.g + b.b > 0.05) red = mx > 0.12 && all(lessThan(abs(c - b * mx), vec3(0.14 * mx + 0.02)));
    }
    if (part == 6) gPale = 0.08;
    if (part == 6) {   // the Magician, by his textures: the head: the face and ears (skin), the horns; the rest: the dark flesh (skin), the armor
        int k = charTexKey();
        ivec2 p = charTexel();
        bool flat1 = (vFL.x & 1u) == 0u;
        if (uShading == 1) {
            if (k == 280592 || k == 303160) return c;   // (the back of his head, the scar)
            skin = flat1 || k == 278648 || k == 278664 || k == 278568 || k == 278688 || k == 278720 || k == 278752 || k == 278768 || k == 294948 || k == 299096 || k == 299128;
        } else if (k == 558) {
            if (p.y < 63 && p.x >= 128 && p.x < 192) return c;
            skin = p.y < 63 || (p.x >= 128 && p.y < 128);
        } else
            skin = flat1 || (p.x < 159 && p.y >= 64 && p.y < 128) || (p.x < 192 && p.y >= 128 && p.y < 192);
    } else if ((kind & 8) != 0) {   // the zombies
        bool wound = (part != 0 || (kind & 64) != 0) && red && mx > 0.12 && (kind & (part == 2 ? 48 : 32)) == 0;   // (an area of its own: no skin or clothes color touches it)
        // (audit 12-25: a creature's wounds as the Gallery and the game draw that blood: the color times the pixel's red)
        if (wound && uMarkColor.w > 1.5) return clamp(woundOfBlood(uMarkColor.rgb, pc) * mx, 0.0, 1.0);
        keep = wound || (!pc && part != 0 && sat < 0.12 && mx > 0.9);   // (the eyes; the PC's foreheads are as white: tinted, still pale)
        if (part == 1) skin = (uCharMode & 2) == 0;
        else if (part == 2) {
            share = (kind & 64) != 0 ? 0.0 : charHairShare(mx, (kind & 16) != 0 && red);
            skin = share < 0.5;
        }
        else if (part == 3) {
            skin = true;
            if ((kind & 16) != 0) keep = wound || !(sat > 0.18 && (cold || (red && (pc || mx < 0.65))));
        } else if (part == 5) skin = cold && mx > 0.3;
    } else if (part == 2 && charAllHair()) {
        skin = false;
    } else if (part == 2 && (vFL.x & 1u) != 0u && (pc ? charTexKey() == 581 && charTexel().x >= 116 && charTexel().x < 152 && charTexel().y >= 96 && charTexel().y < 134 : charTexKey() == 20604)) {
        return c;   // ("Rogan 2"'s knitted cap is no hair: user 12-29)
    } else if (part == 2) {
        skin = people;
        // (black hair: only the dark texels are hair; a brow's edge, the lids, the lips are the skin's own shading, grey metal stays)
        bool iris = h > 0.45 && h < 0.75 && sat > 0.2 && mx > 0.12;
        bool line = (kind & 32) != 0 && !people && !iris && !(pc && sat > 0.75 && uCharRef.y > 0.06) && mx > (sat > 0.15 ? max(pc ? 0.26 : 0.20, 3.0 * uCharRef.y) : max(0.12, 1.2 * uCharRef.y));
        if (line) skin = sat > 0.15;
        if (pc && (h < 0.045 || h > 0.93) && sat < 0.75 && sat > 0.15 && mx > 0.35) skin = true;   // (its lips and lids)
        // (a face's own dark red-browns, the lids, the lips, the shade under the nose: the skin's shading; the black lines, the eyes and
        // the glasses stay. The zombie Sophie's face is grey: all of it but the white eyes)
        if (!skin && !iris && charFace()) {
            int k = charTexKey();
            if (k == 301144 || (pc && k == 583)) skin = mx > 0.15 && !(sat < 0.12 && mx > 0.8);
            else if ((vFL.x & 1u) != 0u) skin = (h < 0.13 || h > 0.93) && sat > 0.2 && mx > 0.2;
            keep = !skin;
        }
        else keep = !skin && (line || iris || (sat < 0.12 && mx > 0.5));   // (the eyes)
    } else if (part == 3) skin = people, keep = !skin;   // (the gun, the cuff)
    else if (part == 4) skin = people && h < (pc ? 0.18 : 0.155) && sat > (pc && mx > 0.8 && h < 0.18 ? 0.06 : 0.25) && mx > (pc ? 0.66 : 0.6) && (sat < 0.80 || h < 0.10) || pc && h > 0.58 && h < 0.72 && sat > 0.07 && sat < 0.22 && mx > 0.9 ||   // (the neck; the PC women's jaw is pale lilac)
                              pc && (charTexKey() == 570 && charTexel().x <= 20 && charTexel().y >= 188 && charTexel().y <= 212 || charTexKey() == 583 && charTexel().x >= 232 && charTexel().y >= 100 && charTexel().y <= 124);   // (Sophie's neck, white in the light)
    else if (part == 0 && (pc ? charTexKey() == 581 && charTexel().x >= 136 && charTexel().x <= 151 && charTexel().y >= 139 && charTexel().y <= 163 : charTexKey() == 282848))
        skin = people;   // (Dr. Curien's neck, in his coat's part)
    if (part == 0 && (kind & 8) == 0 && uCharThird.w != 0.0 && charHem())
        return uCharThird.w < 0.0 ? c : (uCharMode & 4) != 0 ? uCharThird.rgb : charTone(uCharThird.rgb, dot(c, vec3(0.299, 0.587, 0.114)), uCharThird.w);
    // (Sophie's skirt and her stockings share a part: only the dark red skirt is the Bottom's; the stockings are hers)
    bool skirt = part == 0 && (kind & 72) == 64 && sat > 0.7 && (pc || h < 0.045 || h > 0.95);
    if (part == 0 && (kind & 72) == 64 && !skirt) return c;
    if (!skin && (kind & 8) == 0 && (part == 0 || part == 4) && charShirt(sat, mx)) return c;
    // (the hair's edge painted on a face: from the brow's skin into the hair, the darker the more hair)
    if (part == 2 && !pc && (kind & 8) == 0 && (skin || keep) && (uCharMode & 6) == 2 && (vFL.x & 1u) != 0u) {
        int k = charTexKey();
        ivec2 p = charTexel();
        float edge = k == 8380 || k == 2112 || k == 4212 || k == 10444 || k == 16516 || k == 278696
            ? max(1.0 - smoothstep(10.0, 24.0, float(p.y)), (1.0 - smoothstep(8.0, 20.0, float(min(p.x, 127 - p.x)))) * (1.0 - smoothstep(44.0, 62.0, float(p.y)))) : 0.0;
        float w = edge * (1.0 - smoothstep(0.25, 0.80, dot(c, vec3(0.299, 0.587, 0.114))));
        if (w > 0.0) return mix((uCharMode & 1) != 0 && skin ? charTone(uCharSkin, dot(c, vec3(0.299, 0.587, 0.114)), uCharRef.x) : c, charHair(uCharOther, 0.0, uCharRef.y), w);
    }
    if (share > 0.0 && !keep && (uCharMode & 6) == 2) {
        float l = dot(c, vec3(0.299, 0.587, 0.114));
        return mix((uCharMode & 1) != 0 ? charTone(uCharSkin, l, uCharRef.x) : c, charHair(uCharOther, l, uCharRef.y), share);
    }
    if (keep || (skin ? (uCharMode & 1) == 0 : (uCharMode & 2) == 0)) return c;
    vec3 t = skin ? uCharSkin : uCharOther;
    if ((uCharMode & 4) != 0) return part == 3 ? t - vec3(16.0 / 255.0, 0.0, 0.0) : t;   // (testing: which pixels; the hands apart)
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    if (part == 2 && !skin) return charHair(t, l, uCharRef.y);
    return charTone(t, l, skin || skirt ? uCharRef.x : uCharRef.y);
}
// creator2: the Magician on a pack's own picture (HOTD2's): the red and pink is flesh, the grey his armor; his head's picture: the face at
// the left, the horns, the ears (the face's color); the teeth stay
vec3 charPack(vec3 c) {
    int kind = int(uCharRef.z + 0.5);
    // (a zombie's part in a pack's picture, HOTD2's Samson: by its colors as with the PC models; samcolor 12-23: the arcade left it plain)
    if ((kind & 7) != 6) return uShading == 0 || (kind & 8) != 0 ? charRecolor(c) : c;
    if (vRainbowPal < -0.5) return c;
    gPale = 0.08;
    float hi = max(c.g, c.b), l = dot(c, vec3(0.299, 0.587, 0.114)), k = smoothstep(0.18, 0.40, (c.r - hi) / max(c.r, 1e-3));
    if (c.g > 0.62 * c.r && c.b < 0.62 * c.r && c.r > 0.2) return c;
    bool head = (kind & 64) != 0;
    float u = fract(vUV.x / float(vRect.z));
    vec3 flesh = head ? (uCharThird.w > 0.0 ? charTone(uCharThird.rgb, l, 0.26) : c) : (uCharMode & 1) != 0 ? charTone(uCharSkin, l, 0.26) : c;
    vec3 plate = head && (u < 0.26 || u > 0.76) ? ((uCharMode & 1) != 0 ? charTone(uCharSkin, l, 0.34) : c) : (uCharMode & 2) != 0 ? charTone(uCharOther, l, head ? 0.24 : 0.34) : c;
    return mix(plate, flesh, k);
}
// cosmods: Rainbow Blood's creature wounds (arcade): the red of a creature's painted blood (its skin's colour rows, not
// the blood entry) in the creature's colour. A pixel's red beyond its other channels is the blood's share: that share
// takes the hue, the grey under it stays; only clearly red pixels (saturation 0.55+, green and blue alike: not orange
// skin or brown cloth)
vec3 woundTint(vec3 c) {
    float m = max(c.g, c.b);
    float s = (c.r - m) / max(c.r, 1e-3);
    float w = smoothstep(0.55, 0.75, s) * step(0.06, c.r) * (1.0 - smoothstep(0.15, 0.3, abs(c.g - c.b) / max(c.r, 1e-3)));
    return mix(c, vec3(m) + (c.r - m) * vRainbow, w);
}
uniform float uHybrid;
uniform vec2 uProj;
out vec4 oColor;
uniform sampler2DArray uLayers;  // RGBA pages, or R8 shade sheets (0-15)
uniform sampler2D uLuma;         // 128 x 128, values 0-63
uniform sampler2D uXlat;         // 256 x 96: row = channel * 32 + base value, column = brightness
uniform int uLighting;
uniform vec3 uLightDir;
uniform float uAmbient;
uniform int uFilter;
uniform int uTransp;             // RenderOptions::transparency: 0 Smooth, 1 Clean Edges, 2 Dithered (arcade)
uniform vec3 uCamPos;
uniform int uM2Gamma;            // MAME's output curve: max((v - 64) * 255 / 191, 0); 2: the 64 is uM2Black (bugs4, #23)
uniform float uM2Black;          // (Video > Black Level, 0 .. 63; at 64 uM2Gamma is 1: the curve exactly as before)
uniform vec3 uModTint;           // bossopt: x >= 0: a pack picture drawn unlit in this colour (HOTD2's afterimage, render/afterimage.h)
uniform vec3 uSrcLight;          // srclook: lighting = source: ambient, diffuse (Renderer::draw)
uniform int uM2Known;            // Model 2 lighting setup known (light vector + parameter table)
uniform vec3 uM2Light;
uniform float uM2Diffuse[32];
uniform float uM2Ambient[32];
uniform float uM2SpecScale[32];
uniform float uM2SpecCtl[32];
uniform int uSortItem;
uniform vec3 uCamFwd;            // the camera's +z in world space (MAME's specular uses the camera-space z)
const uint TEXTURED = 1u, MIRRORU = 2u, MIRRORV = 4u, TRANSLUCENT = 8u, CHECKER = 16u, DOUBLESIDED = 32u, HALFALPHA = 64u, INSIDERECT = 128u;
const uint SMOOTHNORMAL = 8192u;   // modelfit: kSmoothNormal
const uint SOFTALPHA = 16384u, SOFTFRINGE = 32768u;   // srclook: kSoftAlpha, kSoftFringe (a glTF BLEND material)
// srclook: a pack picture's texel left out? A custom model's (its rectangle 1 x 1: the picture's own size scales it):
// a BLEND material's solid copy keeps alpha >= 0.9, its fringe copy the rest (blended); a MASK material its alphaCutoff
// (lodCoef bits 0-4: 1 + cutoff x 30; 0 = 0.5). Everything else as before: under 0.5
uniform int uAdd;                // rigfix: 1 while an additive copy range is drawn
uniform int uHardFringe;         // portraitfix: RenderOptions::hardFringe
uniform float uAlpha;            // h2body: DrawItem::alpha (a BLEND material's texels: its solid copy goes into the fringe under 0.9)
bool packCut(float a) {
    // (P39: uAlpha under 0, DrawItem::blendAll: every texel in the blended copy at its own alpha, no solid middle with a step round it)
    if ((vFL.x & SOFTALPHA) != 0u && uAlpha < 0.0) return (vFL.x & SOFTFRINGE) == 0u || a * -uAlpha < 0.004;
    if ((vFL.x & SOFTALPHA) != 0u) a *= uAlpha;
    if ((vFL.x & (SOFTALPHA | SOFTFRINGE)) == SOFTFRINGE) return uAdd == 0 || a < 0.004;   // (rigfix: an additive material)
    if ((vFL.x & SOFTALPHA) != 0u && uHardFringe == 1) return (vFL.x & SOFTFRINGE) != 0u || a < 0.5;   // (portraitfix)
    if ((vFL.x & SOFTALPHA) != 0u) return (vFL.x & SOFTFRINGE) != 0u ? (a >= 0.9 || a < 0.004) : a < 0.9;
    uint c = vLodCoef & 31u;
    return a < (c != 0u && vRect.z == 1u && vRect.w == 1u ? float(c - 1u) / 30.0 : 0.5);
}
// the output alpha of a pack picture's texel (the fringe copy's own alpha, else opaque)
float packAlpha(float a) { return (vFL.x & SOFTFRINGE) != 0u ? ((vFL.x & SOFTALPHA) != 0u ? a * abs(uAlpha) : a) : 1.0; }
uniform int uClampUV;            // backgrounds: texture coordinates clamped inside the rectangle
uniform int uPcCullSign;         // which side of a PC polygon (normal from its vertex order) is the front
uniform int uCull;               // Model 2 back-face culling (MAME check_culling)
uniform int uMip;                // Model 2 texture mip levels
uniform float uFade;             // DrawItem::fade
uniform float uClipY;            // h2play: DrawItem::clipY (nothing under this world height)
uniform float uDissolve;         // vr141: DrawItem::dissolve (the VR fade-in: that part of the pixels left out, 4 x 4 ordered)
uniform int uSideOnly;           // DrawItem::sideOnly: no pixels inside the centred 4:3 picture
uniform mat4 uGameVP;            // vr141: a VR eye's draw: the game camera's 4:3 view-projection (the sideOnly pieces' clip)
uniform vec2 uSideClip;          // its centre x and half width in pixels
uniform int uSideCover;          // render5: 1 = uCover holds the zone's coverage (alpha > 0: drawn) for the sideOnly items
uniform sampler2D uCover;
uniform int uRamp;              // DrawItem::ramp (-1 off)
uniform vec3 uRampStops[5];
uniform int uGrey;               // RenderOptions::grey (the game's palette_grey_build look)
uniform vec3 uSepia[64];         // RenderOptions::sepia, 0..1
uniform int uIdMode;             // Renderer::debugIds
uniform int uTieItem;
vec3 greyLook(vec3 c) {          // grey level L = (r + g + b) / 3 (0..255) -> sepia[L / 4]
    int L = int(floor((c.r + c.g + c.b) * 255.0 / 3.0 + 0.5));
    return uSepia[clamp(L >> 2, 0, 63)];
}

int wrapCoord(int t, int size, bool mirror) {
    if (mirror) { int p = 2 * size; int m = ((t % p) + p) % p; return m < size ? m : p - 1 - m; }
    return ((t % size) + size) % size;
}
)"  // (MSVC: the raw string's size limit)
R"(
// texture packs (assets/mods.h): per set a map from the polygon's texture (PC: its page layer; arcade: sheet, rectangle
// position and size) to the pack picture's place in the atlas: x | atlas layer << 11, y, w, h (w 0 = the original)
uniform int uHasRepl;
uniform usampler2D uReplMap;
uniform sampler2DArray uRepl;
uniform int uPcFilter;           // RenderOptions::pcBilinear
uniform int uGreyRepl;           // RenderOptions::grey (pack pictures always take the sepia mapping)
uniform usampler2D uReplRef;     // arcade: the same map for the reference pictures (the original's exported colours)
ivec2 replPos = ivec2(-1);       // the map texel replEntry found (for uReplRef)
uvec4 replEntry() {
    if (uHasRepl == 0 || (vFL.x & TEXTURED) == 0u) return uvec4(0u);
    // a picture for this polygon colour only (arcade <id>-c<entry>): virtual key 2^18 + n, n + 1 in lodCoef bits 5-15
    uint vn = vLodCoef >> 5;
    if (vn != 0u) {
        int vk = 262144 + int(vn) - 1;
        replPos = ivec2(vk & 511, vk >> 9);
        uvec4 e = texelFetch(uReplMap, replPos, 0);
        if (e.z != 0u) return e;
    }
    int key;
    if (uShading == 1)
        key = ((int(vFL.y) & 1) << 17) | (((int(vRect.x) >> 5) & 63) << 11) | (((int(vRect.y) >> 5) & 31) << 6) |
              (clamp(int(round(log2(float(vRect.z)))) - 5, 0, 7) << 3) | clamp(int(round(log2(float(vRect.w)))) - 5, 0, 7);
    else
        key = int(vFL.y);
    replPos = ivec2(key & 511, (key >> 9) & 511);
    return texelFetch(uReplMap, replPos, 0);
}
vec4 replTexel(uvec4 e, ivec2 t) {
    int x = wrapCoord(t.x, int(e.z), (vFL.x & MIRRORU) != 0u), y = wrapCoord(t.y, int(e.w), (vFL.x & MIRRORV) != 0u);
    return texelFetch(uRepl, ivec3(int(e.x & 2047u) + x, int(e.y & 2047u) + y, int(e.x >> 11u)), 0);
}
// the polygon's texture coordinates (texels of the original) scaled to the picture's size; bilinear when asked or when
// the picture's size differs from the original's (a larger picture is meant to be smooth)
vec4 replSample(uvec4 e, vec2 uv, bool filt, bool clampUV) {
    vec2 sz = vec2(e.zw);
    vec2 p = uv / vec2(vRect.zw) * sz;
    if (clampUV) p = clamp(p, vec2(0.5), sz - 0.5);
    if (!filt && e.z == vRect.z && e.w == vRect.w) return replTexel(e, ivec2(floor(p)));
    p -= 0.5;
    ivec2 i = ivec2(floor(p));
    vec2 f = p - floor(p);
    vec4 a = replTexel(e, i), b = replTexel(e, i + ivec2(1, 0)), c = replTexel(e, i + ivec2(0, 1)), d = replTexel(e, i + ivec2(1, 1));
    if (min(min(a.a, b.a), min(c.a, d.a)) >= 1.0) return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
    // portraitfix: beside transparent texels the colour is weighted by alpha (their own colour left out): the HOTD2
    // pack's cut-out hair keeps magenta (its key colour) in the transparent texels, which bled into the edges
    vec4 w = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y) * vec4(a.a, b.a, c.a, d.a);
    float al = w.x + w.y + w.z + w.w;
    vec3 rgb = al > 1e-6 ? (a.rgb * w.x + b.rgb * w.y + c.rgb * w.z + d.rgb * w.w) / al : mix(mix(a.rgb, b.rgb, f.x), mix(c.rgb, d.rgb, f.x), f.y);
    return vec4(rgb, al);
}
// creator: a pack's character (charmaker::kPartPack): all of a draw one class, or by the picture's own: alpha 255 the part's color, 254
// the skin's, 253 painted blood (the character's Blood), less none (eyes, brows, glasses, buckles)
// (hairstrands: a pack's hair, whose own strands show: each doubling of the brightness is one step, so black hair keeps its strands in
// white and light hair does not break into black and white)
vec3 charPackHair(vec3 t, float l, float ref) {
    float steps = log2((l + 0.025) / (ref + 0.025));
    return clamp(charTone(t, ref, ref) * clamp(1.0 + 0.19 * steps, 0.45, 1.3), 0.0, 1.0);
}
// packtone (user 2027-01-01: "the hotd1 magician has better shading and sheen"): HOTD1's colors go on the pixel as it is lit, a pack's went on
// the bare picture, and the light after them cut every bright part off at one flat color. A pack's too, now: the picture at this pixel's
// light (gLit); gToned: the light is in the result
float gLit = 1.0, gShine = 0.0;
bool gToned = false;
// the Magicians' plates: dark toward their edges and away from the light, the full color only where they are bright, a sheen on top
vec3 charGloss(vec3 t, float l, float ref) {
    float top = max(t.r, max(t.g, t.b));
    vec3 h = t / max(top, 1e-3);
    float x = l * gLit / max(ref, 0.02), v = pow(top, 0.6) * pow(x / 1.8, 1.5);   // (the light twice: HOTD1's falls off as steeply)
    v = v < 0.7 ? v : 0.7 + 0.3 * (1.0 - exp(-(v - 0.7) / 0.3));
    float s = clamp(gShine * min(x, 1.5), 0.0, 0.35) * smoothstep(0.02, 0.3, top);
    return clamp(mix(h * v, mix(h, vec3(1.0), 0.7), s), 0.0, 1.0);
}
vec3 charPackAt(vec3 c, uvec4 e) {
    int kind = int(uCharRef.z + 0.5);
    if ((kind & 7) != 7) return charPack(c);
    if ((kind & 64) != 0) gPale = 0.08;
    bool skin = (kind & 16) != 0;   // (a picture with painted blood says by texel where: 252, markTint's)
    if ((kind & 8) != 0) {
        int a = int(replTexel(e, ivec2(floor(vUV / vec2(vRect.zw) * vec2(e.zw)))).a * 255.0 + 0.5);
        if (a == 253) return uMarkColor.w > 1.5 ? charTone(uMarkColor.rgb, dot(c, vec3(0.299, 0.587, 0.114)), uMarkColor.w - 2.0) : c;
        if (a == 251) {
            gToned = uCharThird.w > 0.0;
            return gToned ? charTone(uCharThird.rgb, gLit * dot(c, vec3(0.299, 0.587, 0.114)), uCharThird.w) : c;
        }   // (a jacket's lower half on the hips)
        if (uHair.w < 0.0 && int(replTexel(e, ivec2(vec2(0.16, 0.87) * vec2(e.zw))).a * 255.0 + 0.5) == 250) {   // (250: the recap Samson's face, as HOTD1's)
            // (a pack's body moves as one piece, no head's own space: the strands along the picture, as dense as round HOTD1's head)
            vec2 u = vUV / vec2(vRect.zw) * 128.0;
            float s = uHair.x * (textureLod(uStrands, u * vec2(0.0204, 0.0125), log2(max(length(fwidth(u)) * 1.3, 1e-3))).r * 2.0 - 1.0);
            float n = (uCharMode & 2) == 0 ? 0.0 : samsonBeard(mod(u, vec2(128.0)), s);
            float own = smoothstep(0.0, 1.6, dot(c, vec3(0.299, 0.587, 0.114)) / max(uCharRef.y, 1e-3));
            if (n > 0.0) return mix(c, clamp(charTone(uCharOther, uCharRef.y, uCharRef.y) * samsonShade(own, s), 0.0, 1.0), n);
            if (a == 250) return c;
        }
        if (a < 254) return c;
        skin = a == 254;
    }
    if ((uCharMode & (skin ? 1 : 2)) == 0) return c;
    // (black hair is black with grey specks: in a light color the steps between them are halved, or it looks spotted)
    float ref = skin ? uCharRef.x : uCharRef.y, l = dot(c, vec3(0.299, 0.587, 0.114));
    if (!skin && (kind & 32) != 0) return charPackHair(uCharOther, l, ref);
    gToned = true;
    vec3 t = skin ? uCharSkin : uCharOther;
    if ((kind & 64) != 0) return charGloss(t, l * gLit, ref);
    return charTone(t, (ref + (l - ref) * mix(0.4, 1.0, smoothstep(0.02, 0.12, ref))) * gLit, ref);
}
)"  // (MSVC: one raw string piece at most ~16 KB; the shader continues)
R"(
// modelfit (lighting = native, assets/mods.h xlatIndexPicture): a custom model's picture as colour-table indices, drawn like
// the game's own texels: the base rows (a palette entry's, G bit 7, or three neutral rows) through the colour table at
// the texel's brightness (A bits 0-5) times the polygon's light; the grey look as the native path has it
uniform usampler2D uSetPal;
uniform usampler2D uPalAnim;
// h2look (user 12-22: "the damaged models where you can clearly see the damaged blood to be colored"): a picture with
// painted blood (material extras blood = "wound", map y bit 11): its blood-red texels (red over the other channels by
// over 62 % of the red, fully at 82 %: skin, lips and brown hair stay under) in the hue of the blood the player chose at the texel's
// brightness, the rest as painted. The hue: Rainbow Blood's, else (arcade) the blood entry 1023 at full light through
// the monitor curve (Red, Green ... and Custom: the game writes the custom colour there), (PC) the Blood Color's tint
// the mark's texel in the rainbow's hue at its own brightest and darkest channel (its shading kept). redOnly: a mod's
// picture, only its blood-red texels (woundBlood's test)
vec3 markTint(vec3 c, bool redOnly) {
    float top = max(c.r, max(c.g, c.b)), low = min(c.r, min(c.g, c.b));
    float k = redOnly ? smoothstep(0.62, 0.82, (c.r - max(c.g, c.b)) / max(c.r, 1e-3)) * step(0.06, c.r) : 1.0;
    vec3 hue = uMarkColor.rgb / max(max(uMarkColor.r, max(uMarkColor.g, uMarkColor.b)), 1e-3);
    return mix(c, low + (top - low) * hue, k);
}
vec3 woundBlood(vec3 c) {
    float top = max(c.r, max(c.g, c.b));
    float k = smoothstep(0.62, 0.82, (c.r - max(c.g, c.b)) / max(c.r, 1e-3)) * step(0.06, c.r);
    if (k <= 0.0) return c;
    vec3 hue;
    if (uMarkColor.w <= 1.5 && (uRainbow == 1 || uRainbow == 2) && uBodyHue >= 6.0) return c;   // (Rainbow Blood, creature wounds as painted)
    if (uMarkColor.w > 1.5) hue = uMarkColor.rgb;   // (creator2: his own)
    else if (uRainbow == 1 || uRainbow == 2) hue = vRainbow;
    else if (uShading == 0) hue = uPcBloodTint;
    else {
        uint p = texelFetch(uPalAnim, ivec2(1023, 0), 0).r;
        if ((p & 0x8000u) == 0u) p = texelFetch(uSetPal, ivec2(1023, 0), 0).r;
        ivec3 rows = ivec3(int(p & 31u), int((p >> 5) & 31u), int((p >> 10) & 31u));
        hue = vec3(texelFetch(uXlat, ivec2(63, rows.r), 0).r, texelFetch(uXlat, ivec2(63, 32 + rows.g), 0).r,
                   texelFetch(uXlat, ivec2(63, 64 + rows.b), 0).r);
        float blk = uM2Gamma == 1 ? 64.0 : uM2Gamma == 2 ? uM2Black : 0.0;
        hue = max((floor(hue * 255.0 + 0.5) - blk) / (255.0 - blk), 0.0);
    }
    hue /= max(max(hue.r, max(hue.g, hue.b)), 1e-3);
    return mix(c, hue * top, k);
}
vec4 xlatTexel(uvec4 e, ivec2 t, float polyLuma) {
    ivec4 q = ivec4(floor(replTexel(e, t) * 255.0 + 0.5));
    if (q.a < 128) return vec4(0.0);
    int l = q.a & 63;
    int b = min(int(float(l == 0 ? 0 : l + 1) * polyLuma / 256.0), 63);   // (the export's brightness is lum * 255 / 256)
    ivec3 rows = q.rgb;
    if ((q.g & 128) != 0) {
        int entry = q.r | ((q.g & 3) << 8);
        uint p = texelFetch(uSetPal, ivec2(entry, 0), 0).r;
        rows = ivec3(int(p & 31u), int((p >> 5) & 31u), int((p >> 10) & 31u));
        if (uGrey == 1 && (entry < 8 || entry >= 24)) rows = ivec3(((rows.r + rows.g + rows.b) / 3) & 0x1E);
    }
    vec3 c = vec3(texelFetch(uXlat, ivec2(b, rows.r), 0).r, texelFetch(uXlat, ivec2(b, 32 + rows.g), 0).r,
                  texelFetch(uXlat, ivec2(b, 64 + rows.b), 0).r);
    if (uGrey == 1) {
        vec3 sep = c;
        for (int k = 0; k < 3; ++k) {
            int s = 0;
            for (int j = 0; j < 3; ++j) s += int(floor(texelFetch(uXlat, ivec2(b, j * 32 + rows[k]), 0).r * 255.0 + 0.5));
            sep[k] = uSepia[clamp((s / 3) >> 2, 0, 63)][k];
        }
        c = sep;
    }
    return vec4(c, 1.0);
}
// replSample's filtering on the drawn colours (each texel's own lookup), the transparent texels' colour left out
vec4 xlatSample(uvec4 e, vec2 uv, bool filt, float polyLuma) {
    vec2 sz = vec2(e.zw);
    vec2 p = uv / vec2(vRect.zw) * sz;
    if (!filt && e.z == vRect.z && e.w == vRect.w) return xlatTexel(e, ivec2(floor(p)), polyLuma);
    p -= 0.5;
    ivec2 i = ivec2(floor(p));
    vec2 f = p - floor(p);
    vec4 a = xlatTexel(e, i, polyLuma), b = xlatTexel(e, i + ivec2(1, 0), polyLuma);
    vec4 c = xlatTexel(e, i + ivec2(0, 1), polyLuma), d = xlatTexel(e, i + ivec2(1, 1), polyLuma);
    vec4 w = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y) * vec4(a.a, b.a, c.a, d.a);
    float cover = w.x + w.y + w.z + w.w;
    vec3 rgb = cover > 0.0 ? (a.rgb * w.x + b.rgb * w.y + c.rgb * w.z + d.rgb * w.w) / cover : vec3(0.0);
    return vec4(rgb, cover);
}
)"  // (MSVC: the raw string's size limit)
R"(
// Model 2 mip levels (MAME fetch_bilinear_texel): level L of a texture at ((x - 2048) >> L) & 2047, ((y - 1024) >> L) & 1023
// in texture RAM, on the other sheet for odd levels, size >> L
float shadeAtL(ivec2 t, int L) {
    int x = wrapCoord(t.x, int(vRect.z) >> L, (vFL.x & MIRRORU) != 0u);
    int y = wrapCoord(t.y, int(vRect.w) >> L, (vFL.x & MIRRORV) != 0u);
    int ox = ((int(vRect.x) - 2048) >> L) & 2047, oy = ((int(vRect.y) - 1024) >> L) & 1023;
    return floor(texelFetch(uLayers, ivec3(ox + x, oy + y, (int(vFL.y) & 1) ^ (L & 1)), 0).r * 255.0 + 0.5);
}
float shadeAt(ivec2 t) { return shadeAtL(t, 0); }
// bilinear shade of level L; a = coverage of non-transparent texels (shade 15 is transparent on translucent polygons)
float bilinearL(vec2 uv, int L, out float a) {
    vec2 p = uv / float(1 << L) - 0.5;
    // a texture shown once (kInsideRect): the footprint stays inside it at the polygon's edges (no wrap)
    if ((vFL.x & INSIDERECT) != 0u) p = clamp(p, vec2(0.0), vec2(ivec2(vRect.zw) >> L) - 1.0);
    ivec2 i = ivec2(floor(p));
    vec2 f = p - floor(p);
    float s00 = shadeAtL(i, L), s10 = shadeAtL(i + ivec2(1, 0), L), s01 = shadeAtL(i + ivec2(0, 1), L), s11 = shadeAtL(i + ivec2(1, 1), L);
    a = mix(mix(float(s00 != 15.0), float(s10 != 15.0), f.x), mix(float(s01 != 15.0), float(s11 != 15.0), f.x), f.y);
    return mix(mix(s00, s10, f.x), mix(s01, s11, f.x), f.y);
}
// team (2026-11-03, Transparency "Clean Edges" / "Dithered"): the bilinear shade of the solid texels only (shade 15,
// transparent, left out of the mix: Smooth's mix pulls the edge texels toward entry 15, a brown / dark fringe round blood
// splatters, floor stains and water); a = their cover, as bilinearL's
float bilinearSolid(vec2 uv, int L, out float a) {
    vec2 p = uv / float(1 << L) - 0.5;
    if ((vFL.x & INSIDERECT) != 0u) p = clamp(p, vec2(0.0), vec2(ivec2(vRect.zw) >> L) - 1.0);
    ivec2 i = ivec2(floor(p));
    vec2 f = p - floor(p);
    float s00 = shadeAtL(i, L), s10 = shadeAtL(i + ivec2(1, 0), L), s01 = shadeAtL(i + ivec2(0, 1), L), s11 = shadeAtL(i + ivec2(1, 1), L);
    vec4 w = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y) *
             vec4(float(s00 != 15.0), float(s10 != 15.0), float(s01 != 15.0), float(s11 != 15.0));
    a = w.x + w.y + w.z + w.w;
    return a > 0.0 ? dot(w, vec4(s00, s10, s01, s11)) / a : 15.0;
}
// the cut of a translucent texture's filtered cover: Smooth / Clean Edges at half cover; Dithered by a 4 x 4 ordered (Bayer)
// threshold per screen pixel, a screen-door stipple like the Model 2's checker polygons
bool coverCut(float a) {
    if (uTransp != 2) return a < 0.5;
    ivec2 q = ivec2(gl_FragCoord.xy) & 3;
    const float kBayer[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    return a < (kBayer[q.y * 4 + q.x] + 0.5) / 16.0;
}
// Model 2 microtexture (MAME fetch_bilinear_texel level -1; polish2): a 128 x 128 detail texture on the other sheet at
// (utexx, utexy), its coordinates scaled by 2^(2^minlod), blended in up to ~50 % where the polygon is closer than
// level 0 (layer bits 8 = on, 9-10 = minlod, 11 = utexx / 128, 12-13 = utexy / 128: ArcadeSource::buildMeshes)
float microShade(vec2 uv) {
    int m = int(vFL.y);
    float s = exp2(float(1 << ((m >> 9) & 3)));
    vec2 p = uv * s - 0.5;
    ivec2 i = ivec2(floor(p));
    vec2 f = p - floor(p);
    int bx = ((m >> 11) & 1) * 128, by = ((m >> 12) & 3) * 128, sh = (m & 1) ^ 1;
    float s00 = floor(texelFetch(uLayers, ivec3(bx + (i.x & 127), by + (i.y & 127), sh), 0).r * 255.0 + 0.5);
    float s10 = floor(texelFetch(uLayers, ivec3(bx + ((i.x + 1) & 127), by + (i.y & 127), sh), 0).r * 255.0 + 0.5);
    float s01 = floor(texelFetch(uLayers, ivec3(bx + (i.x & 127), by + ((i.y + 1) & 127), sh), 0).r * 255.0 + 0.5);
    float s11 = floor(texelFetch(uLayers, ivec3(bx + ((i.x + 1) & 127), by + ((i.y + 1) & 127), sh), 0).r * 255.0 + 0.5);
    return mix(mix(s00, s10, f.x), mix(s01, s11, f.x), f.y);
}
float lightFactor() {
    if (uLighting == 0 || dot(vNrm, vNrm) < 0.01) return 1.0;
    // portraitfix: a pack polygon with corner normals (kSmoothNormal: a rig's, skinned) by this pixel's normal: the
    // provoking corner's alone lit each triangle flat (the Gallery's and the cards' crumpled, patchy faces)
    if ((vFL.x & SMOOTHNORMAL) != 0u && dot(vNrmS, vNrmS) > 1e-12 && replEntry().z != 0u)
        return uAmbient + (1.0 - uAmbient) * abs(dot(normalize(vNrmS), uLightDir));
    return uAmbient + (1.0 - uAmbient) * abs(dot(normalize(vNrm), uLightDir));
}
)"  // (MSVC: the raw string's size limit)
R"(
// prepass (2026-10-27): the depth-only pass before the opaque pass (Renderer::draw): only main()'s discards, the same
// tests on the same values (a pixel this drops, main() drops too, and the other way round), no colour
uniform int uPrepass;
void prepassDiscards() {
    if (uShading == 1) {
        if (uCull == 1 && (vFL.x & DOUBLESIDED) == 0u && dot(vNrm, vWorld - uCamPos) < 0.0) discard;
        uvec4 re = replEntry();
        bool fromPack = re.z != 0u;
        if ((vFL.x & TEXTURED) != 0u && (vFL.x & TRANSLUCENT) != 0u && !fromPack) {
            if (uFilter == 1) {
                int maxLevel = max(int(round(log2(float(min(int(vRect.z), int(vRect.w)))))) - 1, 0);
                float coef = (vLodCoef & 31u) < 31u ? 350.725 * pow(0.70710678, float(vLodCoef & 15u)) : 0.0;
                float dist = coef * 4.0 * abs(dot(vNrm, vWorld - uCamPos));
                float z = 1.0 / gl_FragCoord.w;
                float lod = uMip == 1 ? (dist > 0.0 ? 2.0 * log2(z) - log2(dist) : 100.0) : 0.0;
                int L = clamp(int(floor(lod)), 0, maxLevel);
                float a;
                bilinearL(vUV, L, a);
                if (lod > 0.0 && L < maxLevel) {
                    float a2;
                    bilinearL(vUV, L + 1, a2);
                    a = mix(a, a2, fract(lod));
                }
                if (coverCut(a)) discard;
            } else if (shadeAt(ivec2(floor(vUV))) == 15.0) discard;
        }
        // (srclook: packCut; a native picture's cover as xlatSample draws it)
        if (fromPack && packCut((re.y & 0x2000u) != 0u ? xlatSample(re, vUV, uFilter == 1, 255.0).a : replSample(re, vUV, uFilter == 1, false).a)) discard;
    } else {
        if (uCull == 1 && (vFL.x & DOUBLESIDED) == 0u && float(uPcCullSign) * dot(vNrm, vWorld - uCamPos) < 0.0) discard;
        if (uClampUV == 0 && 1.0 / gl_FragCoord.w > 4000.0) discard;
        uvec4 re = replEntry();
        if (re.z != 0u) {
            if (packCut(replSample(re, vUV, uPcFilter == 1, uClampUV == 1).a)) discard;   // (srclook)
        } else if ((vFL.x & TEXTURED) != 0u) {
            vec4 c;
            if (uClampUV == 1) c = textureLod(uLayers, vec3(clamp(vUV, vec2(0.5), vec2(vRect.zw) - 0.5) / vec2(vRect.zw), float(vFL.y)), 0.0);
            else c = texture(uLayers, vec3(vUV / vec2(vRect.zw), float(vFL.y)));
            if (c.a < 0.5) discard;
        }
    }
}
)"  // (MSVC: the raw string's size limit)
R"(
uniform int uOwnLight;    // DrawItem::ownLight: a pack's full-color picture lit whole, whatever way it faces (the HUD's weapon icons); the game's own: as the scene lights it
uniform int uFrontOnly;   // h2body: a pack model with sides = front: nothing of a face seen from behind (its corner's normal, as stored: outward)
// 4P: the colours' level (half luminance, half the strongest channel) through the seat's ramp
vec3 seatRamp(vec3 c) {
    float t = clamp(0.5 * dot(c, vec3(0.299, 0.587, 0.114)) + 0.5 * max(c.r, max(c.g, c.b)), 0.0, 1.0) * 4.0;
    int k = min(3, int(t));
    return mix(uRampStops[k], uRampStops[k + 1], t - float(k));
}

void main() {
    if (vWorld.y < uClipY) discard;
    if (uFrontOnly == 1 && dot(vNrm, vWorld - uCamPos) > 0.0) discard;
    if (uDissolve > 0.0) {   // vr141 (#78): a creature fading in (VR): a 4 x 4 ordered dither's share of its pixels left out
        ivec2 q = ivec2(gl_FragCoord.xy);
        int a = ((q.x ^ q.y) & 1) * 2 + (q.y & 1), b = (((q.x >> 1) ^ (q.y >> 1)) & 1) * 2 + ((q.y >> 1) & 1);
        if ((float(a * 4 + b) + 0.5) / 16.0 < uDissolve) discard;
    }
#ifdef BAND_SHIFT_TEST
    if (uBandShift > 1e30) discard;   // (sinkfix test: an extra uniform first, the others at other places)
#endif
#ifdef SORT_FRAGDEPTH
    gl_FragDepth = vSortDepth >= 0.0 ? vSortDepth : gl_FragCoord.z;   // Arcade Sort: the polygon's key (vertex shader)
    if (vSortDepth < -1.5) {   // (a mod's item close by: this pixel's own z in the keys' scale)
        float z = dot(vWorld - uCamPos, uCamFwd), k = 1024.0 * max(z, 0.0);
        if (z >= 4.0) {
            uint u = floatBitsToUint(z);
            k = float((u >> 23) - 128u) * 4096.0 + float(u & 0x7FFFFFu) / 2048.0;
        }
        gl_FragDepth = clamp((k * 256.0 + float(min(uSortItem, 127) * 2 + 1)) / 16777215.0, 0.0, 1.0);
    }
#endif
#ifdef KEY_BAND_FRAG
    // depthfix: the key band (vertex shader) per pixel: this pixel's own depth (1 / gl_FragCoord.w = view z) drawn to
    // the polygon's rounded key by at most uHybrid of it, the tweaks' offset on top
    if (vKeyBand >= 0.0) {
        float w0 = 1.0 / gl_FragCoord.w;
        float s = clamp(vKeyBand, w0 * (1.0 - uHybrid), w0 * (1.0 + uHybrid)) + vBandAdj;
        gl_FragDepth = clamp((uProj.x - uProj.y / max(s, 1e-3)) * 0.5 + 0.5, 0.0, 1.0);
    } else {
        gl_FragDepth = gl_FragCoord.z;
    }
#endif
    if ((vFL.x & CHECKER) != 0u && ((int(gl_FragCoord.x) + int(gl_FragCoord.y)) & 1) != 0) discard;
    if (uSideOnly == 1 && abs(gl_FragCoord.x - uSideClip.x) < uSideClip.y) discard;
    // vr141 (#78): a VR eye (uSideClip.y < 0): a neighbouring zone's piece across the game camera's 4:3 edge is drawn
    // with the zone (depth-tested) only outside the game camera's 4:3 frustum, where the arcade's zone list decides
    if (uSideOnly == 1 && uSideClip.y < 0.0) {
        vec4 g = uGameVP * vec4(vWorld, 1.0);
        if (g.w > 0.0 && abs(g.x) < g.w && abs(g.y) < g.w) discard;
    }
    // render5 (the player's list: "background areas not culled through empty doors"): a neighbouring zone's piece fills
    // only a hole of the side strip itself. Where the zone drew nothing in the 4:3 picture's edge column and nothing
    // between it and this pixel (a doorway / opening the original shows black running out of the picture), it stays
    // black as the picture's own part of that opening; the zone's own pixels are never covered (uCover: its alpha)
    if (uSideCover == 1 && uSideOnly == 1) {
        ivec2 p = ivec2(gl_FragCoord.xy);
        if (texelFetch(uCover, p, 0).a > 0.0) discard;
        int dir = gl_FragCoord.x < uSideClip.x ? -1 : 1;
        int xe = int(floor(uSideClip.x + float(dir) * (uSideClip.y - 0.5)));   // the picture's last column on this side
        bool open = texelFetch(uCover, ivec2(xe, p.y), 0).a == 0.0;
        int d = abs(p.x - xe), st = max(1, d / 96);
        for (int k = st; k < d && open; k += st)
            if (texelFetch(uCover, ivec2(xe + dir * k, p.y), 0).a > 0.0) open = false;
        if (open) discard;
    }
)"  // (MSVC: the raw string's size limit)
R"(
    if (uPrepass == 1) {   // (colour writes off)
        prepassDiscards();
        oColor = vec4(0.0);
        return;
    }
    float lf = lightFactor();
    if (uShading == 1) {
        // Model 2 (MAME geo_parse_*, check_culling): a polygon whose normal points toward the viewer (dot(normal, point) < 0
        // in camera space) is the rear face and is not drawn unless the polygon is double-sided
        if (uCull == 1 && (vFL.x & DOUBLESIDED) == 0u && dot(vNrm, vWorld - uCamPos) < 0.0) discard;
        // polygon luma 0-255 (MAME geo_parse_*); without a known setup: the approximation, scaled to 255
        float polyLuma = 255.0 * lf;
        if (uM2Known == 1 && uLighting == 1) {
            int pi = int((vFL.x >> 8) & 31u);
            // modelfit: a custom model's file normals (kSmoothNormal): this pixel's. smooth (2026-12-20): lit as Gouraud
            // hardware lights them, by the outward normal alone (light = -n . l, the side a front face is lit from): no
            // per-polygon "which side is the viewer on" test, which flipped whole triangles near a silhouette (where the
            // provoking corner's normal turns away from the viewer) and on the far side of a double-sided polygon
            // (only a pack's polygons: on the game's own, flags bit 13 is also the decal layer of markCoplanarLayers,
            // e.g. the eyes, which keep the light they had)
            vec3 n = vNrm;
            if ((vFL.x & SMOOTHNORMAL) != 0u && dot(vNrmS, vNrmS) > 1e-12) {
                n = normalize(vNrmS);
                if (dot(n, vNrm) < 0.0) n = -n;
            }
            float dotl = dot(n, uM2Light), dotp = dot(vNrm, vWorld - uCamPos);
            float l = dotl * dotp < 0.0 ? 0.0 : abs(dotl);
            if ((vFL.x & SMOOTHNORMAL) != 0u && dot(vNrmS, vNrmS) > 1e-12 && replEntry().z != 0u) {   // (smooth: the outward normal's light)
                n = normalize(vNrmS);
                dotl = dot(n, uM2Light);
                l = max(-dotl, 0.0);
            }
            // MAME geo_parse_*_s: specular = (2 (n . l) n - l) . z, powers by the parameter's control byte
            float spec = 0.0;
            int ctl = int(uM2SpecCtl[pi]);
            if (ctl != 0) {
                spec = max(dot(2.0 * dotl * n - uM2Light, uCamFwd), 0.0);
                if ((ctl >> 1) != 0) spec *= spec;
                if ((ctl >> 2) != 0) spec *= spec;
                if (((ctl + 1) >> 3) != 0) spec *= spec;
                spec *= uM2SpecScale[pi];
            }
            polyLuma = floor(clamp(l * uM2Diffuse[pi] + uM2Ambient[pi] + spec, 0.0, 255.0));
        }
        uvec4 re = replEntry();   // a pack picture (assets/mods.h): below, after the original's colour
        bool fromPack = re.z != 0u;
        float shade = 15.0;
        // modelfit: a blood shape on a translucent effect (the blood spray): the original's texels there are mostly
        // transparent (shade 15) or dark, where the colour table's dark end is grey for every row, not the blood colour
        // (the shape came out grey). Its pixels take the blood colour of a full texel at the polygon's light instead,
        // times the picture's brightness over that colour's at full light
        bool bloodFull = false;
        if ((vFL.x & TEXTURED) != 0u) {
            bool translucent = (vFL.x & TRANSLUCENT) != 0u;
            if (uFilter == 1) {
                // level from the screen-space texel footprint (Model 2 picks it per pixel from depth and a polygon LOD);
                // down to 2x2 texels, blending with the next level like MAME
                int maxLevel = max(int(round(log2(float(min(int(vRect.z), int(vRect.w)))))) - 1, 0);
                // MAME draw_scanline_tex: level = log2(z^2 / distance), distance = coef[attr >> 27] * |normal . point| * LOD
                // (geometrizer); HOTD's coefficient table is 350.725 / sqrt(2)^(i mod 16) (entry 31 unset = 0) and LOD 4.0
                // (work RAM 0x51E8C0, sent once at boot)
                float coef = (vLodCoef & 31u) < 31u ? 350.725 * pow(0.70710678, float(vLodCoef & 15u)) : 0.0;   // (bits 5-15: texture packs)
                float dist = coef * 4.0 * abs(dot(vNrm, vWorld - uCamPos));
                float z = 1.0 / gl_FragCoord.w;
                float lod = uMip == 1 ? (dist > 0.0 ? 2.0 * log2(z) - log2(dist) : 100.0) : 0.0;
                int L = clamp(int(floor(lod)), 0, maxLevel);
                float a;
                bool solid = translucent && uTransp != 0 && !fromPack;   // (Clean Edges / Dithered: the solid texels' colour)
                shade = solid ? bilinearSolid(vUV, L, a) : bilinearL(vUV, L, a);
                if (lod > 0.0 && L < maxLevel) {
                    float a2;
                    float s2 = solid ? bilinearSolid(vUV, L + 1, a2) : bilinearL(vUV, L + 1, a2);
                    float fr = fract(lod);
                    if (solid) {   // the two levels' solid shades by their cover
                        float w0 = a * (1.0 - fr), w1 = a2 * fr;
                        shade = w0 + w1 > 0.0 ? (shade * w0 + s2 * w1) / (w0 + w1) : 15.0;
                    } else
                        shade = mix(shade, s2, fr);
                    a = mix(a, a2, fr);
                } else if (lod < 0.0 && (int(vFL.y) & 0x100) != 0) {
                    // MAME: frac = min(-mml >> minlod, 127) / 256, mml = 128 x the level
                    float fr = min(floor(floor(-lod * 128.0) / float(1 << ((int(vFL.y) >> 9) & 3))), 127.0) / 256.0;
                    shade = mix(shade, microShade(vUV), fr);
                }
                if (translucent && !fromPack && coverCut(a)) discard;
            } else {
                shade = shadeAt(ivec2(floor(vUV)));
                if (translucent && shade == 15.0 && !fromPack) discard;
            }
            bloodFull = translucent && fromPack && (re.y & 0x4000u) != 0u;
        }
        int b;
        if (bloodFull) {
            b = int(polyLuma) >> 2;   // (a blood shape on a translucent effect: a full texel, above)
        } else if ((vFL.x & TEXTURED) != 0u) {
            int idx = int(vColor.w) * 128 + int(shade * 8.0);
            float lum = floor(texelFetch(uLuma, ivec2(idx % 128, idx / 128), 0).r * 255.0 + 0.5);
            gTexel = shade / 15.0;
            b = min(int(lum * polyLuma / 256.0), 63);   // model2rd.ipp: lumaram[lumabase + (t >> 1)] * luma / 256
        } else {
            b = int(polyLuma) >> 2;                     // untextured: luma >> 2
        }
        oColor = vec4(texelFetch(uXlat, ivec2(b, int(vColor.r)), 0).r,
                      texelFetch(uXlat, ivec2(b, 32 + int(vColor.g)), 0).r,
                      texelFetch(uXlat, ivec2(b, 64 + int(vColor.b)), 0).r, 1.0);
        // cosmods: the rainbow blood (entry 1023), each channel between its rows 0 and 31 at this brightness: smooth.
        // Its 5-bit values through the rows flickered (user's clip 2026-11-03): rows between are other colours (the
        // creatures' swapped rows), so a channel crossing one jumped
        if (vRainbowPal > 0.5) {
            vec3 t = oColor.rgb;   // (angle: GLSL ES indexes a fragment output by constants only; it failed to compile)
            for (int c = 0; c < 3; ++c) {
                float lo = texelFetch(uXlat, ivec2(b, 32 * c), 0).r, hi = texelFetch(uXlat, ivec2(b, 32 * c + 31), 0).r;
                t[c] = lo + (hi - lo) * vRainbow[c];
            }
            oColor.rgb = t;
        }
        // rainbow2: the creatures' blood rows (uBloodRows: the rows GGSET set by the blood colour) in the rainbow, every
        // shade (the pale pink inside the wounds too), as tintBloodRows does with the custom colour (game/view.cpp): per
        // brightness the grey under the row (its lowest channel) kept, the colour above it the rainbow's (its brightest
        // channel scaled to 1), times that brightest channel. Per pixel and per item: each splash / body its own hue,
        // nothing re-uploaded. Not with Creature Blood Off (uBodyHue 6..7: the wounds as painted) or the grey look
        int bloodRows = 0;   // (the channels coloured here)
        if ((uRainbow == 1 || uRainbow == 2) && uBloodRows != 0 && uGrey == 0 && uBodyHue < 6.0) {
            float top = max(max(vRainbow.r, vRainbow.g), max(vRainbow.b, 1e-3));
            vec3 t = oColor.rgb;   // (angle: a fragment output indexed by constants only)
            for (int c = 0; c < 3; ++c) {
                int row = int(vColor[c]);
                if (row < 32 && ((uBloodRows >> row) & 1) != 0) {
                    float x0 = texelFetch(uXlat, ivec2(b, row), 0).r, x1 = texelFetch(uXlat, ivec2(b, 32 + row), 0).r,
                          x2 = texelFetch(uXlat, ivec2(b, 64 + row), 0).r;
                    float lo = min(x0, min(x1, x2)), hi = max(x0, max(x1, x2));
                    t[c] = (lo + (hi - lo) * vRainbow[c] / top) * top;
                    ++bloodRows;
                }
            }
            oColor.rgb = t;
        }
        // a pack picture: the reference picture holds the original's colours as the export would write them here (full
        // light, the load-time colour table, the palette entry the loader found closest to the picture). k = this
        // pixel's original brightness (its lighting, palette animation, the colour rows the game swaps: GGSET's bright
        // red blood) over the reference's. Map y bit 15 (the picture lies close to its reference: an edit of this
        // chapter's export): the picture's change from the reference, times k, is added to the original colour (every
        // polygon colour of a shared texture kept; an unchanged export draws as the original). Else (repainted, or
        // exported in another chapter's colours): the picture's colours times k. Its alpha replaces the translucency
)"  // (MSVC: the raw string's size limit)
R"(
        // srclook (2026-12-20, lighting = source, map y bit 12; private ENGINE2.md #1): HOTD2's look, a full-colour texel
        // times a smooth light (PowerVR Gouraud): ambient + diffuse (uSrcLight) x the file normal's light (the Model 2 light
        // direction, on the side the native path lights), times a light tint toward the area's light colour (the colour
        // table's neutral row 31 at full brightness, normalised; vColor.w / 127 of it: scene_tint). Kd (vColor.rgb / 31)
        // multiplies. No colour-table rows, no monitor curve
        if (fromPack && uModTint.x >= 0.0) {   // bossopt: HOTD2's afterimage: its picture times its colour (no light, no fade)
            vec4 c = replSample(re, vUV, uFilter == 1, false);
            if (packCut(c.a)) discard;
            oColor = vec4(c.rgb * uModTint, packAlpha(c.a));
            if (uIdMode == 1) oColor = vec4(float(uTieItem & 255) / 255.0, float((uTieItem >> 8) & 255) / 255.0, 0.0, 1.0);
            return;
        }
        if (fromPack && (re.y & 0x1000u) != 0u) {
            vec4 c = replSample(re, vUV, uFilter == 1, false);
            if (packCut(c.a)) discard;   // (srclook: glTF alpha)
            if ((re.y & 0x0800u) != 0u) c.rgb = woundBlood(c.rgb);   // (h2look: painted blood in the blood colour)
            if (vRainbowPal < -0.5 && uGreyRepl == 0) c.rgb = markTint(c.rgb, true);
            float light = lf;
            if (uM2Known == 1 && uLighting == 1) {
                vec3 n = vNrm;
                bool smoothN = (vFL.x & SMOOTHNORMAL) != 0u && dot(vNrmS, vNrmS) > 1e-12;   // (smooth: as above)
                if (smoothN) n = normalize(vNrmS);
                float dotl = dot(n, uM2Light), dotp = dot(vNrm, vWorld - uCamPos);
                light = clamp(uSrcLight.x + uSrcLight.y * (smoothN ? max(-dotl, 0.0) : dotl * dotp < 0.0 ? 0.0 : abs(dotl)), 0.0, 1.25);
            }
            if (uOwnLight == 1) light = 1.0;
            light *= uSrcLight.z;   // (srcbright: brightness =)
            if (uCharMode != 0) {   // (creator2)
                gLit = light;
                if (uM2Known == 1 && uLighting == 1 && uOwnLight == 0) {   // (the sheen, as MAME's specular above)
                    bool smoothN = (vFL.x & SMOOTHNORMAL) != 0u && dot(vNrmS, vNrmS) > 1e-12;
                    vec3 n = smoothN ? normalize(vNrmS) : vNrm;
                    gShine = 0.45 * pow(max(dot(2.0 * dot(n, uM2Light) * n - uM2Light, uCamFwd), 0.0), 6.0);
                }
                c.rgb = charPackAt(c.rgb, re);
                if (gToned) light = 1.0;
            }
            vec3 sl = vec3(texelFetch(uXlat, ivec2(63, 31), 0).r, texelFetch(uXlat, ivec2(63, 63), 0).r, texelFetch(uXlat, ivec2(63, 95), 0).r);
            // (portraitfix: a picture over a key colour, the cards / thumbnails, RenderOptions::hardFringe: no area tint, the
            // gallery stage's sunset turned the cards' faces orange)
            vec3 tint = mix(vec3(1.0), sl / max(max(sl.r, max(sl.g, sl.b)), 1e-3), uHardFringe == 1 ? 0.0 : float(vColor.w) / 127.0);
            vec3 rgb = clamp(c.rgb * (vec3(vColor.rgb) / 31.0) * light * tint, 0.0, 1.0);
            // h2look (user 12-22: the chapter start's red freeze frame left the HOTD2 models bluish): the grey look on an
            // on-screen colour as the game's own pixels take it: the grey level back through the monitor curve into the
            // colour table's range, the sepia ramp there, then the curve again (greyLook alone skipped the curve: the
            // ramp's dark end ~64 stayed grey-blue instead of black, the reds pale)
            if (uGreyRepl == 1) {
                float blk = uM2Gamma == 1 ? 64.0 : uM2Gamma == 2 ? uM2Black : 0.0;
                float L = (rgb.r + rgb.g + rgb.b) / 3.0;
                vec3 s = uSepia[clamp(int(floor(blk + L * (255.0 - blk) + 0.5)) >> 2, 0, 63)];
                rgb = max((floor(s * 255.0 + 0.5) - blk) / (255.0 - blk), 0.0);
            }
            if (uRamp >= 0) rgb = seatRamp(rgb);   // (gunflash: a pack's flash of players 3 / 4)
            oColor = vec4(rgb * uFade, packAlpha(c.a));
            if (uIdMode == 1) oColor = vec4(float(uTieItem & 255) / 255.0, float((uTieItem >> 8) & 255) / 255.0, 0.0, 1.0);
            return;
        }
)"  // (MSVC: the raw string's size limit)
R"(
        if (fromPack && (re.y & 0x2000u) != 0u) {   // modelfit: lighting = native (map y bit 13)
            vec4 x = xlatSample(re, vUV, uFilter == 1, polyLuma);
            if (packCut(x.a)) discard;
            vec3 rgb = x.rgb;
            if (vRainbowPal < -0.5 && uGrey == 0) rgb = markTint(rgb, true);
            if (uM2Gamma == 1) rgb = max((floor(rgb * 255.0 + 0.5) - 64.0) / 191.0, 0.0);
            else if (uM2Gamma == 2) rgb = max((floor(rgb * 255.0 + 0.5) - uM2Black) / (255.0 - uM2Black), 0.0);
            oColor = vec4(rgb * uFade, packAlpha(x.a));
            if (uIdMode == 1) oColor = vec4(float(uTieItem & 255) / 255.0, float((uTieItem >> 8) & 255) / 255.0, 0.0, 1.0);
            return;
        }
        if (fromPack) {
            vec4 c = replSample(re, vUV, uFilter == 1, false);
            if (packCut(c.a)) discard;
            uvec4 er = texelFetch(uReplRef, replPos, 0);
            if (er == re) er = uvec4(0u);   // (P39: a stage without references has the picture map itself bound here: a blood shape was
                                            // divided by its own picture, so HOTD2's pool lost its drawing: one flat green)
            vec3 ref = er.z != 0u ? replSample(er, vUV, uFilter == 1, false).rgb : vec3(0.0);
            const vec3 Y = vec3(0.299, 0.587, 0.114);
            float k = min((dot(oColor.rgb, Y) + 0.02) / (dot(ref, Y) + 0.02), 4.0);
            vec3 rgb = er.z == 0u ? min(c.rgb * (polyLuma / 255.0), vec3(1.0)) :   // (no reference: a custom model's picture, lit)
                       (re.y & 0x8000u) != 0u ? clamp(oColor.rgb + (c.rgb - ref) * k, 0.0, 1.0) : clamp(c.rgb * k, 0.0, 1.0);
            // bloodmask: a blood shape (<id>-c1023.blood.png): the game's own colour of this pixel (the Blood Color, the custom colour or
            // the rainbow: oColor above) times the picture's brightness over the reference's, so the shape follows the options
            bool shown = false;   // (P39: the monitor curve already taken)
            if ((re.y & 0x4000u) != 0u && er.z != 0u) {
                // (bloodFull: against the polygon colour at full light, not the original texel's reference)
                vec3 full = vec3(texelFetch(uXlat, ivec2(63, int(vColor.r)), 0).r, texelFetch(uXlat, ivec2(63, 32 + int(vColor.g)), 0).r,
                                 texelFetch(uXlat, ivec2(63, 64 + int(vColor.b)), 0).r);
                rgb = clamp(oColor.rgb * min((dot(c.rgb, Y) + 0.02) / (dot(bloodFull ? full : ref, Y) + 0.02), 4.0), 0.0, 1.0);
            } else if ((re.y & 0x4000u) != 0u) {
                // fxanim: a custom model's blood shape (material extras.blood = "shape"; its corners on entry 1023): the blood
                // colour at full light (Rainbow Blood: the rainbow) times the picture's brightness, lit as a pack picture
                // (h2body: a pool given its body's colour takes it in every Rainbow Blood setting, as the wounds do)
                vec3 blood = vRainbowPal > 0.5 || ((uRainbow == 1 || uRainbow == 2) && uBodyHue >= 0.0) ? vRainbow : vec3(texelFetch(uXlat, ivec2(63, int(vColor.r)), 0).r,
                                                                 texelFetch(uXlat, ivec2(63, 32 + int(vColor.g)), 0).r,
                                                                 texelFetch(uXlat, ivec2(63, 64 + int(vColor.b)), 0).r);
                // (P39: the monitor curve on the blood's colour, then the picture and the light: after them it drew the picture's darker
                // parts black: HOTD2's pool had a black rim)
                shown = uGreyRepl == 0;
                if (shown && uM2Gamma == 1) blood = max((floor(blood * 255.0 + 0.5) - 64.0) / 191.0, 0.0);
                else if (shown && uM2Gamma == 2) blood = max((floor(blood * 255.0 + 0.5) - uM2Black) / (255.0 - uM2Black), 0.0);
                rgb = clamp(blood * dot(c.rgb, Y) * (polyLuma / 255.0), 0.0, 1.0);
            }
            if (uGreyRepl == 1) rgb = greyLook(rgb);
            else if (vRainbowPal < -0.5) rgb = markTint(rgb, true);
            if (uM2Gamma == 1 && !shown) rgb = max((floor(rgb * 255.0 + 0.5) - 64.0) / 191.0, 0.0);
            else if (uM2Gamma == 2 && !shown) rgb = max((floor(rgb * 255.0 + 0.5) - uM2Black) / (255.0 - uM2Black), 0.0);
            if (uRamp >= 0) rgb = seatRamp(rgb);   // (gunflash: a pack's flash of players 3 / 4)
            oColor = vec4(rgb * uFade, packAlpha(c.a));
            if (uIdMode == 1) oColor = vec4(float(uTieItem & 255) / 255.0, float((uTieItem >> 8) & 255) / 255.0, 0.0, 1.0);
            return;
        }
        // the game's grey look (palette_grey_build 0x1A400) rewrites the colour table itself: entry (base, luma) of
        // channel c = sepia[(curve_r + curve_g + curve_b)(base, luma) / 3 / 4][c], uploaded to 0x1810000 like the curves
        // (color_table_upload_all, 0x80 bytes a base row). Each channel keeps its own base value (not the grey of the
        // final colour), and MAME's output curve still follows: the sepia ramp's dark end (~64) is black on screen
        if (uGrey == 1) {
            ivec3 base = ivec3(vColor.rgb);
            vec3 sep = oColor.rgb;   // (angle: GLSL ES indexes a fragment output by constants only)
            for (int c = 0; c < 3; ++c) {
                int s = 0;
                for (int k = 0; k < 3; ++k) s += int(floor(texelFetch(uXlat, ivec2(b, k * 32 + base[c]), 0).r * 255.0 + 0.5));
                sep[c] = uSepia[clamp((s / 3) >> 2, 0, 63)][c];
            }
            oColor.rgb = sep;
        }
        if (uM2Gamma == 1) oColor.rgb = max((floor(oColor.rgb * 255.0 + 0.5) - 64.0) / 191.0, 0.0);
        else if (uM2Gamma == 2) oColor.rgb = max((floor(oColor.rgb * 255.0 + 0.5) - uM2Black) / (255.0 - uM2Black), 0.0);
        // cosmods: Rainbow Blood's creature wounds, on the colour as shown (after the monitor curve: before it the reds
        // are paler, (140, 40, 30) on screen is (168, 94, 86) here)
        // (rainbow2: only a fallback now, for the pixels the blood rows did not colour in all three channels)
        if (uRainbow != 0 && uBodyHue >= 0.0 && uBodyHue < 4.0 && uGrey == 0 && bloodRows < 3) oColor.rgb = woundTint(oColor.rgb);
        if (vRainbowPal < -0.5 && uGrey == 0) oColor.rgb = markTint(oColor.rgb, false);   // (the game's own mark polygon)
        if (uCharMode != 0) oColor.rgb = charRecolor(oColor.rgb);   // (charmaker)
        oColor.rgb *= uFade;   // draw_fade_begin scales the geometrizer's colour table (no blending on the Model 2)
    } else {
        // PC (THOTD.EXE 0x577870 / 0x577CA0): no lighting; textured polygons have diffuse white, untextured ones a flat
        // palette color; single-sided polygons are culled (0x578F60), bit 23 polygons are drawn at alpha 0x7F
        if (uCull == 1 && (vFL.x & DOUBLESIDED) == 0u && float(uPcCullSign) * dot(vNrm, vWorld - uCamPos) < 0.0) discard;
        // the PC's far distance: 4000 (draw context +0x14 / viewport +0x44, read from the running game); THOTD.EXE drops
        // whole polygons by their sort key and objects by their bounding sphere, here per pixel (backgrounds excepted)
        if (uClampUV == 0 && 1.0 / gl_FragCoord.w > 4000.0) discard;
        vec4 c;
        uvec4 re = replEntry();
        bool fromPack = re.z != 0u;
        if (fromPack) {   // a pack picture (assets/mods.h) for this page
            c = replSample(re, vUV, uPcFilter == 1, uClampUV == 1);
            if (packCut(c.a)) discard;
            if (uModTint.x >= 0.0) {   // bossopt: HOTD2's afterimage (as the arcade's, above)
                oColor = vec4(c.rgb * uModTint, packAlpha(c.a));
                return;
            }
            // bloodmask: the page's blood mask picture (p<page>.blood.png, the reference slot): its white texels take the Blood Color
            // (or the rainbow) times the picture's brightness, as the original blood texels do
            if ((re.y & 0x4000u) != 0u) {
                uvec4 em = texelFetch(uReplRef, replPos, 0);
                if (em.z != 0u && em != re) {   // (h2body: a stage without masks has the picture map itself bound here: a blood shape
                                                // took its own picture for its mask and was drawn half grey)
                    vec4 m = replSample(em, vUV, uPcFilter == 1, uClampUV == 1);
                    vec3 tint = uMarkColor.w > 1.5 ? uMarkColor.rgb : (uRainbow == 1 || uRainbow == 2) ? vRainbow : uPcBloodTint;
                    c.rgb = mix(c.rgb, tint * max(c.r, max(c.g, c.b)), clamp(dot(m.rgb, vec3(0.299, 0.587, 0.114)) * m.a, 0.0, 1.0));
                } else {   // fxanim: a custom model's blood shape (extras.blood = "shape"): the Blood Color times its brightness
                    c.rgb = (uMarkColor.w > 1.5 ? uMarkColor.rgb : (uRainbow == 1 || uRainbow == 2) ? vRainbow : uPcBloodTint) * dot(c.rgb, vec3(0.299, 0.587, 0.114));
                }
            }
            if ((re.y & 0x0800u) != 0u) c.rgb = woundBlood(c.rgb);   // (h2look: painted blood in the blood colour)
            if (vRainbowPal < -0.5 && uGreyRepl == 0) c.rgb = markTint(c.rgb, true);
        } else if ((vFL.x & TEXTURED) != 0u) {
            // the sky (backgrounds): no wrap into the page's other side at face edges (the seams), base level only
            if (uClampUV == 1) c = textureLod(uLayers, vec3(clamp(vUV, vec2(0.5), vec2(vRect.zw) - 0.5) / vec2(vRect.zw), float(vFL.y)), 0.0);
            else c = texture(uLayers, vec3(vUV / vec2(vRect.zw), float(vFL.y)));
            if (c.a < 0.5) discard;
            // cosmods: Rainbow Blood's marked blood texels (alpha 250: white-tinted at the load), times the rainbow colour
            if (uRainbow != 0 && uRainbow != 3 && c.a > 0.95 && c.a < 0.999) c.rgb = mix(c.rgb, c.rgb * vRainbow, clamp((1.0 - c.a) * 51.0, 0.0, 1.0));
            // v1.3.1 (the Magician Afterimages mod with PC models): the texel's brightness in the mod's colour
            if (uPcTint != 0)
                c.rgb = vec3(float(uPcTint & 31), float((uPcTint >> 5) & 31), float((uPcTint >> 10) & 31)) / 31.0 * max(c.r, max(c.g, c.b));
        } else {
            c = vec4(vColor) / 255.0;
        }
        // the fade: GitHub #103 (2, translucent barrels): THOTD.EXE ignores the game's fade level (its draw_fade_begin is a
        // bare ret), so uFade here is ReWrithe's own fades only (the view's DrawModel::ownFade: Horde copies, ragdolls),
        // darkening as before; alpha stays 1 (or 0x7F for bit 23)
        if (uGrey == 1 || (fromPack && uGreyRepl == 1)) c.rgb = greyLook(c.rgb);   // UNVERIFIED (teaser): the PC's own grey look not traced
        if (uCharMode != 0) c.rgb = fromPack ? charPackAt(c.rgb, re) : charRecolor(c.rgb);   // (charmaker)
        oColor = vec4(c.rgb * uFade, (vFL.x & HALFALPHA) != 0u ? 127.0 / 255.0 : fromPack ? packAlpha(c.a) : 1.0);   // (srclook: a BLEND fringe)
    }
    if (uScene == 1) {   // recap: the scene's light (from the polygon's normal, either side), then its linear fog by view depth
        vec3 L = uSceneSel == 1 ? uSceneLight2 : uSceneLight;
        // smooth: a pack polygon with corner normals (kSmoothNormal: a skinned rig's) takes this pixel's
        vec3 sn = (vFL.x & SMOOTHNORMAL) != 0u && dot(vNrmS, vNrmS) > 1e-12 && replEntry().z != 0u ? vNrmS : vNrm;
        float d = uSceneSel == 2 ? 0.5 : dot(sn, sn) < 0.01 ? 1.0 : abs(dot(normalize(sn), L));   // (a dome: evenly, no facets: the mean of |n . l| over a dome)
        oColor.rgb = clamp(oColor.rgb * (uSceneSel == 1 ? uSceneAmb2 + uSceneDiff2 * d : uSceneAmb + uSceneDiff * d), 0.0, 1.0);
        if (uSceneFog == 1 && uClampUV == 0 && uSceneSel != 2) {   // (the backdrops and the domes (2): no fog; fogged domes measured far redder than the trailer)
            float z = dot(vWorld - uCamPos, uCamFwd);
            float k = clamp((uSceneFogRange.y - z) / max(uSceneFogRange.y - uSceneFogRange.x, 1e-3), 0.0, 1.0);
            oColor.rgb = mix(uSceneFogColor, oColor.rgb, k);
        }
    }
    if (uRamp >= 0) oColor.rgb = seatRamp(oColor.rgb);
    if (uIdMode == 1)   // Renderer::debugIds: the draw item's index
        oColor = vec4(float(uTieItem & 255) / 255.0, float((uTieItem >> 8) & 255) / 255.0, 0.0, 1.0);
    if (uIdMode == 3) {   // its sort key z x 64 (24 bits)
        int k = int(clamp(vSortKz * 64.0, 0.0, 16777215.0));
        oColor = vec4(float(k & 255) / 255.0, float((k >> 8) & 255) / 255.0, float((k >> 16) & 255) / 255.0, 1.0);
    }
    if (uIdMode == 2)   // the triangle (stage buffer order) and its sort mode
        oColor = vec4(float(vSortDbg.x & 255) / 255.0, float((vSortDbg.x >> 8) & 255) / 255.0, float(((vSortDbg.x >> 16) & 63) | (vSortDbg.y << 6)) / 255.0, 1.0);
}
)";

// a linked program as the driver's own bytes (GL_ARB_get_program_binary, OpenGL 4.1): the next view's program is made from
// them in a few ms (asking the driver to compile it again, from its own cache, took up to 0.2 s of a menu's frame). A program of its
// own each time, its uniforms at their defaults. For this run and this context's driver only; nothing where it is missing
struct Binary {
    gl::GLenum format = 0;
    std::vector<uint8_t> bytes;
};
Binary gBandBinary, gMainBinary;
constexpr gl::GLenum kBinaryLength = 0x8741, kBinaryRetrievable = 0x8257;
using PfnGetBinary = void(HOTD_APIENTRY*)(gl::GLuint, gl::GLsizei, gl::GLsizei*, gl::GLenum*, void*);
using PfnBinary = void(HOTD_APIENTRY*)(gl::GLuint, gl::GLenum, const void*, gl::GLsizei);
using PfnParameteri = void(HOTD_APIENTRY*)(gl::GLuint, gl::GLenum, gl::GLint);
template <class F>
F binaryProc(const char* name)
{
    if (gl::isES() || std::getenv("HOTD_NO_PROGRAM_BINARY") || !SDL_GL_ExtensionSupported("GL_ARB_get_program_binary")) return nullptr;
    return reinterpret_cast<F>(SDL_GL_GetProcAddress(name));
}

void keepBinary(gl::GLuint program, Binary& to)
{
    static const auto get = binaryProc<PfnGetBinary>("glGetProgramBinary");
    if (!get || !to.bytes.empty()) return;
    gl::GLint size = 0;
    gl::GetProgramiv(program, kBinaryLength, &size);
    if (size <= 0) return;
    std::vector<uint8_t> b(static_cast<size_t>(size));
    gl::GLsizei n = 0;
    get(program, size, &n, &to.format, b.data());
    if (n > 0) b.resize(size_t(n)), to.bytes = std::move(b);
}

gl::GLuint fromBinary(Binary& from)
{
    static const auto put = binaryProc<PfnBinary>("glProgramBinary");
    if (!put || from.bytes.empty()) return 0;
    const gl::GLuint p = gl::CreateProgram();
    put(p, from.format, from.bytes.data(), gl::GLsizei(from.bytes.size()));
    gl::GLint ok = 0;
    gl::GetProgramiv(p, gl::LINK_STATUS, &ok);
    if (ok) return p;
    gl::DeleteProgram(p);
    from = Binary{};   // (the driver takes it no more: compiled again)
    return 0;
}

// a program handed to the driver whole (compiled and linked, nothing asked): a driver with several compiler threads works
// on all of them at once; built() asks, and waits for it. The first start of a PC compiles both programs (11 s one after
// the other on an RTX 5080; the driver keeps them after that)
struct Building {
    gl::GLuint program = 0, vs = 0, fs = 0;
};

Building submit(const std::string& vsSrc, const std::string& fsSrc)
{
    Building b;
    auto shader = [](gl::GLenum type, const std::string& src) {
        const gl::GLuint s = gl::CreateShader(type);
        const char* p = src.c_str();
        gl::ShaderSource(s, 1, &p, nullptr);
        gl::CompileShader(s);
        return s;
    };
    b.vs = shader(gl::VERTEX_SHADER, vsSrc);
    b.fs = shader(gl::FRAGMENT_SHADER, fsSrc);
    b.program = gl::CreateProgram();
    gl::AttachShader(b.program, b.vs);
    gl::AttachShader(b.program, b.fs);
    static const auto parameter = binaryProc<PfnParameteri>("glProgramParameteri");
    if (parameter) parameter(b.program, kBinaryRetrievable, 1);
    gl::LinkProgram(b.program);
    return b;
}

// the finished program (b's shaders freed); 0 and err: it failed
gl::GLuint built(const Building& b, std::string& err)
{
    std::string why;
    for (const gl::GLuint s : {b.vs, b.fs}) {
        gl::shaderLog(s, "renderer");
        gl::GLint ok = 0;
        gl::GetShaderiv(s, gl::COMPILE_STATUS, &ok);
        if (ok || !why.empty()) continue;
        char log[4096];
        gl::GetShaderInfoLog(s, sizeof log, nullptr, log);
        why = std::string("shader compile failed: ") + log;
    }
    if (why.empty()) {
        gl::programLog(b.program, "renderer");
        gl::GLint ok = 0;
        gl::GetProgramiv(b.program, gl::LINK_STATUS, &ok);
        if (!ok) {
            char log[4096];
            gl::GetProgramInfoLog(b.program, sizeof log, nullptr, log);
            why = std::string("shader link failed: ") + log;
        }
    }
    gl::DeleteShader(b.vs);
    gl::DeleteShader(b.fs);
    if (why.empty()) return b.program;
    gl::DeleteProgram(b.program);
    err = why;
    return 0;
}

struct Programs {
    Building band, main;
};


void multiply(const float a[16], const float b[16], float out[16])   // column-major: out = a * b
{
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[k * 4 + r] * b[c * 4 + k];
            out[c * 4 + r] = s;
        }
}

} // namespace

// Polygons seen through a translucent texture's holes (user play-test 2026-10-16: Sophie's eyes, sofatama02a 0x60F):
// an untextured iris quad lies 0.013 units IN FRONT of the eye texture (whose iris texels are shade 15, transparent)
// and tilted ~11 degrees to it. The Model 2 sorts polygons and draws the eye texture over the quad, so the green shows
// only through the holes; our depth buffer let the quad cover the eye (a green blob that came and went as the head
// turned). An untextured triangle whose centroid lies within 0.05 of a translucent textured triangle of the same mesh
// (normals within ~25 degrees, the centroid inside it) is flattened onto that triangle's plane and moved to the front
// of the mesh, so markCoplanarLayers puts the texture one layer above it.
static int flattenUnderTranslucent(Mesh& me)
{
    auto plane = [&](size_t i, float n[3], float& d) {
        const float* a = me.vertices[i].pos;
        const float* b = me.vertices[i + 1].pos;
        const float* c = me.vertices[i + 2].pos;
        const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        n[0] = e1[1] * e2[2] - e1[2] * e2[1];
        n[1] = e1[2] * e2[0] - e1[0] * e2[2];
        n[2] = e1[0] * e2[1] - e1[1] * e2[0];
        const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l <= 1e-6f) return false;
        for (int k = 0; k < 3; ++k) n[k] /= l;
        d = n[0] * a[0] + n[1] * a[1] + n[2] * a[2];
        return true;
    };
    auto inside = [&](size_t i, const float n[3], const float q[3]) {
        for (int k = 0; k < 3; ++k) {
            const float* a = me.vertices[i + size_t(k)].pos;
            const float* b = me.vertices[i + size_t((k + 1) % 3)].pos;
            const float e[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, w[3] = {q[0] - a[0], q[1] - a[1], q[2] - a[2]};
            const float c[3] = {e[1] * w[2] - e[2] * w[1], e[2] * w[0] - e[0] * w[2], e[0] * w[1] - e[1] * w[0]};
            if (c[0] * n[0] + c[1] * n[1] + c[2] * n[2] <= 0.0f) return false;
        }
        return true;
    };
    std::vector<size_t> covers;
    for (size_t i = 0; i + 2 < me.vertices.size(); i += 3)
        if ((me.vertices[i].flags & (kTextured | kTranslucent)) == (kTextured | kTranslucent)) covers.push_back(i);
    if (covers.empty()) return 0;
    std::vector<Vertex> under, rest;
    int n = 0;
    for (size_t i = 0; i + 2 < me.vertices.size(); i += 3) {
        bool moved = false;
        float tn[3], td;
        if (!(me.vertices[i].flags & kTextured) && plane(i, tn, td)) {
            float cen[3];
            for (int c = 0; c < 3; ++c) cen[c] = (me.vertices[i].pos[c] + me.vertices[i + 1].pos[c] + me.vertices[i + 2].pos[c]) / 3;
            for (size_t j : covers) {
                float un[3], ud;
                if (!plane(j, un, ud) || un[0] * tn[0] + un[1] * tn[1] + un[2] * tn[2] < 0.9f) continue;
                if (std::abs(un[0] * cen[0] + un[1] * cen[1] + un[2] * cen[2] - ud) > 0.05f || !inside(j, un, cen)) continue;
                for (int k = 0; k < 3; ++k) {
                    Vertex v = me.vertices[i + size_t(k)];
                    const float s = un[0] * v.pos[0] + un[1] * v.pos[1] + un[2] * v.pos[2] - ud;
                    for (int c = 0; c < 3; ++c) v.pos[c] -= s * un[c];
                    under.push_back(v);
                }
                moved = true;
                ++n;
                break;
            }
        }
        if (!moved)
            rest.insert(rest.end(), me.vertices.begin() + std::ptrdiff_t(i), me.vertices.begin() + std::ptrdiff_t(i + 3));
    }
    if (n > 0) {
        under.insert(under.end(), rest.begin(), rest.end());
        me.vertices = std::move(under);
    }
    return n;
}

int markCoplanarLayers(Model& model)
{
    // perf: read once (was per model / per triangle: getenv was most of a chapter's layer time); thread-safe
    // (markCoplanarLayersAll runs models on several threads)
    static std::atomic<int> flattened{0};
    static const bool noFlatten = std::getenv("HOTD_NO_FLATTEN") != nullptr, logFlatten = std::getenv("HOTD_LOG_FLATTEN") != nullptr;
    static const char* const coplanarKey = std::getenv("HOTD_COPLANAR_KEY");
    if (!noFlatten)
        for (Mesh& me : model.meshes)
            if (int f = flattenUnderTranslucent(me)) {
                flattened += f;
                if (logFlatten)
                    std::fprintf(stderr, "flatten: %s (%#x): %d triangles under a translucent texture (total %d)\n",
                                 model.name.c_str(), model.key, f, flattened.load());
            }
    struct Tri { float p[3][3], n[3], d; int layer; };
    auto inside = [](const Tri& t, const float* q) {   // q inside t, projected along t's normal (strictly, small margin)
        for (int k = 0; k < 3; ++k) {
            const float* a = t.p[k];
            const float* b = t.p[(k + 1) % 3];
            const float e[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, w[3] = {q[0] - a[0], q[1] - a[1], q[2] - a[2]};
            const float c[3] = {e[1] * w[2] - e[2] * w[1], e[2] * w[0] - e[0] * w[2], e[0] * w[1] - e[1] * w[0]};
            if (c[0] * t.n[0] + c[1] * t.n[1] + c[2] * t.n[2] <= 1e-4f) return false;
        }
        return true;
    };
    // polish3: overlap by seven sample points of each triangle (the centroid, the corners and the edge midpoints, each
    // pulled 20 % toward the centroid so that triangles sharing an edge never count), not by the centroid alone: the
    // mansion facade's window panes (niwa01_03b / 03c), room_2b / room_2ari's, room_n3a's and room_5b's wall decals and
    // the creatures' _dam chest layers overlap their base without either centroid inside the other, and z-fought
    // (texture flicker as the camera moved, user play-test 2026-10-16; hotd --render with HOTD_ZFIGHT=1 finds them)
    auto overlap = [&](const Tri& a, const Tri& b) {
        auto samples = [&](const Tri& s, const Tri& o) {
            float c[3];
            for (int k = 0; k < 3; ++k) c[k] = (s.p[0][k] + s.p[1][k] + s.p[2][k]) / 3;
            if (inside(o, c)) return true;
            for (int v = 0; v < 3; ++v) {
                float q[3], m[3];
                for (int k = 0; k < 3; ++k) {
                    q[k] = c[k] + (s.p[v][k] - c[k]) * 0.8f;
                    m[k] = c[k] + ((s.p[v][k] + s.p[(v + 1) % 3][k]) * 0.5f - c[k]) * 0.8f;
                }
                if (inside(o, q) || inside(o, m)) return true;
            }
            return false;
        };
        return samples(a, b) || samples(b, a);
    };
    int marked = 0;
    for (Mesh& me : model.meshes) {
        std::vector<Tri> tris;
        tris.reserve(me.vertices.size() / 3);
        // quantized plane -> triangles (perf: hashed by the packed normal key; was a std::map of 4-int keys)
        std::unordered_map<int, std::vector<int>> buckets;
        auto bucketKey = [](int x, int y, int z) { return ((x + 16) << 10) | ((y + 16) << 5) | (z + 16); };
        for (size_t i = 0; i + 2 < me.vertices.size(); i += 3) {
            Tri t{};
            for (int k = 0; k < 3; ++k)
                for (int c = 0; c < 3; ++c) t.p[k][c] = me.vertices[i + size_t(k)].pos[c];
            const float e1[3] = {t.p[1][0] - t.p[0][0], t.p[1][1] - t.p[0][1], t.p[1][2] - t.p[0][2]};
            const float e2[3] = {t.p[2][0] - t.p[0][0], t.p[2][1] - t.p[0][1], t.p[2][2] - t.p[0][2]};
            t.n[0] = e1[1] * e2[2] - e1[2] * e2[1];
            t.n[1] = e1[2] * e2[0] - e1[0] * e2[2];
            t.n[2] = e1[0] * e2[1] - e1[1] * e2[0];
            const float l = std::sqrt(t.n[0] * t.n[0] + t.n[1] * t.n[1] + t.n[2] * t.n[2]);
            const int idx = int(tris.size());
            if (l > 1e-6f) {
                for (float& v : t.n) v /= l;
                t.d = t.n[0] * t.p[0][0] + t.n[1] * t.p[0][1] + t.n[2] * t.p[0][2];
                float cen[3];
                for (int c = 0; c < 3; ++c) cen[c] = (t.p[0][c] + t.p[1][c] + t.p[2][c]) / 3;
                // x 8: normals within the 0.995 test (|n1 - n2| < 0.1) are at most one bucket apart
                const std::array<int, 3> nk = {int(std::lround(t.n[0] * 8)), int(std::lround(t.n[1] * 8)), int(std::lround(t.n[2] * 8))};
                // polish3: no plane-offset key (was round(d x 4), neighbours +-1): d = n . p moves by the tilt times the
                // distance from the model's origin, so a pane tilted 0.005 on the mansion facade (niwa01_03b, 10 units
                // from the origin: d -10.76 against the wall's -10.00, 0.035 apart at its centroid) fell three buckets
                // away and z-fought; the 0.05 plane test below does the real check
                // the neighbouring normal buckets too (polish2): a normal component near a rounding edge put the
                // zombie's eyeball decal (zonbichana_kao 0x781, normal 0.878 -0.469 -0.094) and the face under it (0.917
                // -0.391 -0.081) in buckets two apart at x 16, so the eyeball stayed on the face's layer and the depth test hid most of
                // it behind the black socket ("huge pupils"; MAME snap 0028: a white eyeball)
                for (int bn = 0; bn < 27; ++bn) {
                    const int ox = bn % 3 - 1, oy = bn / 3 % 3 - 1, oz = bn / 9 - 1;
                    auto b = buckets.find(bucketKey(nk[0] + ox, nk[1] + oy, nk[2] + oz));
                    if (b == buckets.end()) continue;
                    for (int j : b->second) {
                        const Tri& u = tris[size_t(j)];
                        if (u.n[0] * t.n[0] + u.n[1] * t.n[1] + u.n[2] * t.n[2] < 0.995f) continue;
                        // within 0.05 either side; up to 0.1 when the later triangle lies in front (along the
                        // outward normal; polish3: niwa01_03b's translucent window panes 0.052 over the facade)
                        const float off = u.n[0] * cen[0] + u.n[1] * cen[1] + u.n[2] * cen[2] - u.d;
                        if (off > 0.1f || off < -0.05f) continue;
                        if (overlap(t, u)) t.layer = std::max(t.layer, std::min(u.layer + 1, 3));
                    }
                }
                buckets[bucketKey(nk[0], nk[1], nk[2])].push_back(idx);
                if (const char* ck = coplanarKey; ck && std::strtoul(ck, nullptr, 16) == model.key)
                    for (int j = 0; j < idx; ++j) {
                        const Tri& u = tris[size_t(j)];
                        const float dot = u.n[0] * t.n[0] + u.n[1] * t.n[1] + u.n[2] * t.n[2];
                        if (std::abs(dot) < 0.98f) continue;
                        const float dist = u.n[0] * cen[0] + u.n[1] * cen[1] + u.n[2] * cen[2] - u.d;
                        if (std::abs(dist) > 2.0f || !overlap(t, u)) continue;
                        std::fprintf(stderr, "coplanar %#x: tri %d over %d: dot %.4f dist %.4f layers %d/%d flags %x/%x n %.3f %.3f %.3f / %.3f %.3f %.3f d %.3f / %.3f\n", model.key, idx, j,
                                     dot, dist, t.layer, u.layer, me.vertices[i].flags, me.vertices[size_t(j) * 3].flags,
                                     t.n[0], t.n[1], t.n[2], u.n[0], u.n[1], u.n[2], t.d, u.d);
                    }
            }
            tris.push_back(t);
            if (t.layer > 0) {
                ++marked;
                for (int k = 0; k < 3; ++k) {
                    uint16_t& f = me.vertices[i + size_t(k)].flags;
                    f = uint16_t((f & ~(3u << kLayerShift)) | (unsigned(t.layer) << kLayerShift));
                }
            }
        }
    }
    return marked;
}

int markCoplanarLayersAll(std::map<uint32_t, Model>& models, bool background)
{
    std::vector<Model*> work;
    work.reserve(models.size());
    for (auto& [key, m] : models) work.push_back(&m);
    std::atomic<size_t> next{0};
    std::atomic<int> marked{0};
    auto run = [&] {
        for (size_t i = next++; i < work.size(); i = next++)
            marked += markCoplanarLayers(*work[i]);
    };
    const unsigned hw = std::clamp(std::thread::hardware_concurrency(), 1u, 8u), n = background ? std::max(1u, hw / 2) : hw;
    std::vector<std::thread> pool;
    for (unsigned t = 1; t < n && work.size() > 64; ++t) pool.emplace_back(run);
    run();
    for (std::thread& t : pool) t.join();
    return marked.load();
}

void Camera::basis(float right[3], float up[3], float fwd[3]) const
{
    fwd[0] = std::sin(yaw) * std::cos(pitch);
    fwd[1] = std::sin(pitch);
    fwd[2] = std::cos(yaw) * std::cos(pitch);
    right[0] = std::cos(yaw);
    right[1] = 0;
    right[2] = -std::sin(yaw);
    // left-handed: right x up = forward, so up = forward x right
    up[0] = fwd[1] * right[2] - fwd[2] * right[1];
    up[1] = fwd[2] * right[0] - fwd[0] * right[2];
    up[2] = fwd[0] * right[1] - fwd[1] * right[0];
}

static bool sortFragDepthOn()
{
    return (!gl::isES() && std::getenv("HOTD_SORT_VERTEX") == nullptr) || std::getenv("HOTD_SORT_EXACT") != nullptr || std::getenv("HOTD_SORT_FRAGDEPTH") != nullptr;
}

// init's two programs, both handed to the driver before either is waited for
static Programs submitPrograms()
{
    gl::parallelCompile();
    Programs p;
    const bool fragDepth = sortFragDepthOn();
    const bool conservativeDepth = !gl::isES() && std::getenv("HOTD_NO_CONSERVATIVE_DEPTH") == nullptr;
    auto start = [&](const char* extra) {
        std::string src[2] = {kVertexShader, kFragmentShader};
        for (std::string& s : src)
            if (fragDepth) s.insert(s.find('\n') + 1, "#define SORT_FRAGDEPTH 1\n");
        if (conservativeDepth && !extra && fragDepth)   // (not the key band program: it writes any depth)
            src[1].insert(src[1].find('\n') + 1, "#define HOTD_CONSERVATIVE_DEPTH 1\n");
        if (extra)
            for (std::string& s : src) s.insert(s.find('\n') + 1, extra);
        return submit(src[0], src[1]);
    };
    // (HOTD_BAND_SHIFT=1, testing: one more uniform in the band program, declared first, so that its other uniforms
    // may get other locations than the main program's, as on the Quest's driver)
    static const bool bandShift = std::getenv("HOTD_BAND_SHIFT") && *std::getenv("HOTD_BAND_SHIFT") == '1';
    p.band = start(bandShift ? "#define KEY_BAND_FRAG 1\n#define BAND_SHIFT_TEST 1\nuniform float uBandShift;\n" : "#define KEY_BAND_FRAG 1\n");
    p.main = start(nullptr);
    return p;
}

std::string Renderer::programsKey()
{
    const std::hash<std::string> h;
    return std::to_string(h(kVertexShader)) + "-" + std::to_string(h(kFragmentShader)) + (sortFragDepthOn() ? "-f" : "-v");
}

bool Renderer::writePrograms(const std::string& file)
{
    const Programs p = submitPrograms();
    std::string err;
    std::ofstream f(file, std::ios::binary);
    for (const Building& b : {p.band, p.main}) {
        const gl::GLuint pr = built(b, err);
        Binary to;
        if (pr) keepBinary(pr, to);
        if (to.bytes.empty()) return false;
        const uint32_t head[2] = {uint32_t(to.format), uint32_t(to.bytes.size())};
        f.write(reinterpret_cast<const char*>(head), sizeof head);
        f.write(reinterpret_cast<const char*>(to.bytes.data()), std::streamsize(to.bytes.size()));
    }
    return bool(f.flush());
}

void Renderer::readPrograms(const std::string& file)
{
    std::ifstream f(file, std::ios::binary);
    Binary in[2];
    for (Binary& b : in) {
        uint32_t head[2] = {};
        if (!f.read(reinterpret_cast<char*>(head), sizeof head) || head[1] == 0 || head[1] > (64u << 20)) return;
        b.format = head[0], b.bytes.resize(head[1]);
        if (!f.read(reinterpret_cast<char*>(b.bytes.data()), std::streamsize(head[1]))) return;
    }
    if (gBandBinary.bytes.empty()) gBandBinary = std::move(in[0]);
    if (gMainBinary.bytes.empty()) gMainBinary = std::move(in[1]);
}

bool Renderer::init(std::string& err)
{
    // zfight (#66 / #129, 2026-12-17): Arcade Sort's depth is written per pixel (gl_FragDepth, the key bit for bit: the
    // depthcmp path) by default. The earlyz path (keys from the vertex depth, HOTD_SORT_VERTEX=1, for comparisons) left
    // ties between polygons of one key to the GPU's rounding of z * w / w: with a 24-bit fixed depth buffer the rounding
    // hid it, with a 32-bit float one (AMD, some NVIDIA drivers) the Hangedman's windows and every other coplanar
    // polygon flickered. Where the driver has GL_ARB_conservative_depth the shader promises depth_greater (the
    // rasterised depth is a few keys nearer), so the GPU's early depth test stays on for most pixels.
    // HOTD_SORT_FRAGDEPTH / HOTD_SORT_EXACT (the key unrounded) still select it
    // (ANGLE / Direct3D 11 keeps the vertex path: its depth buffer is a true 24-bit one, and ES 3.0 has no depth_greater)
    sortFragDepth_ = sortFragDepthOn();
    // depthfix: Depth Buffer's key band per pixel (KEY_BAND_FRAG: gl_FragDepth, so its own program: the other modes
    // keep the early depth test). The draw sends the uniforms by the main program's locations (the members below)
    shaderwarm::wait();   // (a first start: the ones being compiled already; the driver then has them)
    const gl::GLuint again[2] = {fromBinary(gBandBinary), fromBinary(gMainBinary)};
    const Programs made = again[0] && again[1] ? Programs{} : submitPrograms();
    auto link = [&](const Building& from, gl::GLuint ready, Binary& keep, std::string& e) -> gl::GLuint {
        const gl::GLuint pr = !from.program ? ready : built(from, e);
        if (from.program && ready) gl::DeleteProgram(ready);
        if (pr && from.program) keepBinary(pr, keep);
        if (!pr) return 0;
        gl::UseProgram(pr);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uLayers"), 0);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uLuma"), 1);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uXlat"), 2);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uPalAnim"), 3);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uSetPal"), 4);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uReplMap"), 5);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uRepl"), 6);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uReplRef"), 7);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uSortKeys"), 8);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uStrands"), 10);
        gl::Uniform1i(gl::GetUniformLocation(pr, "uCover"), 9);   // (render5: the zone's coverage)
        return pr;
    };
    std::string bandErr;
    programBand_ = link(made.band, again[0], gBandBinary, bandErr);
    if (!programBand_)
        SDL_Log("renderer: key band program: %s (per vertex instead)", bandErr.c_str());
    program_ = link(made.main, again[1], gMainBinary, err);
    if (!program_) return false;
    gl::GenTextures(1, &palAnim_);
    setPaletteAnimation(nullptr);
    makeSpareTextures();
    // the uniforms the draw sends, by name (each member: its location in program_)
    const std::pair<const char*, gl::GLint*> uniforms[] = {
        {"uSort", &uSort_}, {"uHybrid", &uHybrid_}, {"uKeyless", &uKeyless_}, {"uPcKeys", &uPcKeys_}, {"uProj", &uProj_},
        {"uBiasScale", &uBiasScale_}, {"uSortItem", &uSortItem_}, {"uPrepass", &uPrepass_}, {"uHasRepl", &uHasRepl_},
        {"uPcFilter", &uPcFilter_}, {"uGreyRepl", &uGreyRepl_}, {"uViewProj", &uViewProj_}, {"uOffset", &uOffset_},
        {"uRot", &uRot_}, {"uUVScroll", &uUVScroll_}, {"uShading", &uShading_}, {"uLighting", &uLighting_},
        {"uLightDir", &uLightDir_}, {"uAmbient", &uAmbient_}, {"uFilter", &uFilter_}, {"uTransp", &uTransp_},
        {"uCamPos", &uCamPos_}, {"uM2Known", &uM2Known_}, {"uM2Gamma", &uM2Gamma_}, {"uM2Black", &uM2Black_}, {"uSrcLight", &uSrcLight_},
        {"uCull", &uCull_}, {"uMip", &uMip_}, {"uPcCullSign", &uPcCullSign_}, {"uClampUV", &uClampUV_},
        {"uDepthBias", &uDepthBias_}, {"uFloorY", &uFloorY_}, {"uFloorPull", &uFloorPull_}, {"uPush", &uPush_}, {"uKeyPush", &uKeyPush_},
        {"uAdd", &uAdd_}, {"uHardFringe", &uHardFringe_}, {"uFade", &uFade_}, {"uDissolve", &uDissolve_}, {"uAlpha", &uAlpha_}, {"uFrontOnly", &uFrontOnly_}, {"uOwnLight", &uOwnLight_}, {"uClipY", &uClipY_}, {"uSideOnly", &uSideOnly_}, {"uSideClip", &uSideClip_}, {"uGameVP", &uGameVP_}, {"uFlat", &uFlat_},
        {"uTie", &uTie_}, {"uTieItem", &uTieItem_}, {"uIdMode", &uIdMode_}, {"uGrey", &uGrey_},
        {"uRainbow", &uRainbow_}, {"uRainbowPhase", &uRainbowPhase_}, {"uBloodRgb", &uBloodRgb_},   // (cosmods)
        {"uRainbowTable", &uRainbowTable_}, {"uRainbowGame", &uRainbowGame_}, {"uRainbowSync", &uRainbowSync_},
        {"uBloodRows", &uBloodRows_}, {"uSepia", &uSepia_}, {"uM2Light", &uM2Light_}, {"uM2Diffuse", &uM2Diffuse_},
        {"uM2Ambient", &uM2Ambient_}, {"uM2SpecScale", &uM2SpecScale_}, {"uM2SpecCtl", &uM2SpecCtl_},
        {"uCamFwd", &uCamFwd_}, {"uSideCover", &uSideCover_}, {"uCover", &uCover_},
        {"uPcBloodTint", &uPcBloodTint_}, {"uPalOver", &uPalOver_}, {"uBloodOver", &uBloodOver_}, {"uPcTint", &uPcTint_}, {"uModTint", &uModTint_}, {"uRamp", &uRamp_}, {"uRampStops", &uRampStops_},   // (v1.3.1, 4P)
        {"uMarkColor", &uMarkColor_}, {"uMarkEntry", &uMarkEntry_}, {"uBodyHue", &uBodyHue_}, {"uCharMode", &uCharMode_}, {"uCharSkin", &uCharSkin_}, {"uCharOther", &uCharOther_}, {"uCharRef", &uCharRef_}, {"uCharThird", &uCharThird_}, {"uHair", &uHair_},
        {"uScene", &uScene_}, {"uSceneSel", &uSceneSel_}, {"uSceneAmb2", &uSceneAmb2_}, {"uSceneDiff2", &uSceneDiff2_}, {"uSceneLight2", &uSceneLight2_}, {"uSceneAmb", &uSceneAmb_}, {"uSceneDiff", &uSceneDiff_}, {"uSceneLight", &uSceneLight_}, {"uSceneFog", &uSceneFog_},
        {"uSceneFogColor", &uSceneFogColor_}, {"uSceneFogRange", &uSceneFogRange_}};   // (recap)   // (charmaker)   // (cosmods: Rainbow Blood's creature colour)
    for (const auto& [name, loc] : uniforms)
        *loc = gl::GetUniformLocation(program_, name);
    // sinkfix (user 2026-11-10 on the Quest 3: "in vr the first researcher is sinking to the pavement"): the locations
    // are the driver's choice. Before, any uniform at another place in the band program (even a sampler, which link()
    // sets in each program anyway) dropped that program (the band per vertex: the opening's feet in the kerb, as
    // before vrnull; reproduced with HOTD_BAND_SHIFT: "uniform uPalAnim at another place (per vertex instead)"),
    // which a native driver (the Quest's Adreno) may do while desktop OpenGL and ANGLE give both programs the same
    // places. Now the draw swaps in the band program's own locations while that program is in use
    bandLocs_.clear();
    if (programBand_) {
        for (const auto& [name, loc] : uniforms)
            if (const gl::GLint b = gl::GetUniformLocation(programBand_, name); b != *loc) bandLocs_.push_back({loc, b});
        if (!bandLocs_.empty())
            SDL_Log("renderer: key band program: %zu uniform(s) at other places than the main program's (remapped)",
                    bandLocs_.size());
    }
    gl::UseProgram(program_);
    gl::GenTextures(1, &coverTex_);   // render5: resized by draw when it is used; 1 x 1 until then (a complete texture)
    gl::BindTexture(gl::TEXTURE_2D, coverTex_);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, 1, 1, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
    gl::BindTexture(gl::TEXTURE_2D, 0);
    coverW_ = coverH_ = 1;
    return true;
}

static int gDrawDepth = kDepthBuffer;
// faceatt's human heads in GpuStage::modelDepth: a buffer item, but under Arcade Sort one key a polygon as they were tuned
// (uKeyless 1); a mod's buffer items (kDepthBuffer) are per pixel there (uKeyless 2, srclook)
constexpr int kHeadsKeyless = 2;
void setDrawDepth(int mode) { gDrawDepth = mode == kArcadeSort ? kArcadeSort : kDepthBuffer; }
int drawDepth() { return gDrawDepth; }
static bool gPrepass = false;   // (the game sets it by the graphics: main.cpp depthPrepassAuto)
void setDepthPrepass(bool on) { gPrepass = on; }
bool depthPrepass()
{
    static const char* env = std::getenv("HOTD_PREPASS");
    return env ? env[0] == '1' : gPrepass;
}

void Renderer::shutdown()
{
    while (!stages_.empty()) release(*stages_.begin()->first);
    if (palAnim_) gl::DeleteTextures(1, &palAnim_);
    palAnim_ = 0;
    strandsOf_ = false;
    for (gl::GLuint* t : {&spareUint_, &spareFloat_, &spareArray_, &strands_})
        if (*t) { gl::DeleteTextures(1, t); *t = 0; }
}

void Renderer::setPaletteAnimation(const uint16_t* entries)
{
    static const uint16_t none[1024] = {};
    gl::ActiveTexture(gl::TEXTURE0 + 3);
    gl::BindTexture(gl::TEXTURE_2D, palAnim_);
    gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::R16UI, 1024, 1, 0, gl::RED_INTEGER, gl::UNSIGNED_SHORT, entries ? entries : none);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
    gl::ActiveTexture(gl::TEXTURE0);
}

// compat (2026-10-29): NVIDIA's debug output: "texture object (0) bound to texture image unit 5 / 6 / 7 does not have a
// defined base level" every frame without a texture pack (uReplMap / uRepl / uReplRef: read only with uHasRepl, but
// the samplers are live). An empty or incomplete unit under an integer sampler is undefined in OpenGL 3.3; these
// complete 1x1 textures (zero, NEAREST: integer textures are incomplete with LINEAR) take the empty units
void Renderer::makeSpareTextures()
{
    static const uint16_t zero4[4] = {};
    static const uint8_t zero8[4] = {};
    auto make = [](gl::GLuint& t, gl::GLenum target) {
        gl::GenTextures(1, &t);
        gl::BindTexture(target, t);
        gl::TexParameteri(target, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
        gl::TexParameteri(target, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
    };
    gl::ActiveTexture(gl::TEXTURE0);
    gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
    make(spareUint_, gl::TEXTURE_2D);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA16UI, 1, 1, 0, gl::RGBA_INTEGER, gl::UNSIGNED_SHORT, zero4);
    make(spareFloat_, gl::TEXTURE_2D);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, 1, 1, 0, gl::RGBA, gl::UNSIGNED_BYTE, zero8);
    make(spareArray_, gl::TEXTURE_2D_ARRAY);
    gl::TexImage3D(gl::TEXTURE_2D_ARRAY, 0, gl::RGBA8, 1, 1, 1, 0, gl::RGBA, gl::UNSIGNED_BYTE, zero8);
    gl::BindTexture(gl::TEXTURE_2D_ARRAY, 0);
    gl::BindTexture(gl::TEXTURE_2D, 0);
}

// hairstrands: the picture of combed hair on the arcade's first sheet, once: brightness about its middle, in a mirrored tile
void Renderer::strandsFrom(const TextureSet& ts)
{
    constexpr int kX = 192, kY = 650, kW = 64, kH = 22;   // (its rows without a clear texel)
    if (strandsOf_ || ts.shading != Shading::Model2Indexed || ts.layers.empty() || ts.width < kX + kW || ts.height < kY + kH) return;
    const std::vector<uint8_t> tile = hairStrands(ts.layers[0], ts.width, kX, kY, kW, kH);
    if (tile.empty()) return;
    gl::GenTextures(1, &strands_);
    gl::BindTexture(gl::TEXTURE_2D, strands_);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::R8, kW, kH, 0, gl::RED, gl::UNSIGNED_BYTE, tile.data());
    gl::GenerateMipmap(gl::TEXTURE_2D);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::LINEAR_MIPMAP_LINEAR);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::MIRRORED_REPEAT);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::MIRRORED_REPEAT);
    strandsOf_ = true;
}

void Renderer::upload(const StageData& stage) { uploadWith(stage, nullptr); }
void Renderer::upload(const StageData& stage, const StageReplacements& own) { uploadWith(stage, &own); }

static constexpr int kPatchRoom = 72000;   // P41: corners of laid models in one draw (about 6 pools on rough ground with their bubbles)

void Renderer::uploadWith(const StageData& stage, const StageReplacements* own)
{
    if (stages_.count(&stage)) return;
    GpuStage g;
    // texture packs (assets/mods.h): the pictures for this stage, while it still has its texels (recap: own, a scene's)
    StageReplacements built;
    const StageReplacements& repl = own ? *own : built;
    if (own) {
    } else if (!texturePacks().empty() && !std::getenv("HOTD_NO_MODS")) {
        const uint64_t b0 = SDL_GetTicksNS();
        built = texturePacks().build(stage);
        if (std::getenv("HOTD_RIG_LOAD_TIMING")) SDL_Log("renderer: the mods' build %.0f ms", double(SDL_GetTicksNS() - b0) / 1e6);
    }
    g.replVirtual = repl.virtualKeys;
    g.modelDepth = repl.modelDepth;
    g.sourceLight = repl.sourceLight;
    // faceatt (2026-10-29, user: "clean face"): the human heads draw per pixel (keyless) even under Arcade Sort. Their
    // hair polygons' sort keys put a black hair piece over the face as the head turns (the attract's fleeing researcher
    // onnatama_o00a, over her left brow: the arcade shows it too, only at the 4:3 edge). A mod's own depth= wins.
    // HOTD_HEAD_DEPTH=sort keeps the arcade's keys (comparisons)
    static const bool headsKeyed = [] { const char* e = std::getenv("HOTD_HEAD_DEPTH"); return e && std::string(e) == "sort"; }();
    if (stage.source == Source::Arcade && !headsKeyed)
        for (const auto& [key, model] : stage.models)
            for (const char* p : {"onnatama"})
                if (model.name.rfind(p, 0) == 0) { g.modelDepth.emplace(key, kHeadsKeyless); break; }
    // perf (2026-10-16): the meshes go straight into the buffer (was a CPU copy of every vertex first)
    size_t total = 0;
    // a pack model's ranges at `at`: its solid triangles, its BLEND fringe copies (srclook: with the blended polygons, no
    // depth writes) and its additive copies (rigfix: drawn added). bfAt / afAt: where they start (size: none)
    auto customRanges = [](std::vector<Range>& ranges, size_t at, size_t size, size_t bfAt, size_t afAt, int set) {
        const size_t solid = bfAt < size ? bfAt : size;
        ranges.push_back({int(at), int(solid), set, -1, false});
        const size_t addAt = afAt >= solid && afAt < size ? afAt : size;
        if (solid < addAt) ranges.push_back({int(at + solid), int(addAt - solid), set, -1, true});
        if (addAt < size) ranges.push_back({int(at + addAt), int(size - addAt), set, -1, true, true});
    };
    size_t slotSum = 0, slotMost = 0;   // rigswap: the rigs' other slots
    for (const auto& [key, model] : stage.models) {
        std::vector<Range>& ranges = g.models[key];
        if (const std::vector<Vertex>* cm = repl.custom(key)) {   // a pack's custom model (assets/mods.h)
            const int set = stage.source == Source::PC ? 0 : -1;
            const auto bf = repl.blendFrom.find(key);
            const auto af = repl.addFrom.find(key);
            const size_t n = cm->size();
            const bool slot = repl.sameAs.count(key) != 0;   // (its place: when it is sent, SlotRoom)
            customRanges(ranges, slot ? 0 : total, n, bf != repl.blendFrom.end() ? bf->second : n, af != repl.addFrom.end() ? af->second : n, set);
            if (slot) g.slotKeys.insert(key), slotSum += n, slotMost = std::max(slotMost, n);
            else total += n;
            g.replModels.insert(key);
            if (repl.afterimageHotd2.count(key)) g.afterimageHotd2.insert(key);   // (bossopt)
            if (repl.flatHitOnly.count(key)) g.flatHitOnly.insert(key);
            if (repl.frontOnly.count(key)) g.frontOnly.insert(key);
            if (isRigKey(key) && !g.rigBase.count(rigBaseKey(key))) g.rigBase[rigBaseKey(key)] = *cm;   // (rigswap: re-sent posed)
            continue;
        }
        for (const Mesh& m : model.meshes) {
            if (m.vertices.empty()) continue;
            ranges.push_back({int(total), int(m.vertices.size()), m.textureSet, m.variant, m.blend});
            total += m.vertices.size();
        }
    }
    // fxanim: the loops' other frames after everything else (their ranges per frame; the draw picks one)
    for (const auto& [key, frames] : repl.animFrames) {
        if (!g.replModels.count(key)) continue;
        auto& fr = g.frameRanges[key];
        for (const StageReplacements::AnimFrame& f : frames) {
            fr.emplace_back();
            customRanges(fr.back(), total, f.verts.size(), f.blendFrom, f.addFrom, stage.source == Source::PC ? 0 : -1);
            total += f.verts.size();
        }
    }
    // P41: the models that may be laid on uneven ground: their triangles kept, and room for the laid ones
    for (const uint32_t key : stage.groundModels) {
        const auto r = g.models.find(key);
        if (r == g.models.end() || r->second.empty()) continue;
        auto keep = [&](const std::vector<Range>& ranges, auto&& vertsOf) {
            std::vector<GpuStage::Kept> f;
            size_t at = 0;
            for (const Range& q : ranges) {
                GpuStage::Kept k;
                k.range = q;
                k.verts = flatOutline(vertsOf(at, size_t(q.count)));
                k.pieces = joinedPieces(k.verts);
                at += size_t(q.count);
                f.push_back(std::move(k));
            }
            return f;
        };
        auto& frames = g.kept[key];
        if (const auto cm = repl.models.find(key); cm != repl.models.end()) {
            frames.push_back(keep(r->second, [&](size_t at, size_t n) { return std::vector<Vertex>(cm->second.begin() + std::ptrdiff_t(at), cm->second.begin() + std::ptrdiff_t(at + n)); }));
            if (const auto af = repl.animFrames.find(key); af != repl.animFrames.end())
                for (size_t i = 0; i < af->second.size(); ++i) {
                    const std::vector<Vertex>& v = af->second[i].verts;
                    frames.push_back(keep(g.frameRanges[key][i], [&](size_t at, size_t n) { return std::vector<Vertex>(v.begin() + std::ptrdiff_t(at), v.begin() + std::ptrdiff_t(at + n)); }));
                }
        } else {
            std::vector<Vertex> all;
            for (const Mesh& m : stage.models.at(key).meshes) all.insert(all.end(), m.vertices.begin(), m.vertices.end());
            frames.push_back(keep(r->second, [&](size_t at, size_t n) { return std::vector<Vertex>(all.begin() + std::ptrdiff_t(at), all.begin() + std::ptrdiff_t(at + n)); }));
        }
        if (!g.patchRoom) g.patchFirst = int(total), g.patchRoom = kPatchRoom, total += size_t(kPatchRoom);
    }
    // (every slot of the biggest rig at once, or any 15 bodies more than one a rig)
    const size_t slotRoom = std::min(slotSum, slotMost * size_t(kRigSlots - 1));
    total = (total + 2) / 3 * 3;   // (the sort keys: a texel group per 3 vertices)
    g.slotRoom.reset(int(total), int(slotRoom));
    total += slotRoom;
    gl::GenVertexArrays(1, &g.vao);
    gl::BindVertexArray(g.vao);
    gl::GenBuffers(1, &g.vbo);
    gl::BindBuffer(gl::ARRAY_BUFFER, g.vbo);
    // compat (2026-10-29, Mesa's debug output: "glBufferSubData to update a GL_STATIC_DRAW buffer", every frame of the
    // menu's live attract): the generated skins are rewritten each frame (updateModel): DYNAMIC_DRAW is the right hint
    gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(total * sizeof(Vertex)), nullptr, gl::DYNAMIC_DRAW);
    {
        size_t at = 0;
        for (const auto& [key, model] : stage.models) {
            if (const std::vector<Vertex>* cm = repl.custom(key)) {
                if (g.slotKeys.count(key)) continue;   // (a rig's other slots: sent posed when a body takes one)
                gl::BufferSubData(gl::ARRAY_BUFFER, gl::GLintptr(at * sizeof(Vertex)), gl::GLsizeiptr(cm->size() * sizeof(Vertex)), cm->data());
                at += cm->size();
                continue;
            }
            for (const Mesh& m : model.meshes) {
                if (m.vertices.empty()) continue;
                std::vector<Vertex> tmp;
                gl::BufferSubData(gl::ARRAY_BUFFER, gl::GLintptr(at * sizeof(Vertex)), gl::GLsizeiptr(m.vertices.size() * sizeof(Vertex)),
                                  replPatched(g, m, tmp));
                at += m.vertices.size();
            }
        }
        for (const auto& [key, frames] : repl.animFrames) {   // fxanim (the order the ranges were made in)
            if (!g.replModels.count(key)) continue;
            for (const StageReplacements::AnimFrame& f : frames) {
                gl::BufferSubData(gl::ARRAY_BUFFER, gl::GLintptr(at * sizeof(Vertex)), gl::GLsizeiptr(f.verts.size() * sizeof(Vertex)), f.verts.data());
                at += f.verts.size();
            }
        }
    }
    {   // Draw Depth "Arcade Sort": the triangles' sort keys, in the vertex buffer's order (one per 3 vertices)
        std::vector<float> keys;
        keys.reserve(total / 3 * 16);
        for (const auto& [key, model] : stage.models) {
            if (const std::vector<Vertex>* cm = repl.custom(key)) {
                if (!g.slotKeys.count(key)) keys.resize(keys.size() + cm->size() / 3 * 16, 0.0f);
                continue;
            }
            for (const Mesh& m : model.meshes)
                if (!m.vertices.empty()) sortKeysOf(m, m.vertices.size(), keys, pcSortKeys && stage.source == Source::PC);
        }
        keys.resize(std::max<size_t>(total / 3 * 16, 16), 0.0f);
        gl::GenBuffers(1, &g.sortBuf);
        gl::BindBuffer(gl::TEXTURE_BUFFER, g.sortBuf);
        gl::BufferData(gl::TEXTURE_BUFFER, gl::GLsizeiptr(keys.size() * sizeof(float)), keys.data(), gl::DYNAMIC_DRAW);   // (compat: also rewritten)
        gl::GenTextures(1, &g.sortTex);
        gl::BindTexture(gl::TEXTURE_BUFFER, g.sortTex);
        gl::TexBuffer(gl::TEXTURE_BUFFER, gl::RGBA32F, g.sortBuf);
        gl::BindTexture(gl::TEXTURE_BUFFER, 0);
        gl::BindBuffer(gl::TEXTURE_BUFFER, 0);
        gl::BindBuffer(gl::ARRAY_BUFFER, g.vbo);
    }
    const gl::GLsizei st = sizeof(Vertex);
    auto off = [](size_t o) { return reinterpret_cast<const void*>(o); };
    gl::VertexAttribPointer(0, 3, gl::FLOAT, gl::FALSE_, st, off(offsetof(Vertex, pos)));
    gl::VertexAttribPointer(1, 2, gl::FLOAT, gl::FALSE_, st, off(offsetof(Vertex, uv)));
    gl::VertexAttribPointer(2, 3, gl::FLOAT, gl::FALSE_, st, off(offsetof(Vertex, normal)));
    gl::VertexAttribIPointer(3, 4, gl::UNSIGNED_SHORT, st, off(offsetof(Vertex, rect)));
    gl::VertexAttribIPointer(4, 2, gl::UNSIGNED_SHORT, st, off(offsetof(Vertex, flags)));
    gl::VertexAttribIPointer(5, 4, gl::UNSIGNED_BYTE, st, off(offsetof(Vertex, color)));
    gl::VertexAttribIPointer(6, 1, gl::UNSIGNED_SHORT, st, off(offsetof(Vertex, palette)));
    gl::VertexAttribIPointer(7, 1, gl::UNSIGNED_SHORT, st, off(offsetof(Vertex, lodCoef)));
    for (gl::GLuint i = 0; i < 8; ++i) gl::EnableVertexAttribArray(i);
    gl::BindVertexArray(0);

    gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
    for (const TextureSet& ts : stage.textureSets) {
        strandsFrom(ts);
        GpuSet s;
        s.shading = ts.shading;
        s.lightKnown = ts.lightKnown;
        std::copy_n(ts.lightDir, 3, s.lightDir);
        std::copy_n(ts.diffuse, 32, s.diffuse);
        std::copy_n(ts.ambient, 32, s.ambient);
        std::copy_n(ts.specScale, 32, s.specScale);
        std::copy_n(ts.specCtl, 32, s.specCtl);
        const bool rgba = ts.shading == Shading::DirectRgba;
        if (rgba && !ts.layersBrown.empty() && ts.layersBrown.size() == ts.layers.size()) {
            s.brownRamp.clear();
            for (uint8_t v : ts.brownRamp) s.brownRamp.push_back(float(v) / 255.0f);
            gl::GenTextures(1, &s.layersBrown);
            gl::BindTexture(gl::TEXTURE_2D_ARRAY, s.layersBrown);
            gl::TexImage3D(gl::TEXTURE_2D_ARRAY, 0, gl::RGBA8, ts.width, ts.height, gl::GLsizei(ts.layersBrown.size()), 0, gl::RGBA,
                           gl::UNSIGNED_BYTE, nullptr);
            for (size_t i = 0; i < ts.layersBrown.size(); ++i)
                gl::TexSubImage3D(gl::TEXTURE_2D_ARRAY, 0, 0, 0, gl::GLint(i), ts.width, ts.height, 1, gl::RGBA, gl::UNSIGNED_BYTE,
                                  ts.layersBrown[i].data());
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_WRAP_S, gl::REPEAT);
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_WRAP_T, gl::REPEAT);
        }
        gl::GenTextures(1, &s.layers);
        gl::BindTexture(gl::TEXTURE_2D_ARRAY, s.layers);
        gl::TexImage3D(gl::TEXTURE_2D_ARRAY, 0, rgba ? gl::RGBA8 : gl::R8, ts.width, ts.height, gl::GLsizei(ts.layers.size()), 0,
                       rgba ? gl::RGBA : gl::RED, gl::UNSIGNED_BYTE, nullptr);
        for (size_t i = 0; i < ts.layers.size(); ++i)
            gl::TexSubImage3D(gl::TEXTURE_2D_ARRAY, 0, 0, 0, gl::GLint(i), ts.width, ts.height, 1, rgba ? gl::RGBA : gl::RED,
                              gl::UNSIGNED_BYTE, ts.layers[i].data());
        if (rgba) {
            gl::GenerateMipmap(gl::TEXTURE_2D_ARRAY);
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MIN_FILTER, gl::LINEAR_MIPMAP_LINEAR);
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_WRAP_S, gl::REPEAT);
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_WRAP_T, gl::REPEAT);
        } else {
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
            gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
            auto table = [](gl::GLuint& tex, int w, int h, const std::vector<uint8_t>& data) {
                gl::GenTextures(1, &tex);
                gl::BindTexture(gl::TEXTURE_2D, tex);
                gl::TexImage2D(gl::TEXTURE_2D, 0, gl::R8, w, h, 0, gl::RED, gl::UNSIGNED_BYTE, data.data());
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
            };
            table(s.luma, 128, 128, ts.luma);
            table(s.xlat, 256, 96, ts.xlat);
            // the set's polygon palette (base colours by Vertex::palette)
            std::vector<uint16_t> pal(ts.basePalette);
            pal.resize(1024, 0);
            gl::GenTextures(1, &s.pal);
            gl::BindTexture(gl::TEXTURE_2D, s.pal);
            gl::TexImage2D(gl::TEXTURE_2D, 0, gl::R16UI, 1024, 1, 0, gl::RED_INTEGER, gl::UNSIGNED_SHORT, pal.data());
            gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
            gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
        }
        g.sets.push_back(s);
    }
    uploadReplacements(repl, g);
    stages_[&stage] = std::move(g);
    // questsim (2026-11-10): the stage's GPU memory, estimated (the texture arrays with their mipmaps, the indexed
    // sets' tables, the vertices as uploaded): the Quest 3 budget's texture memory
    uint64_t tex = 0, vtx = 0;
    for (const TextureSet& ts : stage.textureSets) {
        const uint64_t page = uint64_t(ts.width) * uint64_t(ts.height);
        if (ts.shading == Shading::DirectRgba)
            tex += page * 4 * (ts.layers.size() + ts.layersBrown.size()) * 4 / 3;
        else
            tex += page * ts.layers.size() + 128 * 128 + 256 * 96 + 2048;
    }
    for (const auto& [key, m] : stage.models)
        for (const Mesh& me : m.meshes) vtx += uint64_t(me.vertexCount()) * sizeof(Vertex);
    gpuBytesOf_[&stage] = {tex, vtx};
    textureBytes += tex, vertexBytes += vtx;
}

void Renderer::sortKeysOf(const Mesh& m, size_t count, std::vector<float>& out, bool pcMin)
{
    const std::vector<Vertex>& v = m.vertices;
    size_t side = 0;   // m.sortKeys, in triangle order
    for (size_t t = 0; t < count / 3; ++t) {
        float k[16] = {};
        const Vertex* a = &v[t * 3];
        // (mixmodels: pcMin, a PC triangle: keyed by its nearest corner, mode 1)
        const int mode = pcMin ? 1 : (a->layer & kSortMask) >> kSortShift;
        while (side < m.sortKeys.size() && m.sortKeys[side].tri < t) ++side;
        if (mode != 0) {
            // the polygon's corners: a quad's two triangles (0 1 2, 0 2 3) each lack one, taken from the other
            const Vertex* c[4] = {&a[0], &a[1], &a[2], &a[2]};
            if (pcMin) {}   // (one triangle: its third corner twice)
            else if ((a->layer & kSortQuadFirst) && (t + 1) * 3 + 2 < v.size()) c[3] = &v[t * 3 + 5];
            else if ((a->layer & kSortQuadSecond) && t > 0) c[3] = &v[t * 3 - 2];
            for (int i = 0; i < 4; ++i) std::copy_n(c[i]->pos, 3, &k[i * 4]);
            k[3] = float(mode);
        } else if (side < m.sortKeys.size() && m.sortKeys[side].tri == t) {
            const Mesh::SortKey& s = m.sortKeys[side];
            for (int i = 0; i < 4; ++i) std::copy_n(s.p[i], 3, &k[i * 4]);
            k[3] = float(s.mode);
        }
        out.insert(out.end(), k, k + 16);
    }
}

// texture packs (assets/mods.h): the active packs' pictures for this stage, shelf-packed into 2048 x 2048 layers, and
// per set the map from shader key to the picture's place. Nothing when no pack is active (the shader skips it)
const Vertex* Renderer::replPatched(const GpuStage& g, const Mesh& m, std::vector<Vertex>& tmp)
{
    if (g.replVirtual.empty()) return m.vertices.data();
    tmp = m.vertices;
    for (size_t i = 0; i + 2 < tmp.size(); i += 3) {
        if (!(tmp[i].flags & kTextured)) continue;
        auto it = g.replVirtual.find(uint64_t(arcadeTextureKey(tmp[i])) << 10 | (tmp[i].palette & 0x3FF));
        if (it == g.replVirtual.end()) continue;
        for (int k = 0; k < 3; ++k) tmp[i + size_t(k)].lodCoef = uint16_t((tmp[i + size_t(k)].lodCoef & 31u) | (it->second + 1) << 5);
    }
    return tmp.data();
}

void Renderer::uploadReplacements(const StageReplacements& rp, GpuStage& g)
{
    if (rp.empty()) return;
    constexpr int kAtlas = 2048;
    constexpr uint32_t kMapRows = (kVirtualKey + kMaxVirtual) / 512 + 1;   // keys below 2^18, then the virtual ones
    // tallest first, rows left to right
    std::vector<uint32_t> order(rp.images.size());
    for (uint32_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return rp.images[a]->height > rp.images[b]->height; });
    struct Place { int x, y, layer; };
    std::vector<Place> place(rp.images.size());
    int x = 0, y = 0, rowH = 0, layer = 0;
    for (uint32_t i : order) {
        const ReplImage& im = *rp.images[i];
        if (x + im.width > kAtlas) { x = 0; y += rowH; rowH = 0; }
        if (y + im.height > kAtlas) { x = 0; y = 0; rowH = 0; ++layer; }
        place[i] = {x, y, layer};
        x += im.width;
        rowH = std::max(rowH, im.height);
    }
    const int layers = layer + 1;
    if (layers > 31) {
        std::fprintf(stderr, "mods: too many pack pictures for one stage (%d atlas layers; 31 at most): packs left out\n", layers);
        return;
    }
    gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
    gl::GenTextures(1, &g.replAtlas);
    gl::BindTexture(gl::TEXTURE_2D_ARRAY, g.replAtlas);
    gl::TexImage3D(gl::TEXTURE_2D_ARRAY, 0, gl::RGBA8, kAtlas, kAtlas, layers, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
    for (size_t i = 0; i < rp.images.size(); ++i) {
        const ReplImage& im = *rp.images[i];
        gl::TexSubImage3D(gl::TEXTURE_2D_ARRAY, 0, place[i].x, place[i].y, place[i].layer, im.width, im.height, 1, gl::RGBA,
                          gl::UNSIGNED_BYTE, im.rgba.data());
    }
    gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
    gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
    std::vector<uint16_t> map, refMap;
    auto put = [&](std::vector<uint16_t>& m, uint32_t key, uint32_t img) {
        uint16_t* e = &m[size_t(key) * 4];
        e[0] = uint16_t(place[img].x | place[img].layer << 11);
        e[1] = uint16_t(place[img].y);
        e[2] = uint16_t(rp.images[img]->width);
        e[3] = uint16_t(rp.images[img]->height);
    };
    auto mapTexture = [&](gl::GLuint& tex, const std::vector<uint16_t>& m) {
        gl::GenTextures(1, &tex);
        gl::BindTexture(gl::TEXTURE_2D, tex);
        gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA16UI, 512, kMapRows, 0, gl::RGBA_INTEGER, gl::UNSIGNED_SHORT, m.data());
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::NEAREST);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::NEAREST);
    };
    for (size_t s = 0; s < g.sets.size() && s < rp.sets.size(); ++s) {
        if (rp.sets[s].empty()) continue;
        map.assign(size_t(512) * kMapRows * 4, 0);
        refMap.assign(map.size(), 0);
        bool anyRef = false;
        for (const StageReplacements::Entry& en : rp.sets[s]) {
            if (en.key >= 512u * kMapRows || en.image >= rp.images.size()) continue;
            put(map, en.key, en.image);
            if (en.additive) map[size_t(en.key) * 4 + 1] |= 0x8000;   // y bit 15: add the change to the game's colour
            if (en.blood) map[size_t(en.key) * 4 + 1] |= 0x4000;   // y bit 14: a blood shape (arcade) / a page with a blood mask (PC)
            if (en.native) map[size_t(en.key) * 4 + 1] |= 0x2000;  // y bit 13: colour-table indices (modelfit, lighting = native)
            if (en.source) map[size_t(en.key) * 4 + 1] |= 0x1000;  // y bit 12: full colour, smooth light (srclook, lighting = source)
            if (en.wound) map[size_t(en.key) * 4 + 1] |= 0x0800;   // y bit 11: painted blood in the blood colour (h2look, extras blood = wound)
            if (en.ref < rp.images.size()) {
                put(refMap, en.key, en.ref);
                anyRef = true;
            }
        }
        mapTexture(g.sets[s].replMap, map);
        if (anyRef) mapTexture(g.sets[s].replRef, refMap);
    }
}

void Renderer::updateXlat(const StageData& stage, int set, const std::vector<uint8_t>& xlat)
{
    auto g = stages_.find(&stage);
    if (g == stages_.end() || set < 0 || set >= int(g->second.sets.size()) || xlat.size() < 256 * 96) return;
    const GpuSet& s = g->second.sets[size_t(set)];
    if (!s.xlat) return;
    gl::BindTexture(gl::TEXTURE_2D, s.xlat);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::R8, 256, 96, 0, gl::RED, gl::UNSIGNED_BYTE, xlat.data());
}

void Renderer::setAltXlat(int n, const std::vector<uint8_t>& xlat)
{
    if (n < 1 || n > 255 || xlat.size() < 256 * 96) return;
    gl::GLuint& t = altXlat_[n];
    if (!t) gl::GenTextures(1, &t);
    gl::ActiveTexture(gl::TEXTURE0);
    gl::BindTexture(gl::TEXTURE_2D, t);
    gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::R8, 256, 96, 0, gl::RED, gl::UNSIGNED_BYTE, xlat.data());
    for (const gl::GLenum p : {gl::TEXTURE_MIN_FILTER, gl::TEXTURE_MAG_FILTER}) gl::TexParameteri(gl::TEXTURE_2D, p, gl::GLint(gl::NEAREST));
    for (const gl::GLenum p : {gl::TEXTURE_WRAP_S, gl::TEXTURE_WRAP_T}) gl::TexParameteri(gl::TEXTURE_2D, p, gl::GLint(gl::CLAMP_TO_EDGE));
}

void Renderer::updateModel(const StageData& stage, const Model& model)
{
    auto g = stages_.find(&stage);
    if (g == stages_.end()) return;
    auto r = g->second.models.find(model.key);
    if (r == g->second.models.end() || g->second.replModels.count(model.key)) return;
    gl::BindBuffer(gl::ARRAY_BUFFER, g->second.vbo);
    size_t k = 0;
    std::vector<Vertex> tmp;
    for (const Mesh& m : model.meshes) {
        if (m.vertices.empty()) continue;
        if (k >= r->second.size()) break;
        const Range& range = r->second[k++];
        if (int(m.vertices.size()) != range.count) continue;
        gl::BufferSubData(gl::ARRAY_BUFFER, gl::GLintptr(size_t(range.first) * sizeof(Vertex)),
                          gl::GLsizeiptr(m.vertices.size() * sizeof(Vertex)), replPatched(g->second, m, tmp));
        if (g->second.sortBuf) {   // the moved corners' sort keys (generated skins)
            std::vector<float> keys;
            sortKeysOf(m, m.vertices.size(), keys);
            gl::BindBuffer(gl::TEXTURE_BUFFER, g->second.sortBuf);
            gl::BufferSubData(gl::TEXTURE_BUFFER, gl::GLintptr(size_t(range.first) / 3 * 16 * sizeof(float)),
                              gl::GLsizeiptr(keys.size() * sizeof(float)), keys.data());
            gl::BindBuffer(gl::TEXTURE_BUFFER, 0);
        }
    }
}

bool Renderer::updateRigModel(const StageData& stage, uint32_t key, const std::vector<float>& pos, const std::vector<float>* normals,
                              const std::vector<uint32_t>* from)
{
    return sendRig(stage, key, pos, normals, from, nullptr, nullptr);
}

int Renderer::updateRigShown(const StageData& stage, uint32_t key, const std::vector<float>& pos, const std::vector<float>* normals,
                             const std::vector<char>& shown)
{
    int sent = -1;
    return sendRig(stage, key, pos, normals, nullptr, &shown, &sent) ? sent : -1;
}

bool Renderer::sendRig(const StageData& stage, uint32_t key, const std::vector<float>& pos, const std::vector<float>* normals,
                       const std::vector<uint32_t>* from, const std::vector<char>* shown, int* sent)
{
    auto g = stages_.find(&stage);
    if (g == stages_.end()) return false;
    auto r = g->second.models.find(key);
    auto b = g->second.rigBase.find(rigBaseKey(key));
    // rigfix: a rig with glTF BLEND materials has more ranges: the soft fringe copies of its BLEND triangles, then the
    // additive copies, in their triangles' order after the solid ones (assets/mods.cpp); they take those posed corners
    if (r == g->second.models.end() || r->second.empty() || r->second.size() > 3 || b == g->second.rigBase.end()) return false;
    const std::vector<Vertex>& base = b->second;
    const size_t solid = size_t(r->second[0].count);
    size_t all = 0;
    for (size_t k = 0; k < r->second.size(); ++k) {
        if (r->second[k].first != r->second[0].first + int(all)) return false;   // (contiguous)
        all += size_t(r->second[k].count);
    }
    if (g->second.slotKeys.count(key)) {
        const int at = g->second.slotRoom.take(key, int(all), pictures_);
        if (at < 0) return false;
        const int by = at - r->second[0].first;
        for (Range& q : r->second) q.first += by;
    }
    if (from) return updateRigParts(g->second, key, r->second, base, solid, all, pos, normals, *from);
    if (base.size() != all || pos.size() != solid * 3) return false;
    g->second.rigParts.erase(key);
    rigTmp_.resize(all);
    // smooth: the skinned corner normals where the rig was uploaded with kSmoothNormal (normals = file); else (and for a
    // corner without one) the face's own, as before
    const float* sn = normals && normals->size() == pos.size() ? normals->data() : nullptr;
    auto hidden = [&](size_t i) { return shown && i / 3 < shown->size() && !(*shown)[i / 3]; };
    size_t w = 0;   // (the next corner to write: the shown triangles close up)
    for (size_t i = 0; i + 2 < solid; i += 3) {
        if (hidden(i)) continue;
        const float* p = &pos[i * 3];
        const float e1[3] = {p[3] - p[0], p[4] - p[1], p[5] - p[2]}, e2[3] = {p[6] - p[0], p[7] - p[1], p[8] - p[2]};
        float nr[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const float l = std::sqrt(nr[0] * nr[0] + nr[1] * nr[1] + nr[2] * nr[2]);
        for (float& c : nr) c = l > 0 ? c / l : 0.0f;
        for (size_t k = 0; k < 3; ++k) {
            Vertex v = base[i + k];
            const float* q = sn && (v.flags & kSmoothNormal) ? sn + (i + k) * 3 : nullptr;
            if (q && q[0] * q[0] + q[1] * q[1] + q[2] * q[2] < 0.25f) q = nullptr;
            for (int c = 0; c < 3; ++c) v.pos[c] = p[k * 3 + size_t(c)], v.normal[c] = q ? q[c] : nr[c];
            rigTmp_[w + k] = v;
        }
        w += 3;
    }
    size_t soft = 0;   // (the mesh's own room for the soft copies: the ranges after the solid one that are not the added ones)
    for (size_t k = 1; k < r->second.size(); ++k)
        if (!r->second[k].add) soft += size_t(r->second[k].count);
    size_t f = solid;
    size_t at[2] = {solid, solid + soft};   // (the next corner of the soft / added copies)
    for (const uint16_t want : {uint16_t(kSoftAlpha), uint16_t(kSoftFringe)}) {   // (the BLEND fringe, then the additive copies)
        const int b = want == kSoftAlpha ? 0 : 1;
        size_t j = 0;   // (where triangle i is in the closed-up list)
        for (size_t i = 0; i + 2 < solid && f + 2 < all; i += 3) {
            const bool copy = (base[i].flags & (kSoftAlpha | kSoftFringe)) == want;
            if (hidden(i)) {
                if (copy) f += 3;
                continue;
            }
            if (copy) {
                const size_t to = shown ? at[b] : f;
                for (size_t k = 0; k < 3; ++k) {
                    Vertex v = base[f + k];
                    std::copy(rigTmp_[j + k].pos, rigTmp_[j + k].pos + 3, v.pos);
                    std::copy(rigTmp_[j + k].normal, rigTmp_[j + k].normal + 3, v.normal);
                    rigTmp_[to + k] = v;
                }
                f += 3, at[b] += 3;
            }
            j += 3;
        }
    }
    gl::BindBuffer(gl::ARRAY_BUFFER, g->second.vbo);
    if (shown) {   // only what is drawn is sent; the draw takes these first triangles (and, per triangle, their copies)
        GpuStage::RigParts& parts = g->second.rigParts[key];
        parts.before[0].assign(1, 0), parts.before[1].assign(1, 0);
        uint32_t n[2] = {0, 0};
        for (size_t i = 0; i + 2 < solid; i += 3) {
            if (hidden(i)) continue;
            const uint16_t kind = base[i].flags & (kSoftAlpha | kSoftFringe);
            if (kind == kSoftAlpha) n[0] += 3;
            else if (kind == kSoftFringe) n[1] += 3;
            parts.before[0].push_back(n[0]), parts.before[1].push_back(n[1]);
        }
        const size_t first = size_t(r->second[0].first);
        auto put = [&](size_t from, size_t count) {
            if (count)
                gl::BufferSubData(gl::ARRAY_BUFFER, gl::GLintptr((first + from) * sizeof(Vertex)), gl::GLsizeiptr(count * sizeof(Vertex)),
                                  rigTmp_.data() + from);
        };
        put(0, w);
        put(solid, at[0] - solid);
        put(solid + soft, at[1] - solid - soft);
        *sent = int(w / 3);
        return true;
    }
    gl::BufferSubData(gl::ARRAY_BUFFER, gl::GLintptr(size_t(r->second[0].first) * sizeof(Vertex)), gl::GLsizeiptr(rigTmp_.size() * sizeof(Vertex)),
                      rigTmp_.data());
    return true;
}

// creator: the mesh drawn from another list of its own corners (rig_mix.h: a head, a top and a bottom of different files): `from`
// says which corner of the mesh each posed one is (its uv, picture, flags); the rest of the mesh is folded away. The soft and
// added copies follow the new order, and how many come before each triangle is kept, so an item can draw a part of the list
bool Renderer::updateRigParts(GpuStage& g, uint32_t key, const std::vector<Range>& ranges, const std::vector<Vertex>& base, size_t solid, size_t all,
                              const std::vector<float>& pos, const std::vector<float>* normals, const std::vector<uint32_t>& from)
{
    if (base.size() != all || pos.size() != from.size() * 3 || from.size() > solid || from.size() % 3 != 0) return false;
    const float* sn = normals && normals->size() == pos.size() ? normals->data() : nullptr;
    size_t soft = 0;   // (the mesh's own room for the soft copies: the first range after the solid one, unless it is the added ones')
    for (size_t k = 1; k < ranges.size(); ++k)
        if (!ranges[k].add) soft += size_t(ranges[k].count);
    rigTmp_.assign(all, Vertex{});
    GpuStage::RigParts& parts = g.rigParts[key];
    parts.before[0].assign(1, 0), parts.before[1].assign(1, 0);
    size_t at[2] = {solid, solid + soft};
    const size_t end[2] = {solid + soft, all};
    for (size_t i = 0; i + 2 < from.size(); i += 3) {
        const float* p = &pos[i * 3];
        const float e1[3] = {p[3] - p[0], p[4] - p[1], p[5] - p[2]}, e2[3] = {p[6] - p[0], p[7] - p[1], p[8] - p[2]};
        float nr[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const float l = std::sqrt(nr[0] * nr[0] + nr[1] * nr[1] + nr[2] * nr[2]);
        for (float& c : nr) c = l > 0 ? c / l : 0.0f;
        for (size_t k = 0; k < 3; ++k) {
            if (from[i + k] >= solid) return false;
            Vertex v = base[from[i + k]];
            const float* q = sn && (v.flags & kSmoothNormal) ? sn + (i + k) * 3 : nullptr;
            if (q && q[0] * q[0] + q[1] * q[1] + q[2] * q[2] < 0.25f) q = nullptr;
            for (int c = 0; c < 3; ++c) v.pos[c] = p[k * 3 + size_t(c)], v.normal[c] = q ? q[c] : nr[c];
            rigTmp_[i + k] = v;
        }
        const uint16_t kind = rigTmp_[i].flags & (kSoftAlpha | kSoftFringe);
        const int b = kind == kSoftAlpha ? 0 : kind == kSoftFringe ? 1 : -1;
        if (b >= 0 && at[b] + 3 <= end[b])
            for (size_t k = 0; k < 3; ++k) {
                rigTmp_[at[b]] = rigTmp_[i + k];
                rigTmp_[at[b]++].flags |= kSoftFringe;
            }
        parts.before[0].push_back(uint32_t(at[0] - solid)), parts.before[1].push_back(uint32_t(at[1] - solid - soft));
    }
    gl::BindBuffer(gl::ARRAY_BUFFER, g.vbo);
    gl::BufferSubData(gl::ARRAY_BUFFER, gl::GLintptr(size_t(ranges[0].first) * sizeof(Vertex)), gl::GLsizeiptr(rigTmp_.size() * sizeof(Vertex)), rigTmp_.data());
    return true;
}

// P41: the items lying on uneven ground (DrawItem::ground): the model's triangles cut onto it, written into the stage's room for them
void Renderer::layItems(const std::vector<DrawItem>& items, uint64_t animFrame, const float m[16])
{
    patchRanges_.clear();
    // out of the picture: every corner of the ground's box past the same side of it
    auto seen = [&](const GroundPatch& p) {
        if (p.tris.empty()) return false;
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        for (size_t t = 0; t < p.tris.size(); ++t) lo[t % 3] = std::min(lo[t % 3], p.tris[t]), hi[t % 3] = std::max(hi[t % 3], p.tris[t]);
        hi[1] += 6.0f;   // (the bubbles on it)
        int out[5] = {};
        for (int k = 0; k < 8; ++k) {
            const float q[3] = {k & 1 ? hi[0] : lo[0], k & 2 ? hi[1] : lo[1], k & 4 ? hi[2] : lo[2]};
            const float x = m[0] * q[0] + m[4] * q[1] + m[8] * q[2] + m[12], y = m[1] * q[0] + m[5] * q[1] + m[9] * q[2] + m[13], w = m[3] * q[0] + m[7] * q[1] + m[11] * q[2] + m[15];
            out[0] += x < -w, out[1] += x > w, out[2] += y < -w, out[3] += y > w, out[4] += w <= 0;
        }
        return *std::max_element(out, out + 5) < 8;
    };
    const GroundPatch* last = nullptr;
    bool lastSeen = false;
    GpuStage* into = nullptr;   // (one upload a stage: the pools of a picture are all of one)
    patchTmp_.clear();
    auto send = [&] {
        if (into && !patchTmp_.empty()) {
            gl::BindBuffer(gl::ARRAY_BUFFER, into->vbo);
            gl::BufferSubData(gl::ARRAY_BUFFER, gl::GLintptr(size_t(into->patchFirst) * sizeof(Vertex)), gl::GLsizeiptr(patchTmp_.size() * sizeof(Vertex)), patchTmp_.data());
        }
    };
    for (size_t i = 0; i < items.size(); ++i) {
        const DrawItem& it = items[i];
        if (!it.ground || !resolved_[i].g) continue;
        auto gs = stages_.find(it.stage);
        if (gs == stages_.end()) continue;
        GpuStage& g = gs->second;
        const auto k = g.kept.find(it.model->key);
        if (k == g.kept.end() || k->second.empty()) continue;
        patchRanges_.emplace_back();
        std::vector<Range>& ranges = patchRanges_.back();
        resolved_[i].ranges = &ranges;
        if (it.ground != last) last = it.ground, lastSeen = seen(*last);
        if (!lastSeen || (into && into != &g)) continue;
        into = &g;
        const int f = k->second.size() > 1 ? animFrameOf(animFrame + it.loopAhead, int(k->second.size())) : 0;
        for (const GpuStage::Kept& q : k->second[size_t(f)]) {
            if (it.blendAll && !q.range.blend && q.verts.size() && (q.verts[0].flags & kSoftAlpha)) continue;   // (its solid copy draws nothing)
            const size_t from = patchTmp_.size();
            if (it.groundStand) standOnGround(q.verts, q.pieces, it.groundRot, it.groundPos, *it.ground, patchTmp_);
            else layOnGround(q.verts, it.groundRot, it.groundPos, *it.ground, patchTmp_);
            if (patchTmp_.size() > size_t(g.patchRoom)) patchTmp_.resize(std::max(from, size_t(g.patchRoom / 3 * 3)));
            if (patchTmp_.size() == from) continue;
            Range r = q.range;
            r.first = g.patchFirst + int(from), r.count = int(patchTmp_.size() - from);
            ranges.push_back(r);
        }
    }
    send();
}

void Renderer::release(const StageData& stage)
{
    auto it = stages_.find(&stage);
    if (it == stages_.end()) return;
    GpuStage& g = it->second;
    gl::DeleteBuffers(1, &g.vbo);
    gl::DeleteVertexArrays(1, &g.vao);
    for (GpuSet& s : g.sets) {
        gl::DeleteTextures(1, &s.layers);
        if (s.layersBrown) gl::DeleteTextures(1, &s.layersBrown);
        if (s.luma) gl::DeleteTextures(1, &s.luma);
        if (s.xlat) gl::DeleteTextures(1, &s.xlat);
        if (s.pal) gl::DeleteTextures(1, &s.pal);
        if (s.replMap) gl::DeleteTextures(1, &s.replMap);
        if (s.replRef) gl::DeleteTextures(1, &s.replRef);
    }
    if (g.replAtlas) gl::DeleteTextures(1, &g.replAtlas);
    if (g.sortTex) gl::DeleteTextures(1, &g.sortTex);
    if (g.sortBuf) gl::DeleteBuffers(1, &g.sortBuf);
    stages_.erase(it);
    if (auto b = gpuBytesOf_.find(&stage); b != gpuBytesOf_.end()) {   // (questsim)
        textureBytes -= std::min(textureBytes, b->second.first), vertexBytes -= std::min(vertexBytes, b->second.second);
        gpuBytesOf_.erase(b);
    }
}

void Renderer::draw(const std::vector<DrawItem>& items, const Camera& cam, int width, int height, const RenderOptions& opt)
{
    ++pictures_;
    gl::Viewport(0, 0, width, height);
    gl::ClearColor(opt.clear[0], opt.clear[1], opt.clear[2], 1.0f);
    gl::Clear(opt.clearColor ? gl::COLOR_BUFFER_BIT | gl::DEPTH_BUFFER_BIT : gl::DEPTH_BUFFER_BIT);
    gl::Enable(gl::DEPTH_TEST);
    // no near clip, as the Model 2 (MAME model2_v.cpp clips polygons only to the four side planes through the eye and
    // culls those wholly behind it): depth clamp keeps what lies between the eye and the near plane 1, at depth 0. The
    // shot's impact star (shot_effect_flash 0x95140, a camera-facing star at depth 1, scale 0.1) reaches nearer than 1
    // when turned toward its off-axis point and was cut to a sliver. The near plane stays 1 (the depth precision the
    // decal layers were tuned for). HOTD_NO_DEPTH_CLAMP=1 switches it off for comparisons.
    static const bool noClamp = std::getenv("HOTD_NO_DEPTH_CLAMP") != nullptr;
    if (noClamp)
        gl::Disable(gl::DEPTH_CLAMP);
    else
        gl::Enable(gl::DEPTH_CLAMP);
    gl::DepthFunc(gl::LEQUAL);
    gl::Disable(gl::CULL_FACE);

    // view (world -> camera: rows right, up, forward) and a left-handed perspective (camera +z forward)
    float r[3], u[3], f[3];
    cam.basis(r, u, f);
    float e[3] = {cam.pos[0] + debugJitter[0], cam.pos[1] + debugJitter[1], cam.pos[2] + debugJitter[2]};
    float view[16] = {r[0], u[0], f[0], 0, r[1], u[1], f[1], 0, r[2], u[2], f[2], 0,
                      -(r[0] * e[0] + r[1] * e[1] + r[2] * e[2]), -(u[0] * e[0] + u[1] * e[1] + u[2] * e[2]),
                      -(f[0] * e[0] + f[1] * e[1] + f[2] * e[2]), 1};
    static const char* nearEnv = std::getenv("HOTD_NEAR");   // debugging: every camera's near plane (comparisons)
    const float n = std::clamp(nearEnv ? float(std::atof(nearEnv)) : eye ? eye->nearZ : cam.nearZ, 0.01f, 1.0f), fa = 20000.0f, t = 1.0f / std::tan(cam.fovY / 2), aspect = float(width) / float(height);
    // (trailer footage: HOTD_CAM_ZOOM=1.6 narrows every 3D view, a closer camera; the picture only)
    static const float camZoom = std::getenv("HOTD_CAM_ZOOM") ? std::max(0.2f, float(std::atof(std::getenv("HOTD_CAM_ZOOM")))) : 1.0f;
    float proj[16] = {t * camZoom / aspect, 0, 0, 0, 0, t * camZoom, 0, 0, cam.shift[0], cam.shift[1], (fa + n) / (fa - n), 1,
                      0, 0, -2 * fa * n / (fa - n), 0};   // (w = z: the shift moves every point the same on screen)
    float gameVP[16] = {};
    if (eye) {   // vr: the eye's own view and (off-axis) frustum; the eye position / forward for the shading from its view
        // vr141 (#78): the game camera's own 4:3 frustum (248 x 192, the arcade's) first: the sideOnly pieces' clip
        float gp[16];
        std::memcpy(gp, proj, sizeof gp);
        gp[0] = proj[5] * 192.0f / 248.0f;
        multiply(gp, view, gameVP);
        std::memcpy(view, eye->view, sizeof view);
        for (int k = 0; k < 3; ++k) {
            r[k] = view[k * 4], u[k] = view[k * 4 + 1], f[k] = view[k * 4 + 2];
        }
        for (int k = 0; k < 3; ++k)
            e[k] = -(r[k] * view[12] + u[k] * view[13] + f[k] * view[14]);
        const float sx = eye->tanRight - eye->tanLeft, sy = eye->tanUp - eye->tanDown;
        proj[0] = 2.0f / sx;
        proj[5] = 2.0f / sy;
        proj[8] = -(eye->tanRight + eye->tanLeft) / sx;
        proj[9] = -(eye->tanUp + eye->tanDown) / sy;
    }
    float vp[16];
    multiply(proj, view, vp);
    std::memcpy(lastViewProj, vp, sizeof vp);

    // depthfix: Depth Buffer (and the viewer's Free Cam) with the key band (the vertex / fragment shader);
    // HOTD_KEY_BAND=x sets it (0: the plain per-pixel depth, comparisons)
    const bool sort = drawDepth() == kArcadeSort && !cam.perPixelDepth;
    static const char* bandEnv = std::getenv("HOTD_KEY_BAND");
    const float band = sort ? 0.0f : bandEnv ? std::max(0.0f, float(std::atof(bandEnv))) : cam.keyBand >= 0.0f ? cam.keyBand : cam.perPixelDepth ? kKeyBandFreeCam : kKeyBand;
    const bool bandFrag = band > 0.0f && programBand_ != 0;
    gl::UseProgram(bandFrag ? programBand_ : program_);
    // sinkfix: the band program's own uniform locations where its driver placed them elsewhere (init), for this draw
    struct LocSwap {
        std::vector<std::pair<gl::GLint*, gl::GLint>>* locs;
        void swap() const { for (auto& [m, l] : *locs) std::swap(*m, l); }
        ~LocSwap() { if (locs) swap(); }
    } locSwap{bandFrag && !bandLocs_.empty() ? &bandLocs_ : nullptr};
    if (locSwap.locs) locSwap.swap();
    gl::ActiveTexture(gl::TEXTURE0 + 3);
    gl::BindTexture(gl::TEXTURE_2D, palAnim_);
    gl::ActiveTexture(gl::TEXTURE0 + 9);   // (render5: uCover, a complete texture under its sampler)
    gl::BindTexture(gl::TEXTURE_2D, coverTex_);
    gl::ActiveTexture(gl::TEXTURE0 + 10);   // (hairstrands)
    gl::BindTexture(gl::TEXTURE_2D, strands_ ? strands_ : spareFloat_);
    gl::ActiveTexture(gl::TEXTURE0);
    gl::UniformMatrix4fv(uViewProj_, 1, gl::FALSE_, vp);
    if (eye) gl::UniformMatrix4fv(uGameVP_, 1, gl::FALSE_, gameVP);   // (vr141)
    gl::Uniform1i(uLighting_, opt.lighting ? 1 : 0);
    gl::Uniform1i(uFilter_, opt.filter ? 1 : 0);
    gl::Uniform1i(uTransp_, std::clamp(opt.transparency, 0, 2));   // (team: Transparency)
    float l[3] = {opt.lightDir[0], opt.lightDir[1], opt.lightDir[2]};
    float len = std::sqrt(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
    gl::Uniform3f(uLightDir_, l[0] / len, l[1] / len, l[2] / len);
    gl::Uniform1f(uAmbient_, opt.ambient);
    gl::Uniform1i(uScene_, opt.sceneLook ? 1 : 0);   // recap: a scripted scene's light and fog
    if (opt.sceneLook) {
        const float* sl = opt.sceneLightDir;
        const float sll = std::max(std::sqrt(sl[0] * sl[0] + sl[1] * sl[1] + sl[2] * sl[2]), 1e-6f);
        gl::Uniform3f(uSceneAmb_, opt.sceneAmbient[0], opt.sceneAmbient[1], opt.sceneAmbient[2]);
        gl::Uniform3f(uSceneDiff_, opt.sceneDiffuse[0], opt.sceneDiffuse[1], opt.sceneDiffuse[2]);
        gl::Uniform3f(uSceneLight_, sl[0] / sll, sl[1] / sll, sl[2] / sll);
        gl::Uniform1i(uSceneFog_, opt.sceneFog ? 1 : 0);
        gl::Uniform3f(uSceneFogColor_, opt.sceneFogColor[0], opt.sceneFogColor[1], opt.sceneFogColor[2]);
        gl::Uniform2f(uSceneFogRange_, opt.sceneFogNear, opt.sceneFogFar);
        const float* al = opt.sceneActorLightDir;
        const float all = std::max(std::sqrt(al[0] * al[0] + al[1] * al[1] + al[2] * al[2]), 1e-6f);
        gl::Uniform3f(uSceneAmb2_, opt.sceneActorAmbient[0], opt.sceneActorAmbient[1], opt.sceneActorAmbient[2]);
        gl::Uniform3f(uSceneDiff2_, opt.sceneActorDiffuse[0], opt.sceneActorDiffuse[1], opt.sceneActorDiffuse[2]);
        gl::Uniform3f(uSceneLight2_, al[0] / all, al[1] / all, al[2] / all);
    }
    gl::Uniform3f(uCamPos_, e[0], e[1], e[2]);
    gl::Uniform3f(uCamFwd_, f[0], f[1], f[2]);
    {   // bugs4 (#23): Video > Black Level: MAME's curve (1) at the default 64, its black point lowered (2) below it
        const int black = blackLevel();
        gl::Uniform1i(uM2Gamma_, opt.gamma ? (black == kBlackDefault ? 1 : 2) : 0);
        gl::Uniform1f(uM2Black_, float(black));
    }
    {   // srclook: lighting = source's ambient and diffuse, measured against HOTD2's videos in HOTD1's Chapter 1 light (f900 / f2300:
        // skin, jeans within 10 % of the targets; 0.40 / 0.65, the first estimate, left the backlit bodies 25 % dark); HOTD_SOURCE_LIGHT=a,d
        static const std::array<float, 3> srcLight = [] {
            std::array<float, 3> v{0.65f, 0.70f, 1.0f};
            if (const char* ev = std::getenv("HOTD_SOURCE_LIGHT")) std::sscanf(ev, "%f,%f,%f", &v[0], &v[1], &v[2]);
            return v;
        }();
        gl::Uniform3f(uSrcLight_, srcLight[0], srcLight[1], srcLight[2]);
        srcLightDefault_ = srcLightSent_ = srcLight;
    }
    gl::Uniform1i(uCull_, opt.cull ? 1 : 0);
    gl::Uniform1i(uMip_, opt.mipmap ? 1 : 0);
    gl::Uniform1i(uGrey_, opt.grey ? 1 : 0);
    gl::Uniform1i(uGreyRepl_, opt.grey ? 1 : 0);
    gl::Uniform1i(uHardFringe_, opt.hardFringe ? 1 : 0);
    gl::Uniform1i(uRainbow_, opt.rainbow);   // (cosmods: Rainbow Blood)
    gl::Uniform3fv(uPcBloodTint_, 1, opt.pcBloodTint);   // (bloodmask)
    gl::Uniform1f(uRainbowPhase_, opt.rainbowPhase);
    gl::Uniform3f(uBloodRgb_, opt.bloodRgb[0], opt.bloodRgb[1], opt.bloodRgb[2]);
    gl::Uniform1i(uRainbowGame_, opt.rainbowGame ? 1 : 0);
    gl::Uniform1i(uRainbowSync_, opt.rainbowSync);
    if (opt.rainbowGame) gl::Uniform3fv(uRainbowTable_, 90, &opt.rainbowTable[0][0]);
    gl::Uniform1i(uBloodRows_, int(opt.bloodRowMask));   // (rainbow2: the blood rows in the rainbow)
    gl::Uniform1i(uPcFilter_, opt.pcBilinear ? 1 : 0);
    gl::Uniform1i(uHasRepl_, 0);
    if (opt.grey) {
        for (int i = 0; i < 64 * 3; ++i) sepiaOpt_[i] = float(opt.sepia[i / 3][i % 3]) / 255.0f;
        gl::Uniform3fv(uSepia_, 64, sepiaOpt_);
        sepiaSent_ = sepiaOpt_;
    }
    gl::Uniform1i(uPcCullSign_, 1);   // checked by eye: -1 shows the interiors through the walls
    // PC polygons at alpha 0x7F (kHalfAlpha) blend; everything else writes alpha 1
    gl::Enable(gl::BLEND);
    gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);

    // backgrounds (sky) first without depth writes, then everything else
    // 2: decals (DrawItem::decal) over the opaque pass, depth-tested, no depth writes: overlapping coplanar ones resolve by
    // draw order (the Model 2 sorts polygons); 3: the blended PC polygons (alpha 0x7F), no depth writes
    // perf (2026-10-21): each uniform and texture binding is sent only when its value changes within this draw (the
    // GL state is the same as when everything was sent for every item: far fewer driver calls), and each item's stage
    // and model ranges are looked up once (were once a pass)
    resolved_.assign(items.size(), Resolved{});
    for (size_t i = 0; i < items.size(); ++i) {
        auto gs = stages_.find(items[i].stage);
        if (gs == stages_.end()) continue;
        auto mr = gs->second.models.find(items[i].model->key);
        if (mr == gs->second.models.end()) continue;
        resolved_[i] = {&gs->second, &mr->second};
        if (!gs->second.frameRanges.empty())   // fxanim: a loop's frame of the game's frame counter (frame 0: models)
            if (auto fr = gs->second.frameRanges.find(items[i].model->key); fr != gs->second.frameRanges.end()) {
                const int f = animFrameOf(opt.animFrame + items[i].loopAhead, int(fr->second.size()) + 1);
                if (f > 0) resolved_[i].ranges = &fr->second[size_t(f - 1)];
                static const bool trace = std::getenv("HOTD_FXANIM_TRACE") != nullptr;   // (tests: the loop frame each draw picks)
                if (trace) std::fprintf(stderr, "fxanim: counter %llu model %X frame %d of %zu\n", (unsigned long long)opt.animFrame,
                                        unsigned(items[i].model->key), f, fr->second.size() + 1);
            }

    }
    layItems(items, opt.animFrame, vp);
    // a model with some of it nearer the camera than kClose (by the ball around it): uKeyless 3. HOTD_CLOSE_DEPTH=0: never
    static const bool closeDepth = !std::getenv("HOTD_CLOSE_DEPTH") || std::string(std::getenv("HOTD_CLOSE_DEPTH")) != "0";
    const auto closeBy = [&](const DrawItem& it) {
        constexpr float kClose = 8.0f;
        if (!closeDepth || !it.model || !it.placement) return false;
        static const bool all = std::getenv("HOTD_CLOSE_DEPTH") && std::string(std::getenv("HOTD_CLOSE_DEPTH")) == "all";   // (testing)
        if (all) return true;
        const float *lo = it.model->boundsMin, *hi = it.model->boundsMax, *r = it.placement->rot;
        float c[3], size = 0, away = 0, scale = 0;
        for (int k = 0; k < 3; ++k) {
            c[k] = 0.5f * (lo[k] + hi[k]), size += (hi[k] - lo[k]) * (hi[k] - lo[k]);
            scale = std::max(scale, r[k] * r[k] + r[3 + k] * r[3 + k] + r[6 + k] * r[6 + k]);
        }
        if (size <= 0) return false;
        for (int k = 0; k < 3; ++k) {
            const float at = r[3 * k] * c[0] + r[3 * k + 1] * c[1] + r[3 * k + 2] * c[2] + it.placement->pos[k] - e[k];
            away += at * at;
        }
        const float reach = 0.5f * std::sqrt(size * scale) + kClose;
        return away < reach * reach;
    };
    static const bool shadowOver = std::getenv("HOTD_SHADOW_OVER") != nullptr;   // (testing: the shadows as before, over the feet)
    const bool anyShadow = !shadowOver && std::any_of(items.begin(), items.end(), [](const DrawItem& it) { return it.shadow && !it.background; });
    struct Cache {
        float f[9];
        int n = -1;   // -1: not sent yet in this draw
    };
    enum { kOffset, kRot, kBias, kFloorY, kFloorPull, kPush, kKeyPush, kFade, kRamp, kBodyHue, kFlat, kUV, kShading, kM2Known, kM2Light, kGrey, kHasRepl,
           kClampUV, kSortItem, kHybrid, kKeyless, kSideOnly, kPalOver, kBloodOver, kPcTint, kDissolve, kAlpha, kFrontOnly, kOwnLight, kClipY, kTransp, kPcKeys, kCharMode, kCharSkin, kCharOther, kCharRef, kCharThird, kHair, kSceneSel, kModTint, kMarkColor, kMarkEntry, kBothSides, kSlots };
    Cache cache[kSlots];
    auto changed = [&](int slot, const float* v, int n) {
        Cache& c = cache[slot];
        if (c.n == n && std::memcmp(c.f, v, sizeof(float) * size_t(n)) == 0) return false;
        std::memcpy(c.f, v, sizeof(float) * size_t(n));
        c.n = n;
        ++stateCalls;
        return true;
    };
    auto set1i = [&](int slot, gl::GLint loc, int v) {
        float f;
        std::memcpy(&f, &v, sizeof f);   // (the bits compared)
        if (changed(slot, &f, 1)) gl::Uniform1i(loc, v);
    };
    auto set1f = [&](int slot, gl::GLint loc, float v) { if (changed(slot, &v, 1)) gl::Uniform1f(loc, v); };
    auto set3f = [&](int slot, gl::GLint loc, const float* v) { if (changed(slot, v, 3)) gl::Uniform3f(loc, v[0], v[1], v[2]); };
    // the values sent above, before the passes
    set1i(kGrey, uGrey_, opt.grey ? 1 : 0);
    set1i(kHasRepl, uHasRepl_, 0);
    stateCalls -= 2;
    gl::GLuint unitTex[9] = {0, 0, 0, palAnim_, 0, 0, 0, 0, 0};
    bool unitKnown[9] = {false, false, false, true, false, false, false, false, false};
    // Draw Depth (renderer.h): Arcade Sort, the polygons' sort keys on unit 8
    static const bool sortExact = std::getenv("HOTD_SORT_EXACT") != nullptr;   // debugging: the keys not rounded
    gl::Uniform1i(uSort_, sort ? (sortExact ? 2 : 1) : 0);
    gl::Uniform1f(uHybrid_, band);
    gl::Uniform2f(uProj_, (fa + n) / (fa - n), 2 * fa * n / (fa - n));
    gl::Uniform1f(uBiasScale_, n);
    // earlyz: the keys from the vertex depth (not gl_FragDepth): the item's place is not in the depth, so the passes that
    // write depth draw the items last-first (on a key tie the earlier model, drawn later, wins by LEQUAL), the items
    // past 127 first in list order (they shared place 127: the later one won). Only the arcade items swap places among
    // themselves: the others (PC / pack models: their own depth) keep their places and order (their ties: draw order,
    // e.g. the PC door leaves' shared edge). The keyed draws (arcade sets) use the depth range 0 .. 2^-8 (the vertex
    // shader's comment)
    const bool sortVertex = sort && !sortFragDepth_;
    order_.clear();
    if (sortVertex) {
        auto keyed = [&](size_t i) { return items[i].stage->source == Source::Arcade; };
        orderArcade_.clear();
        for (size_t i = 127; i < items.size(); ++i)
            if (keyed(i)) orderArcade_.push_back(i);
        for (size_t i = std::min<size_t>(items.size(), 127); i-- > 0;)
            if (keyed(i)) orderArcade_.push_back(i);
        size_t k = 0;
        for (size_t i = 0; i < items.size(); ++i) order_.push_back(keyed(i) ? orderArcade_[k++] : i);
    }
    bool keyedRange = false;
    int activeUnit = 0;
    auto bindTex = [&](int unit, gl::GLenum target, gl::GLuint tex) {
        if (unitKnown[unit] && unitTex[unit] == tex) return;
        if (activeUnit != unit) {
            gl::ActiveTexture(gl::TEXTURE0 + gl::GLenum(unit));
            activeUnit = unit;
            ++stateCalls;
        }
        gl::BindTexture(target, tex);
        ++stateCalls;
        unitTex[unit] = tex;
        unitKnown[unit] = true;
    };
    // (sinkfix: members fetched in init, this program's; were statics, the first renderer's program for every renderer)
    const gl::GLint uRamp = uRamp_, uStops = uRampStops_, uBodyHue = uBodyHue_, uPalOver = uPalOver_, uPcTint = uPcTint_, uBloodOver = uBloodOver_;
    int rampStopsSent = -1;
    // Renderer::debugTie / debugIds (debugging): the same for every item; the item's index only when either reads it
    gl::Uniform1f(uTie_, float(debugTie));
    static const bool idTri = std::getenv("HOTD_IDSHOT_TRI") != nullptr;   // debugging: triangles, not items
    gl::Uniform1i(uIdMode_, debugIds ? (idTri ? (std::getenv("HOTD_IDSHOT_TRI")[0] == 'z' ? 3 : 2) : 1) : 0);
    const bool sendItemIndex = debugTie != 0 || debugIds;
    // endfloor: DrawItem::sideOnly items draw only outside the centred 4:3 picture (its half width: 248 / 192 of the
    // half height, the view being hor+)
    gl::Uniform2f(uSideClip_, float(width) * 0.5f, eye ? -1.0f : float(height) * 0.5f * (248.0f / 192.0f));   // (vr: whole)
    const GpuStage* bound = nullptr;
    const GpuSet* setSent = nullptr;   // the set whose light tables are in the uniforms
    int boundSet = -1;
    // prepass (2026-10-27): the opaque pass twice. First depth only (colour writes off, the shader stops after its
    // discards: Renderer's prepassDiscards), the same items, order and state, so the depth buffer ends as the opaque
    // pass leaves it. Then the colours with EQUAL and no depth writes: only the fragments at the final depth are shaded,
    // the last drawn of them wins, as with LEQUAL (alpha 1 in this pass: the later one covers). The early depth test
    // drops the rest before the shader. Not with gl_FragDepth (HOTD_SORT_FRAGDEPTH: no early test) or the debug views
    const bool prepass = depthPrepass() && !(sort && sortFragDepth_) && !bandFrag && !debugIds && debugTie == 0;
    // visfix (user 2026-10-29: the ending's "Goodbye Curien" with walls across the widescreen sides): the neighbouring
    // zones' pieces (sideOnly) only fill what nothing else covers. Drawn in the same passes they stood in front of the
    // zone's own room where a zone swaps a space's dressing (the ending room after the Magician: the fight's panels a
    // few metres from the camera, over the floor and the sky's window). Now they go first, then the depth is cleared and
    // the sky and the zone's items draw over them: they show only where neither drew (the holes they were added for)
    // render5 (the player's list: rooms seen through the doorways at the widescreen sides): the zone first now, its
    // coverage in the alpha (cleared to 0, its pixels write 1) copied to uCover, then the depth cleared and the pieces
    // drawn where the zone drew nothing and the opening does not run on from the 4:3 picture (the fragment shader).
    // Before, a doorway cut by the picture's edge was black inside it and showed the next room beside it
    static const bool vrSideOld = std::getenv("HOTD_VR_SIDE_OLD") != nullptr;   // (vr141: comparisons: under the zone)
    bool hasSide = false;
    for (const DrawItem& it : items)
        hasSide = hasSide || (it.sideOnly && (!eye || vrSideOld));   // (vr141: a VR eye draws them with the zone, clipped: uGameVP)
    static const bool sideOld = std::getenv("HOTD_SIDE_OLD") != nullptr;   // (comparisons: the visfix order, no cover test)
    const bool cover = hasSide && !sideOld && !eye;
    auto clearAlpha = [&](float a) {
        gl::ColorMask(gl::FALSE_, gl::FALSE_, gl::FALSE_, gl::TRUE_);
        gl::ClearColor(0.0f, 0.0f, 0.0f, a);
        gl::Clear(gl::COLOR_BUFFER_BIT);
        gl::ColorMask(gl::TRUE_, gl::TRUE_, gl::TRUE_, gl::TRUE_);
        gl::ClearColor(opt.clear[0], opt.clear[1], opt.clear[2], 1.0f);
    };
    gl::Uniform1i(uSideCover_, 0);
    if (cover) clearAlpha(0.0f);
    const int phases[2] = {cover ? 1 : 0, cover ? 0 : 1};
    for (int pi = hasSide ? 0 : 1; pi < 2; ++pi) {
    const int phase = phases[pi];
    if (cover && phase == 0) {   // the zone is drawn: its coverage for the pieces
        if (coverW_ != width || coverH_ != height) {
            gl::ActiveTexture(gl::TEXTURE0 + 9);
            gl::BindTexture(gl::TEXTURE_2D, coverTex_);
            gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, width, height, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
            coverW_ = width, coverH_ = height;
        }
        gl::ActiveTexture(gl::TEXTURE0 + 9);
        gl::BindTexture(gl::TEXTURE_2D, coverTex_);
        gl::CopyTexSubImage2D(gl::TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
        gl::ActiveTexture(gl::TEXTURE0 + gl::GLenum(activeUnit));
        gl::Uniform1i(uSideCover_, 1);
        gl::DepthMask(gl::TRUE_);
        gl::Clear(gl::DEPTH_BUFFER_BIT);
    }
    if (phase == 1 && hasSide && !cover) {
        gl::DepthMask(gl::TRUE_);
        gl::Clear(gl::DEPTH_BUFFER_BIT);
    }
    for (int step = phase == 0 ? 1 : 0; step < (prepass ? 5 : 4); ++step) {
    const int pass = prepass && step >= 2 ? step - 1 : step;
    const bool shadeAfterPre = prepass && step == 2;   // the opaque pass's colours after the depth-only one
    // the sky models hide each other by depth (Chapter 1: the mountain band 0x608 lies inside the cloud cylinder 0xA29;
    // drawn in list order without depth the clouds covered the mountains), then the depth is cleared for the scene
    if (pass == 1 && !shadeAfterPre) gl::Clear(gl::DEPTH_BUFFER_BIT);
    if (prepass && step == 1) {
        gl::ColorMask(gl::FALSE_, gl::FALSE_, gl::FALSE_, gl::FALSE_);
        gl::Uniform1i(uPrepass_, 1);
    } else if (shadeAfterPre) {
        gl::ColorMask(gl::TRUE_, gl::TRUE_, gl::TRUE_, gl::TRUE_);
        gl::Uniform1i(uPrepass_, 0);
        gl::DepthFunc(gl::EQUAL);
    } else if (prepass && step == 3) {
        gl::DepthFunc(gl::LEQUAL);
    }
    gl::DepthMask(pass <= 1 && !shadeAfterPre ? gl::TRUE_ : gl::FALSE_);
    set1i(kClampUV, uClampUV_, pass == 0 ? 1 : 0);
    // a creature's feet dip a little below the floor its shadow lies on, so the shadow went over them (HOTD1's black shoes
    // hid it, HOTD2's brown boots did not: user 2026-12-28): the opaque pass in three, the world, the shadows (no depth
    // writes), the creatures over them
    const int layers = pass == 1 && anyShadow ? 3 : 1;
    for (int layer = 0; layer < layers; ++layer) {
    const bool depthOnly = prepass && !shadeAfterPre;
    if (layers == 3 && layer == 1) {
        if (depthOnly) continue;
        gl::DepthMask(gl::FALSE_);
        if (shadeAfterPre) gl::DepthFunc(gl::LEQUAL);
    } else if (layers == 3 && layer == 2 && !depthOnly) {
        gl::DepthMask(shadeAfterPre ? gl::FALSE_ : gl::TRUE_);
        if (shadeAfterPre) gl::DepthFunc(gl::EQUAL);
    }
    for (size_t io = 0; io < items.size(); ++io) {
        const size_t ii = sortVertex && pass <= 1 ? order_[io] : io;
        const DrawItem& it = items[ii];
        if (it.background != (pass == 0)) continue;
        if (layers == 3 && layer != (it.shadow ? 1 : it.vrBody != 0 && (it.vrKind == 1 || it.vrKind == 4) ? 2 : 0)) continue;
        if (hasSide && it.sideOnly != (phase == 0)) continue;
        if (it.around && !eye) continue;   // (vr3: a VR eye's piece outside the game camera's view; never in a flat picture)
        // (GitHub #103: PC models fading out are no longer blended: the fade darkens, see the PC branch of the shader.) Arcade
        // Sort: the arcade decals in the opaque pass, in their list order (their polygons' sort keys place them)
        const bool late = (it.decal && !(sort && it.stage->source == Source::Arcade && !it.keyless));
        const bool under = it.shadow && anyShadow;   // (drawn with the opaque pass, above)
        if ((pass == 1 && late && !under) || (pass == 2 && (!late || under))) continue;
        if (!resolved_[ii].g) continue;
        const GpuStage& g = *resolved_[ii].g;
        if (&g != bound) {
            gl::BindVertexArray(g.vao);
            ++stateCalls;
            if (sort || band > 0.0f || !g.modelDepth.empty()) bindTex(8, gl::TEXTURE_BUFFER, g.sortTex);
            bound = &g;
            boundSet = -1;
        }
        // bossopt: a pack's afterimage in HOTD2's look: its colour by its age and phase, gone when HOTD2's would be
        float modTint[3] = {-1.0f, -1.0f, -1.0f};
        if (it.afterimageAge >= 0 && g.afterimageHotd2.count(it.model->key)) {
            float custom[3];
            const bool hasCustom = it.afterimageColor != 0;
            if (hasCustom)
                for (int c = 0; c < 3; ++c) custom[c] = float((it.afterimageColor >> (5 * c)) & 31) / 31.0f;
            const AfterimageLook look = hotd2Afterimage(it.afterimageAge, it.afterimagePhase, hasCustom ? custom : nullptr);
            if (!look.draw) continue;
            for (int c = 0; c < 3; ++c) modTint[c] = look.rgb[c];
        }
        const std::vector<Range>& itemRanges = *resolved_[ii].ranges;
        // (the item's uniforms only when one of its ranges is drawn in this pass, as before: they were sent and then
        // nothing drawn, which left the same state for the next item)
        set3f(kOffset, uOffset_, it.placement->pos);
        if (changed(kRot, it.placement->rot, 9)) gl::UniformMatrix3fv(uRot_, 1, gl::TRUE_, it.placement->rot);   // row-major
        // flicker (2026-12-17): the PC models draw by their plain per-pixel depth (no sort keys): two surfaces of different items that lie in one
        // plane (the two leaves of Chapter 1's double doors overlap at the seam) tie to rounding, so the winner flipped from
        // frame to frame as the camera moved. Each item is nudged a hair nearer than the one drawn before it (2e-7 of the
        // clip depth a step, under a decal layer's 1e-5): ties go to the later draw, as the Model 2's priority sort does
        const float tieBias = (it.stage->source == Source::PC && !it.pcKeyed && !noTieBreak_) ? 2e-7f * float(std::min<size_t>(ii, 32)) : 0.0f;
        set1f(kBias, uDepthBias_, it.depthBias + tieBias);
        // depthopt (2026-10-27): a mod's items in their own depth mode (mod.ini depth =; GpuStage::modelDepth), not in
        // the viewer's Free Cam (per pixel there anyway). Under Arcade Sort a "buffer" item reads no sort keys (its
        // depth from its own z, in the sort's depth scale: the arcade polygons around it keep their order); under the
        // Depth Buffer a "sort" item takes its polygons' keys whole (an unlimited key band), a "buffer" one no band
        int itemMode = -1;
        if (!g.modelDepth.empty() && (!cam.perPixelDepth || cam.keyBand >= 0.0f))   // (vrnull: the VR eyes keep them)
            if (auto md = g.modelDepth.find(it.model->key); md != g.modelDepth.end()) itemMode = md->second;
        const float itemBand = it.keyless ? 0.0f : sort || itemMode < 0 ? band : itemMode == kArcadeSort ? 1e6f : 0.0f;   // (mixmodels: keyless)
        set1i(kKeyless, uKeyless_, !sort ? 0 : itemMode == kDepthBuffer ? (sortFragDepth_ && closeBy(it) ? 3 : 2) : itemMode == kHeadsKeyless || it.keyless ? 1 : 0);   // (srclook: 2 a mod's item per pixel)
        set1i(kPcKeys, uPcKeys_, it.pcKeyed ? 1 : it.keyless ? 2 : 0);   // (mixmodels)
        set1f(kHybrid, uHybrid_, itemBand);
        if (sort || itemBand > 0.0f) set1i(kSortItem, uSortItem_, int(std::min<size_t>(ii, 127)));
        set1f(kFloorY, uFloorY_, it.floorY);
        set1i(kFloorPull, uFloorPull_, int(it.floorPull));
        set1f(kPush, uPush_, it.push);
        set1f(kKeyPush, uKeyPush_, sort && it.rigCount >= 0 ? it.push : 0.0f);
        set1f(kFade, uFade_, it.fade);
        set1f(kDissolve, uDissolve_, it.dissolve);   // (vr141)
        set1f(kAlpha, uAlpha_, it.blendAll ? -it.alpha : it.alpha);   // (h2body)
        set1i(kOwnLight, uOwnLight_, it.ownLight ? 1 : 0);
        set1i(kFrontOnly, uFrontOnly_, !g.frontOnly.empty() && g.frontOnly.count(it.model->key) ? 1 : 0);
        set1f(kClipY, uClipY_, it.clipY);   // (h2play)
        set1i(kSideOnly, uSideOnly_, it.sideOnly ? 1 : 0);
        set1i(kBothSides, uCull_, opt.cull && !it.bothSides ? 1 : 0);
        set1i(kRamp, uRamp, it.ramp >= 0 && it.ramp < 2 ? it.ramp : -1);
        set1f(kBodyHue, uBodyHue, it.bloodHue);   // cosmods
        {   // blood marks
            float mark[4] = {0, 0, 0, 0};
            if (it.markHue >= 0.0f && bloodMarkColor(it.markHue, opt.rainbow, opt.rainbowPhase, opt.rainbowGame ? opt.rainbowTable : nullptr, mark))
                mark[3] = 1.0f;
            if (it.charBlood >= 0) {   // creator2: a custom character's own blood: his wounds, the Magician's scar
                for (int c = 0; c < 3; ++c) mark[c] = float(it.charBlood >> (16 - 8 * c) & 255) / 255.0f;
                mark[3] = 2.0f + it.charRefBlood;
            }
            if (changed(kMarkColor, mark, 4)) gl::Uniform4f(uMarkColor_, mark[0], mark[1], mark[2], mark[3]);
            set1i(kMarkEntry, uMarkEntry_, mark[3] > 0 ? it.markEntry + 1 : 0);
        }
        set1i(kPalOver, uPalOver, int(it.palOver));   // (v1.3.1)
        set1i(kBloodOver, uBloodOver, int(it.bloodEntry));
        set1i(kPcTint, uPcTint, int(it.pcTint));
        set1i(kCharMode, uCharMode_, int(it.charMode));   // (charmaker)
        set1i(kSceneSel, uSceneSel_, int(it.sceneLight));   // (recap)
        set3f(kModTint, uModTint_, modTint);   // (bossopt)
        if (it.charMode != 0) {
            const float s[3] = {float((it.charSkin >> 16) & 255) / 255.0f, float((it.charSkin >> 8) & 255) / 255.0f, float(it.charSkin & 255) / 255.0f};
            const float o[3] = {float((it.charOther >> 16) & 255) / 255.0f, float((it.charOther >> 8) & 255) / 255.0f, float(it.charOther & 255) / 255.0f};
            set3f(kCharSkin, uCharSkin_, s);
            set3f(kCharOther, uCharOther_, o);
            const float rf[3] = {it.charRefSkin > 0 ? it.charRefSkin : 0.5f, it.charRefOther > 0 ? it.charRefOther : 0.5f, float(it.charKind)};
            set3f(kCharRef, uCharRef_, rf);
            const float th[4] = {float((it.charThird >> 16) & 255) / 255.0f, float((it.charThird >> 8) & 255) / 255.0f, float(it.charThird & 255) / 255.0f, it.charThird == -2 ? -1.0f : it.charThird < 0 ? 0.0f : it.charRefThird > 0 ? it.charRefThird : 1.0f};
            if (changed(kCharThird, th, 4)) gl::Uniform4f(uCharThird_, th[0], th[1], th[2], th[3]);
            float hair[4] = {0, 0, 0, 0};   // (hairstrands: a head of the game's own, 1 / -1: a pack's head with classes by texel, for a beard, alpha 250)
            if ((it.charKind & 47) == 47) hair[0] = strandsOf_ ? 1.0f : 0.0f, hair[3] = -1;
            if ((it.charKind & 7) == 2 && strandsOf_) {
                float r2 = 0;
                for (int c = 0; c < 3; ++c) {
                    hair[c] = (it.model->boundsMin[c] + it.model->boundsMax[c]) / 2;
                    r2 = std::max(r2, (it.model->boundsMax[c] - it.model->boundsMin[c]) / 2);
                }
                hair[3] = r2 > 0 ? 1 / r2 : 0;
            }
            if (changed(kHair, hair, 4)) gl::Uniform4f(uHair_, hair[0], hair[1], hair[2], hair[3]);
        }
        if (it.ramp >= 0 && it.ramp < 2 && rampStopsSent != it.ramp) {
            gl::Uniform3fv(uStops, 5, &rampStops[it.ramp][0][0]);
            rampStopsSent = it.ramp;
            ++stateCalls;
        }
        if (it.stage->source == Source::Arcade) {   // srcbright: this model's own source_light = / brightness =
            std::array<float, 3> sl = srcLightDefault_;
            if (!g.sourceLight.empty())
                if (auto q = g.sourceLight.find(it.model->key); q != g.sourceLight.end())
                    for (int c = 0; c < 3; ++c)
                        if (q->second[size_t(c)] >= 0.0f) sl[size_t(c)] = q->second[size_t(c)];
            if (sl != srcLightSent_) {
                gl::Uniform3f(uSrcLight_, sl[0], sl[1], sl[2]);
                srcLightSent_ = sl;
                ++stateCalls;
            }
        }
        // (bossopt: a pack model with flat = hit keeps only the bosses' white hit flash, entry 7: flatKept)
        set1i(kFlat, uFlat_, it.stage->source == Source::Arcade && it.flat < 1024 && flatKept(it.flat, g.flatHitOnly.count(it.model->key) != 0) ? int(it.flat) : -1);
        if (sendItemIndex) {
            gl::Uniform1i(uTieItem_, int(ii) + debugIdBias);
            ++stateCalls;
        }
        if (debugIds && ii >= debugNames.size()) {
            debugNames.resize(items.size());
            debugStable.resize(items.size());
            debugGroup.resize(items.size());
            for (size_t k = 0; k < items.size(); ++k) {
                char sb[128];
                std::snprintf(sb, sizeof sb, "%s %#x %s plc %#x%s", items[k].stage->source == Source::PC ? "pc" : "arcade",
                              items[k].model->key, items[k].model->name.c_str(), items[k].placement->id, items[k].decal ? " decal" : "");
                debugStable[k] = sb;
                debugGroup[k] = (uint64_t(items[k].placement->id) << 1) | (items[k].stage->source == Source::PC ? 1u : 0u);
                if (debugGroup[k] == 0) debugGroup[k] = 1;
                char b[160];
                std::snprintf(b, sizeof b, "%s %#x (%s) placement %#x at %.1f %.1f %.1f variant %d fade %.2f%s%s", items[k].stage->source == Source::PC ? "pc" : "arcade",
                              items[k].model->key, items[k].model->name.c_str(), items[k].placement->id, items[k].placement->pos[0],
                              items[k].placement->pos[1], items[k].placement->pos[2], items[k].variant, items[k].fade,
                              items[k].decal ? " decal" : "", items[k].background ? " background" : "");
                debugNames[k] = b;
            }
        }
        {
            auto sc = it.stage->source == Source::Arcade && !uvScroll_.empty() ? uvScroll_.find(it.model->key) : uvScroll_.end();
            const bool on = sc != uvScroll_.end();
            const float uv[3] = {on ? sc->second[0] : 0.0f, on ? sc->second[1] : 0.0f, on ? 1.0f : 0.0f};
            if (changed(kUV, uv, 3)) gl::Uniform3f(uUVScroll_, uv[0], uv[1], uv[2]);
        }
        for (const Range& rg : itemRanges) {
            if (rg.variant >= 0 && rg.variant != it.variant) continue;
            if (debugIds && debugIdBias > 0 && rg.blend) continue;   // flicker: the id picture has the solid geometry only (a see-through overlay would hide what flickers under it)
            if (pass > 0 && rg.blend != (pass == 3)) continue;
            // a mesh for every set (textureSet -1, arcade): the item's variant, else the model's preferred one
            const int set = rg.set >= 0 ? rg.set : it.variant >= 0 ? it.variant : std::max(it.model->preferredVariant, 0);
            if (set != boundSet && set >= 0 && set < int(g.sets.size())) {
                const GpuSet& s = g.sets[size_t(set)];
                set1i(kShading, uShading_, s.shading == Shading::Model2Indexed ? 1 : 0);
                if (opt.transpAuto)   // (mixmodels: Mixed, Transparency Auto: the PC pages Clean Edges, the arcade sets Dithered)
                    set1i(kTransp, uTransp_, s.shading == Shading::DirectRgba ? 1 : 2);
                if (const bool keyed = sortVertex && ((s.shading == Shading::Model2Indexed && !it.keyless) || it.pcKeyed); keyed != keyedRange) {
                    gl::DepthRange(0.0, keyed ? 1.0 / 256.0 : 1.0);
                    keyedRange = keyed;
                    ++stateCalls;
                }
                set1i(kM2Known, uM2Known_, s.lightKnown ? 1 : 0);
                set3f(kM2Light, uM2Light_, s.lightDir);
                if (setSent != &s) {   // (constant per set)
                    gl::Uniform1fv(uM2Diffuse_, 32, s.diffuse);
                    gl::Uniform1fv(uM2Ambient_, 32, s.ambient);
                    gl::Uniform1fv(uM2SpecScale_, 32, s.specScale);
                    gl::Uniform1fv(uM2SpecCtl_, 32, s.specCtl);
                    setSent = &s;
                    stateCalls += 4;
                }
                // PC grey look: the brown pages replace the shader's sepia mapping (TextureSet::layersBrown)
                const bool brown = opt.grey && s.layersBrown != 0;
                bindTex(0, gl::TEXTURE_2D_ARRAY, brown ? s.layersBrown : s.layers);
                set1i(kGrey, uGrey_, opt.grey && !brown ? 1 : 0);
                // h2look: pack pictures on a brown set take its own ramp (BROWN.PAL), not the arcade's sepia: the pages'
                // look (the HOTD2 models were drawn red-brown beside the PC's yellow-brown people)
                if (opt.grey) {
                    const float* want = brown && s.brownRamp.size() == 64 * 3 ? s.brownRamp.data() : sepiaOpt_;
                    if (want != sepiaSent_) {
                        gl::Uniform3fv(uSepia_, 64, want);
                        sepiaSent_ = want;
                        ++stateCalls;
                    }
                }
                if (s.shading == Shading::DirectRgba) {
                    // PC: THOTD.EXE's Direct3D driver (0x583A67) sets D3DRENDERSTATE_TEXTUREMAG / MIN to LINEAR with the
                    // driver dialog's bilinear option (0x12E8C4C, default 1), else NEAREST; no mip levels. Its software
                    // (DirectDraw) driver, the default without "d3d" on the command line (0x563440), is point-sampled
                    // (PC harness screenshots). pcd3d (#79): Video > PC Renderer picks (pcBilinear = Direct3D)
                    const gl::GLint f = opt.pcBilinear ? gl::GLint(gl::LINEAR) : gl::GLint(gl::NEAREST);
                    gl::GLint& was = brown ? s.filterBrown : s.filterLayers;   // (perf: set once, it stays on the texture)
                    if (was != f) {
                        if (activeUnit != 0) {
                            gl::ActiveTexture(gl::TEXTURE0);
                            activeUnit = 0;
                        }
                        gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MIN_FILTER, f);
                        gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MAG_FILTER, f);
                        was = f;
                        stateCalls += 2;
                    }
                }
                if (s.luma) {
                    bindTex(1, gl::TEXTURE_2D, s.luma);
                    bindTex(2, gl::TEXTURE_2D, s.xlat);
                    bindTex(4, gl::TEXTURE_2D, s.pal);
                } else if (!unitKnown[1]) {   // compat: never an empty unit under a live sampler (makeSpareTextures)
                    bindTex(1, gl::TEXTURE_2D, spareFloat_);
                    bindTex(2, gl::TEXTURE_2D, spareFloat_);
                    bindTex(4, gl::TEXTURE_2D, spareUint_);
                }
                set1i(kHasRepl, uHasRepl_, s.replMap ? 1 : 0);   // texture packs (assets/mods.h)
                if (s.replMap) {
                    bindTex(5, gl::TEXTURE_2D, s.replMap);
                    bindTex(6, gl::TEXTURE_2D_ARRAY, g.replAtlas);
                    bindTex(7, gl::TEXTURE_2D, s.replRef ? s.replRef : s.replMap);   // (PC: no references, never read)
                } else {   // compat: the spare textures (no texture pack; read only with uHasRepl)
                    bindTex(5, gl::TEXTURE_2D, spareUint_);
                    bindTex(6, gl::TEXTURE_2D_ARRAY, spareArray_);
                    bindTex(7, gl::TEXTURE_2D, spareUint_);
                }
                boundSet = set;
            }
            if (!altXlat_.empty() && set >= 0 && set < int(g.sets.size()) && g.sets[size_t(set)].luma) {   // creator: this item's own colour table
                const auto alt = it.altXlat ? altXlat_.find(it.altXlat) : altXlat_.end();
                bindTex(2, gl::TEXTURE_2D, alt != altXlat_.end() ? alt->second : g.sets[size_t(set)].xlat);
            }
            if (set >= 0 && set < int(g.sets.size())) {   // the item's own light (DrawItem::light), else the set's
                const float* lv = it.hasLight ? it.light : g.sets[size_t(set)].lightDir;
                set3f(kM2Light, uM2Light_, lv);
            }
            gl::GLint first = rg.first;
            gl::GLsizei count = rg.count;
            if (it.rigCount >= 0 || it.rigShown >= 0)   // creator: a part of a mixed rig (updateRigParts); a rig's shown triangles
                if (const auto pq = g.rigParts.find(it.model->key); pq != g.rigParts.end()) {
                    const size_t a = it.rigShown >= 0 ? 0 : size_t(it.rigFirst), b = it.rigShown >= 0 ? size_t(it.rigShown) : a + size_t(it.rigCount);
                    if (!rg.blend && !rg.add) first += gl::GLint(a * 3), count = gl::GLsizei((b - a) * 3);
                    else if (const auto& n = pq->second.before[rg.add ? 1 : 0]; b < n.size()) first += gl::GLint(n[a]), count = gl::GLsizei(n[b] - n[a]);
                    if (count <= 0) continue;
                }
            if (rg.add) {   // rigfix (additive): added onto what is behind (its texels by their alpha), then as before
                gl::BlendFunc(gl::SRC_ALPHA, gl::ONE);
                gl::Uniform1i(uAdd_, 1);
                gl::DrawArrays(gl::TRIANGLES, first, count);
                gl::Uniform1i(uAdd_, 0);
                gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);
            } else {
                gl::DrawArrays(gl::TRIANGLES, first, count);
            }
            ++drawCalls;
            triangles += uint64_t(count) / 3;
        }
    }
    }
    }
    }
    if (activeUnit != 0)
        gl::ActiveTexture(gl::TEXTURE0);
    if (cover) clearAlpha(1.0f);   // (render5: the alpha as before for what reads the picture)
    if (keyedRange) gl::DepthRange(0.0, 1.0);
    gl::DepthMask(gl::TRUE_);
    gl::Disable(gl::BLEND);
    gl::BindVertexArray(0);
}

std::vector<uint8_t> Renderer::readBack(int width, int height)
{
    std::vector<uint8_t> px(size_t(width) * height * 3), rows(px.size());
    gl::PixelStorei(gl::PACK_ALIGNMENT, 1);
    gl::ReadPixels(0, 0, width, height, gl::RGB, gl::UNSIGNED_BYTE, px.data());
    for (int y = 0; y < height; ++y)   // GL rows are bottom-up
        std::copy_n(px.begin() + ptrdiff_t(size_t(height - 1 - y) * width * 3), size_t(width) * 3,
                    rows.begin() + ptrdiff_t(size_t(y) * width * 3));
    return rows;
}

std::vector<uint8_t> Renderer::drawToImage(const std::vector<DrawItem>& items, const Camera& cam, int width, int height,
                                           const RenderOptions& opt)
{
    gl::GLuint fbo, color, depth;
    gl::GenFramebuffers(1, &fbo);
    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo);
    gl::GenTextures(1, &color);
    gl::BindTexture(gl::TEXTURE_2D, color);
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, width, height, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
    gl::FramebufferTexture2D(gl::FRAMEBUFFER, gl::COLOR_ATTACHMENT0, gl::TEXTURE_2D, color, 0);
    gl::GenRenderbuffers(1, &depth);
    gl::BindRenderbuffer(gl::RENDERBUFFER, depth);
    gl::RenderbufferStorage(gl::RENDERBUFFER, gl::DEPTH_COMPONENT24, width, height);
    gl::FramebufferRenderbuffer(gl::FRAMEBUFFER, gl::DEPTH_ATTACHMENT, gl::RENDERBUFFER, depth);
    std::vector<uint8_t> out;
    if (gl::CheckFramebufferStatus(gl::FRAMEBUFFER) == gl::FRAMEBUFFER_COMPLETE) {
        draw(items, cam, width, height, opt);
        out = readBack(width, height);
    }
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
    gl::DeleteRenderbuffers(1, &depth);
    gl::DeleteTextures(1, &color);
    gl::DeleteFramebuffers(1, &fbo);
    return out;
}

} // namespace hotd

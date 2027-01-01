// Custom HUDs, the drawing side (hud.h "hudmods", game/hud_mods.h): the sprites a mod has a picture or a style for are
// found among the sprites the game placed this frame (Runtime::pcCells, the same record the PC models draw from), taken
// out of the 2D layer (arcade models: their tile cells cut; PC models: skipped) and drawn as one quad each, from the
// mod's PNG or the original's own art with the style's tint, offset, scale and anchor. Draw-only: nothing here writes
// game state, so scores, rounds and online sync cannot change.
#include "game/hotd2magician.h"
#include "game/hud.h"

#include "assets/pc_loader.h"
#include "assets/sprites_arcade.h"
#include "game/cosmods.h"
#include "game/hud_priv_layer.h"
#include "game/pack_blood.h"
#include "render/gl.h"
#include "render/gl_backend.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace hotd::game {

using G = A::G;

namespace {

constexpr uint32_t kTileRam = 0x1000000, kCharRam = 0x1080000, kPalShadow = 0x515CA0;
constexpr int kSprites = 0x276;
#include "assets/sprite_map_pc.inc"

uint16_t rd16(const uint8_t* p, size_t o) { return uint16_t(p[o] | p[o + 1] << 8); }

// the arcade sprite's whole cell box as RGBA (the game's art through the private layer; the picture a mod's PNG replaces)
bool arcadeBox(port::Mem& mem, uint32_t spr, int& w, int& h, std::vector<uint8_t>& out)
{
    static PrivLayer l;
    l.reset();
    if (spr >= uint32_t(kSprites) || !l.put(mem, spr, 0, 0))
        return false;
    const uint32_t lay = mem.u32(0xA6590 + spr * 12 + 8);
    w = mem.at<uint16_t>(lay) * 8, h = mem.at<uint16_t>(lay + 2) * 8;
    std::vector<uint8_t> full;
    const int W = assets::Arcade2D::kWidth, H = assets::Arcade2D::kHeight;
    if (w <= 0 || h <= 0 || w > W || h > H || !assets::Arcade2D::compose(l.tiles.data(), l.chars.data(), l.pal.data(), true, full))
        return false;
    out.assign(size_t(w) * size_t(h) * 4, 0);
    for (int y = 0; y < h; ++y)
        std::memcpy(&out[size_t(y) * size_t(w) * 4], &full[size_t(y) * size_t(W) * 4], size_t(w) * 4);
    return true;
}

} // namespace

void Hud::modDropTextures()
{
    for (auto& [key, t] : modTex_)
        if (t.tex)
            gl::DeleteTextures(1, &t.tex);
    modTex_.clear();
    seatTexColour_.clear();
}

// per frame (draw, drawUnder): the placed sprites a mod has something for
void Hud::modsPrepare(const Runtime& rt)
{
    hudmods::sync();
    const hudmods::Registry& reg = hudmods::registry();
    modModel_ = pc2D(rt) ? hudmods::kPc : hudmods::kArcade;
    if (reg.version() != modVersion_) {
        modVersion_ = reg.version();
        modDropTextures();
        for (auto& a : seatLabel_) for (auto& b : a) for (SeatImg& c : b) c = SeatImg();   // (the 4P labels / Rogan-G labels cut from the old art)
        for (auto& a : lookLabel_) for (SeatImg& c : a) c = SeatImg();
        for (int m = 0; m < 2; ++m) {
            modBy_[m].assign(size_t(kSprites), nullptr);
            for (uint32_t s = 0; s < uint32_t(kSprites); ++s)
                modBy_[m][s] = reg.find(m, hudmods::spriteId(s));
        }
    }
    if (modModel_ == hudmods::kPc && pcSprites_.loaded())
        modPcOverrides(rt);
    modPlaced_.clear();
    if (!modCell_.empty())
        std::fill(modCell_.begin(), modCell_.end(), uint8_t(0));
    if (!reg.any() || (modModel_ == hudmods::kPc && !pcSprites_.loaded()))
        return;
    port::Mem& mem = rt.mem;
    const uint8_t* tiles = mem.mapped(kTileRam) ? mem.ptr(kTileRam) : nullptr;
    if (modModel_ == hudmods::kArcade && (!tiles || !mem.mapped(kCharRam)))
        return;
    if (modCell_.size() != size_t(4 * Runtime::kPcRows * 64))
        modCell_.assign(size_t(4 * Runtime::kPcRows * 64), 0);
    const std::vector<const hudmods::Element*>& by = modBy_[modModel_];
    const int16_t mode = mem.at<int16_t>(G::game_mode);
    const bool inGame = mode == 4 || mode == 5;
    for (int l = 0; l < 4; ++l) {
        int hs = 0, vs = 0;
        if (tiles) {
            const uint16_t vr = rd16(tiles, 0xA008 + 2u * unsigned(l));
            if (vr & 0x8000)
                continue;
            hs = rd16(tiles, 0xA000 + 2u * unsigned(l)) & 0x1FF, vs = vr & 0x1FF;
        }
        for (int cy = 0; cy < Runtime::kPcRows; ++cy)
            for (int cx = 0; cx < 64; ++cx) {
                const size_t ci = size_t((l * Runtime::kPcRows + cy) * 64 + cx);
                const uint32_t v = rt.pcCells[ci], spr = v & 0xFFFF;
                if (!v || spr >= uint32_t(kSprites) || !by[spr])
                    continue;
                if (modModel_ == hudmods::kPc) {
                    // as drawPc2D: no PC picture of its own, the start prompt in a game (the PC's is empty) and the RELOAD
                    // hint line are not drawn by the PC, so a mod's picture does not appear for them either
                    if (!kArcadeToPcSprite[spr])
                        continue;
                    if (inGame && (spr == 0x40 || (mem.mapped(0xCA700) && spr == mem.u32(0xCA700 + rt.text_region() * 4))))
                        continue;
                }
                const uint32_t lay = mem.u32(0xA6590 + spr * 12 + 8);   // its layout: u16 w, u16 h, w x h cells
                if (lay == 0 || !mem.mapped(lay))
                    continue;
                const int w = mem.at<uint16_t>(lay), h = mem.at<uint16_t>(lay + 2);
                const uint32_t clip = rt.pcClip[ci];
                const int skipL = clip ? int(clip & 0xFF) : 0, skipT = clip ? int(clip >> 8 & 0xFF) : 0,
                          cw = clip ? int(clip >> 16 & 0xFF) : w, ch = clip ? int(clip >> 24) : h;
                // the place on the screen (as drawPc2D / spanishCut), the window mask at its first cell
                int sx = (cx * 8 - hs) & 511, sy = (cy * 8 - vs) & 511;
                if (sx >= 496) sx -= 512;
                if (sy >= 384) sy -= 512;
                if (tiles && sy >= 0 && sx >= 0) {
                    const int mx = sx >> 3;
                    const size_t line = (l < 2 ? 0xC000u : 0xD000u) + size_t(sy) * 8 + size_t(mx >> 4) * 2;
                    if ((((rd16(tiles, line) >> (15 - (mx & 15))) & 1) != 0) != ((l & 1) != 0))
                        continue;
                }
                if (modModel_ == hudmods::kArcade) {
                    // only the sprites over the 3D (the cells' priority bit): the ones under it stay as drawn
                    int pri = -1;
                    for (int j = 0; j < ch && pri < 0; ++j)
                        for (int i = 0; i < cw && pri < 0; ++i) {
                            const int x = cx + i, y = cy + j;
                            if (x >= 64 || y >= 64)
                                continue;
                            const uint16_t word = rd16(tiles, size_t(l) * 0x2000 + size_t(y) * 0x80 + size_t(x) * 2);
                            if (word)
                                pri = word >> 15;
                        }
                    if (pri != 1)
                        continue;
                }
                ModPlaced p;
                p.layer = l, p.x = sx, p.y = sy, p.ci = int(ci), p.sprite = spr, p.clip = clip, p.w = w, p.h = h;
                p.side = anchorEdges && !rt.clear.active ? rt.cellSide[ci] : uint8_t(0);
                p.el = by[spr];
                modPlaced_.push_back(p);
                modCell_[ci] = 1;
            }
    }
}

// arcade models: the tiles without the cells of the placed sprites a mod replaces (their quads come after the layer)
const uint8_t* Hud::modCut(const Runtime& rt, const uint8_t* tiles)
{
    if (!tiles || modPlaced_.empty() || modModel_ != hudmods::kArcade)
        return tiles;
    port::Mem& mem = rt.mem;
    tilesMod_.assign(tiles, tiles + 0x10000);
    std::vector<uint16_t> bases;   // (the placed pieces' first tiles: a flame over its bowl leaves its own in the bowl's empty cells, a speck by the last lamp: user 2026-12-28)
    for (int pass = 0; pass < 2; ++pass)
    for (const ModPlaced& p : modPlaced_) {
        const int cx = p.ci % 64, cy = (p.ci / 64) % Runtime::kPcRows;
        const int skipL = p.clip ? int(p.clip & 0xFF) : 0, skipT = p.clip ? int(p.clip >> 8 & 0xFF) : 0,
                  cw = p.clip ? int(p.clip >> 16 & 0xFF) : p.w, ch = p.clip ? int(p.clip >> 24) : p.h;
        const uint32_t lay = mem.u32(0xA6590 + p.sprite * 12 + 8);
        auto layoutAt = [&](int i, int j) { return mem.at<uint16_t>(lay + 4 + uint32_t((skipT + j) * p.w + skipL + i) * 2); };
        auto at = [&](int x, int y) { return size_t(p.layer) * 0x2000 + size_t(y) * 0x80 + size_t(x) * 2; };
        // srclook (2026-12-20, ENGINE2.md #6: the specks by the HOTD2 pack's bullets, "1P" and torch bases): sprite_place /
        // sprite_draw_anim (0x17D80 / 0x17E40) write a layout's 0 cells too, as the bank's first tile (base + 0), which
        // has art (the bullet's cap, a stroke of the "1"). Those cells are the piece's own: cut when they hold exactly
        // that word (the base from a cell with a layout word; a tinted draw, which skips them, leaves other content there)
        int base = -1, most = 0;
        std::map<int, int> votes;   // (the most cells': a flame drawn over the first of a bowl's gave a wrong one)
        for (int j = 0; j < ch; ++j)
            for (int i = 0; i < cw; ++i) {
                const int x = cx + i, y = cy + j;
                if (x >= 64 || y >= 64 || skipL + i >= p.w || skipT + j >= p.h || layoutAt(i, j) == 0) continue;
                const size_t o = at(x, y);
                if (const uint16_t word = uint16_t(tiles[o] | tiles[o + 1] << 8))
                    if (const int b = uint16_t(word - layoutAt(i, j)), n = ++votes[b]; n > most) base = b, most = n;
            }
        if (pass == 0) {
            if (base >= 0) bases.push_back(uint16_t(base));
            continue;
        }
        for (int j = 0; j < ch; ++j)
            for (int i = 0; i < cw; ++i) {
                const int x = cx + i, y = cy + j;
                if (x >= 64 || y >= 64 || skipL + i >= p.w || skipT + j >= p.h)
                    continue;
                const size_t o = at(x, y);
                if (layoutAt(i, j) == 0 && std::find(bases.begin(), bases.end(), uint16_t(tiles[o] | tiles[o + 1] << 8)) == bases.end())
                    continue;
                tilesMod_[o] = tilesMod_[o + 1] = 0;
            }
    }
    return tilesMod_.data();
}

// PC models: the p<hex> pictures (the PC's own pieces without an arcade sprite: its score digits and labels, and every
// sprite by its PC id) put under their sprite ids, resampled to the original's size (the PC's 2D is a 640 x 480 canvas)
void Hud::modPcOverrides(const Runtime&)
{
    const hudmods::Registry& reg = hudmods::registry();
    if (modPcVersion_ == reg.version())
        return;
    modPcVersion_ = reg.version();
    for (const int id : modPcIds_)
        pcSprites_.removeImage(id);
    modPcIds_.clear();
    for (const auto& [id, el] : reg.all(hudmods::kPc)) {
        int pid = 0;
        if (!hudmods::parsePcSpriteId(id, pid) || pid <= 0)
            continue;
        const int w = pcSprites_.width(pid), h = pcSprites_.height(pid);
        if (w <= 0 || h <= 0)
            continue;
        const hudmods::Style& st = el.style;
        const int tw = std::max(1, int(std::lround(float(w) * st.scale))), th = std::max(1, int(std::lround(float(h) * st.scale)));
        std::vector<uint8_t> px;
        if (el.image)
            px = hudmods::resample(*el.image, tw, th);
        else {
            hudmods::Image orig;
            orig.w = w, orig.h = h, orig.rgba = pcSprites_.image(pid);
            px = hudmods::resample(orig, tw, th);
        }
        if (px.empty())
            continue;
        if (st.hide)
            std::fill(px.begin(), px.end(), uint8_t(0));
        hudmods::tintRgba(px, st);
        const int ox = int(std::lround(st.dx * 1.25f)) - (tw - w) / 2, oy = int(std::lround(st.dy * 1.25f)) - (th - h) / 2;
        pcSprites_.addImage(pid, tw, th, std::move(px), ox, oy, true);   // (srclook: its soft texels stay see-through over the 3D)
        modPcIds_.push_back(pid);
    }
}

// a mod element's texture: its PNG, or the original's art, with the style's tint
const Hud::ModTex* Hud::modTexture(const Runtime& rt, int model, const std::string& id, uint32_t sprite, const hudmods::Element& el, int part, int variant, int64_t paint)
{
    // h2hud: the PC's grey look draws its 2D through BROWN.PAL (drawPc2D: setBrown); a mod's picture too
    const bool brown = model == hudmods::kPc && pcSprites_.brown();
    const std::string key = std::string(model == hudmods::kPc ? "p" : "a") + id + char('0' + part) + (brown ? "b" : "") +
                            (variant >= 0 ? "v" + std::to_string(variant) : "") + (paint >= 0 ? "c" + std::to_string(paint) : "");
    if (const auto it = modTex_.find(key); it != modTex_.end())
        return it->second.tex ? &it->second : nullptr;
    ModTex t;
    std::vector<uint8_t> px;
    int w = 0, h = 0;
    if (const auto& img = variant >= 0 && el.blood[variant] ? el.blood[variant] : el.image) {
        w = img->w, h = img->h, px = img->rgba;
    } else if (model == hudmods::kArcade) {
        if (!arcadeBox(rt.mem, sprite, w, h, px))
            px.clear();
    } else if (sprite < uint32_t(kSprites) && kArcadeToPcSprite[sprite]) {
        const int pid = kArcadeToPcSprite[sprite];
        w = pcSprites_.width(pid), h = pcSprites_.height(pid), px = pcSprites_.image(pid);
    }
    if (!px.empty() && w > 0 && h > 0 && px.size() >= size_t(w) * size_t(h) * 4) {
        if (part && el.image && el.mask) {   // the mask: white = player-colored (part 2), the rest as drawn (part 1)
            const std::vector<uint8_t> m = hudmods::resample(*el.mask, w, h);
            for (size_t i = 0; i + 3 < px.size() && i + 3 < m.size(); i += 4) {
                const bool white = m[i + 3] > 0 && (m[i] + m[i + 1] + m[i + 2]) > 3 * 127;
                if (white == (part == 1)) px[i + 3] = 0;
            }
        }
        if (paint >= 0)
            hudmods::bloodPaint(px.data(), px.size() / 4, uint32_t(paint));
        hudmods::tintRgba(px, el.style);
        if (brown)
            pcSprites_.brownRgba(px.data(), px.size() / 4);
        gl::GenTextures(1, &t.tex);
        gl::BindTexture(gl::TEXTURE_2D, t.tex);
        gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
        gl::texTag("hud mod picture");
        gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, w, h, 0, gl::RGBA, gl::UNSIGNED_BYTE, px.data());
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::LINEAR_MIPMAP_LINEAR);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::CLAMP_TO_EDGE);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::CLAMP_TO_EDGE);
        gl::GenerateMipmap(gl::TEXTURE_2D);
        t.w = w, t.h = h;
    }
    const ModTex& stored = modTex_[key] = t;
    return stored.tex ? &stored : nullptr;
}

bool Hud::modBloodColour(const Runtime& rt, float x, float y, float rgb[3]) const
{
    if (rt.greyPalette.on)   // (the grey look: the marks as drawn, as rainbow2D leaves the game's)
        return false;
    if (const auto& pb = packblood::player(); pb.on)   // packblood: the pack's Player Blood (a color: painted, drawMods)
        return pb.rainbow && rainbowColour(rt, (x + y) / float(assets::Arcade2D::kWidth + assets::Arcade2D::kHeight) * 0.5f, rgb, false, true);
    if (rainbowBloodSettings().blood())   // Rainbow Blood: the marks' wave across the screen (rainbow2D: hue per x + y)
        return rainbowColour(rt, (x + y) / float(assets::Arcade2D::kWidth + assets::Arcade2D::kHeight) * 0.5f, rgb);
    uint32_t c = 0;
    if (blood_ >= 0 && (blood_ & PcConfig::kBloodCustom)) {
        c = uint32_t(blood_) & 0xFFFFFFu;   // the custom Blood Color
    } else if (modModel_ == hudmods::kArcade && rt.mem.mapped(0xAB110)) {
        // the arcade's setting (0 red .. 3 purple) in the game's own blood color (0xAB110, RGB555, R in the low bits; view.cpp)
        const uint32_t i = rt.mem.at<uint8_t>(G::blood_color) & 3u;
        if (i == 0)
            return false;
        const uint16_t w = rt.mem.at<uint16_t>(0xAB110 + 2u * i);
        c = uint32_t(w & 0x1F) << 19 | uint32_t(w >> 5 & 0x1F) << 11 | uint32_t(w >> 10 & 0x1F) << 3;
    } else {
        // the PC models' blood set (red, green, blue, purple, yellow: Frontend::bloodColour's hues)
        static const uint32_t kHue[5] = {0xA00C08, 0x1E8A12, 0x1630B4, 0x7C129E, 0xB09A10};
        if (blood_ <= 0 || blood_ > 4)
            return false;
        c = kHue[blood_];
    }
    const float r = float(c >> 16 & 255), g = float(c >> 8 & 255), b = float(c & 255), m = std::max({r, g, b, 1.0f});
    rgb[0] = r / m, rgb[1] = g / m, rgb[2] = b / m;   // (its brightest channel takes the red's share)
    return true;
}

// the quads: each replaced sprite over the 2D layer, at its original box (offset / scale / anchor from hud.ini)
void Hud::drawMods(const Runtime& rt, int ww, int wh)
{
    if (modPlaced_.empty())
        return;
    const bool pcm = modModel_ == hudmods::kPc;
    const float cW = pcm ? 640.0f : 496.0f, cH = pcm ? 480.0f : 384.0f;
    const float s = float(wh) / cH;
    const float edge = leftEdge(int(cW), int(cH), ww, wh);
    // srclook: hud.ini spacing = : the repeated pieces' copies re-spaced along their row, per player side
    std::vector<hudmods::SpacedCopy> spaced(modPlaced_.size());
    bool anySpacing = false;
    for (size_t i = 0; i < modPlaced_.size(); ++i) {
        const ModPlaced& q = modPlaced_[i];
        spaced[i] = {float(q.x), float(q.y), q.el->style.hide ? 0.0f : q.el->style.spacing, float(q.w * 8)};
        anySpacing = anySpacing || spaced[i].spacing > 0;
    }
    const std::vector<float> spaceDx = anySpacing ? hudmods::spacingShifts(spaced) : std::vector<float>(modPlaced_.size(), 0.0f);
    // h2hud: the 4P mode's blue hit notice (p2Notice: cut from the layer, drawn blue by drawSeatHud with the mod's picture)
    // is not drawn here in red under it
    uint32_t blueSpr[2] = {};
    int blueX[2] = {-1, -1}, blueY[2] = {-1, -1};
    for (int np = 0; np < 2; ++np)
        if (!p2Notice(rt, np, blueSpr[np], blueX[np], blueY[np]))
            blueSpr[np] = 0;
    bool ready = false;
    // h2play: a mod's whole boss bar (bar0..3): the game's cells left out, the frame and the inside in their place
    const hudmods::Element* bar[4] = {};
    for (int i = 0; i < 4; ++i) bar[i] = hudmods::registry().find(modModel_, hudmods::barId(i));
    const bool wholeBar = bar[0] && bar[0]->image && bar[1] && bar[1]->image;
    const bool barCells = wholeBar && std::any_of(modPlaced_.begin(), modPlaced_.end(), [](const ModPlaced& p) { return p.sprite >= 0xE4 && p.sprite < 0x105; });
    for (const ModPlaced& p : modPlaced_) {
        if (wholeBar && p.sprite >= 0xE4 && p.sprite < 0x105)
            continue;
        const hudmods::Style& st = wholeBar && p.sprite == 0x105 ? bar[0]->style : p.el->style;
        const float sdx = spaceDx[size_t(&p - modPlaced_.data())];
        if (st.hide)
            continue;
        const int book = p.sprite == 0x1C9 || p.sprite == 0xE2 ? hotd2BossBookFrame(rt) : -1;   // HOTD2's book in the Magician's card
        if (book >= 0 && (p.sprite == 0x1C9 || hotd2BossText(book) <= 0.0f))
            continue;
        if (p.layer == 2 && std::any_of(std::begin(blueSpr), std::end(blueSpr), [&](const uint32_t& s) {
                const size_t n = size_t(&s - blueSpr);
                return s && s == p.sprite && blueX[n] == p.ci % 64 && blueY[n] == (p.ci / 64) % Runtime::kPcRows;
            }))
            continue;
        // charsel4: Rogan / G keep player 1's / 2's own look in either seat: a label drawn swapped takes the other label's art
        // (the mod's picture for it, when it has one)
        uint32_t artSprite = p.sprite;
        const hudmods::Element* artEl = wholeBar && p.sprite == 0x105 ? bar[0] : p.el;
        if (const int sw = labelSwapSeat(rt, p.sprite); sw >= 0) {
            const uint32_t other = rt.mem.u32(0xCA6D0 + uint32_t(1 - sw) * 12 + 8);
            if (other < uint32_t(kSprites) && modBy_[modModel_][other])
                artSprite = other, artEl = modBy_[modModel_][other];
        }
        const ModTex* tex = modTexture(rt, modModel_, artEl == bar[0] && artEl ? hudmods::barId(0) : hudmods::spriteId(artSprite), artSprite, *artEl);
        if (!tex)
            continue;
        if (book >= 0 && hotd2BossText(book) < 1.0f && artEl->image) {   // (his name fades in)
            const float solid = hotd2BossText(book);
            if (const ModTex* f = seatTexture("bossname", artEl->image->w, artEl->image->h, artEl->image->rgba, [&](std::vector<uint8_t>& px) {
                    hudmods::tintRgba(px, artEl->style);
                    for (size_t i = 3; i < px.size(); i += 4) px[i] = uint8_t(float(px[i]) * solid);
                }))
                tex = f;
        }
        // the visible part and the whole box in canvas pixels (the PC's cells are 10 pixels, the arcade's 8)
        const float k = pcm ? 1.25f : 1.0f;
        const float X = float(p.x) * k, Y = float(p.y) * k;
        const int skipL = p.clip ? int(p.clip & 0xFF) : 0, skipT = p.clip ? int(p.clip >> 8 & 0xFF) : 0,
                  cw = p.clip ? int(p.clip >> 16 & 0xFF) : p.w, ch = p.clip ? int(p.clip >> 24) : p.h;
        float u = pcm ? 10.0f : 8.0f, bw = float(p.w) * u, bh = float(p.h) * u;
        if (pcm && !(artEl == bar[0] && artEl)) {   // (h2play: the whole bar about the cells' box in both model sources)
            const int id = kArcadeToPcSprite[p.sprite];
            const int sw = pcSprites_.width(id), sh = pcSprites_.height(id);
            if (!p.clip && sw > 0 && sh > 0)
                bw = float(sw), bh = float(sh);   // (the PC's own picture, not the cells' box)
            else if (p.clip && sh == (skipT + ch) * 8 && sw == (skipL + cw) * 8)
                u = 8.0f, bw = float(p.w) * u, bh = float(p.h) * u;
        }
        float bx = X - float(skipL) * u, by = Y - float(skipT) * u;
        if (!p.clip)
            bx = X, by = Y;
        if (pcm && artEl == bar[0] && artEl)   // (the same distance from the screen's middle as the arcade's: its cells are 8 of 496, the PC's 10 of 640)
            bx = cW / 2.0f + (float(p.x) + float(p.w) * 4.0f - 248.0f) * k - bw / 2.0f;
        float vx = p.clip ? X : bx, vy = Y, vw = p.clip ? float(cw) * u : bw, vh = p.clip ? float(ch) * u : bh;
        const float u0 = p.clip ? float(skipL) / float(p.w) : 0.0f, u1 = p.clip ? float(skipL + cw) / float(p.w) : 1.0f;
        const float v0 = p.clip ? float(skipT) / float(p.h) : 0.0f, v1 = p.clip ? float(skipT + ch) / float(p.h) : 1.0f;
        // the style: scale about the box's middle, then the offset (arcade pixels: the PC's canvas is 1.25 times that)
        const float mx = bx + bw / 2.0f, my = by + bh / 2.0f;
        const float scale = hudmods::scaleOf(st, p.sprite);
        vx = mx + (vx - mx) * scale + (st.dx + sdx) * k, vy = my + (vy - my) * scale + st.dy * k;
        // the results: the seats' rows stand right under their scores; a mod's taller bullets lay over the digits (user 2026-12-31): the
        // row comes down by that much, as players 3 / 4's (drawSeatHud)
        if (rt.clear.active && (p.sprite == 0x0E || p.sprite == 0x0F || p.sprite == 0x10 || (p.sprite >= 0xA8 && p.sprite <= 0xC5)))
            vy += modBandDown(pcm) * k;
        vw *= scale, vh *= scale;
        if (artEl == bar[0] && artEl && st.size[0] > 0)   // (h2play: the bar's own size, about the same middle)
            vx += (vw - st.size[0] * k) / 2.0f, vy += (vh - st.size[1] * k) / 2.0f, vw = st.size[0] * k, vh = st.size[1] * k;
        int side = p.side;
        if (st.anchor == 1) side = 1;
        else if (st.anchor == 2) side = 2;
        else if (st.anchor == 3) side = 0;
        const float shift = side == 1 ? -edge : side == 2 ? edge : 0.0f;
        const float X0 = float(ww) / 2.0f - cW * s / 2.0f + vx * s + shift, Y0 = vy * s;
        const float pw = vw * s, ph = vh * s;
        if (!ready) {
            gl::Viewport(0, 0, ww, wh);
            gl::Disable(gl::DEPTH_TEST);
            gl::Enable(gl::BLEND);
            gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);
            gl::UseProgram(program_);
            gl::ActiveTexture(gl::TEXTURE0);
            gl::BindVertexArray(vao_);
            ready = true;
        }
        gl::Uniform4f(uRect_, -1.0f + 2.0f * X0 / float(ww), 1.0f - 2.0f * (Y0 + ph) / float(wh), 2.0f * pw / float(ww),
                      2.0f * ph / float(wh));
        gl::Uniform4f(uUV_, u0, u1, v1, v0);
        // the game's HUD colouring (Rainbow Blood's HUD option: the piece's brightest channel times the rainbow, per half of the
        // screen as rainbow2D): a replaced piece follows it when its original is player-colored (recolor = auto) or hud.ini says
        // player; with a mask only the white pixels do
        const bool recol = st.recolor == 1 || (st.recolor == 0 && rt.cellHud[size_t(p.ci)] == 1);
        float rc[3] = {};
        const bool rb = recol && rainbowBloodSettings().on && rainbowBloodSettings().hud >= 2 && !rt.greyPalette.on &&
                        rainbowColour(rt, p.x < 248 ? 0.0f : 0.5f, rc, true);
        const bool masked = recol && artEl->image && artEl->mask;
        // h2hud: recolor = blood, the piece's red share in the Blood Color (the shader's uTint.a 2)
        const bool blood = st.recolor == 3 && modBloodColour(rt, float(p.x) + float(p.w) * 4.0f, float(p.y) + float(p.h) * 4.0f, rc);
        // packblood: Player Blood's own picture, else the picture painted in its color
        const ModTex* marks = nullptr;
        if (const auto& pb = packblood::player(); st.recolor == 3 && pb.on && !pb.rainbow && !rt.greyPalette.on) {
            const int v = pb.choice != packblood::kCustom && artEl->blood[pb.choice] ? pb.choice : -1;
            marks = modTexture(rt, modModel_, hudmods::spriteId(artSprite), artSprite, *artEl, 0, v, v >= 0 ? -1 : int64_t(pb.rgb));
        }
        for (int part = masked ? 1 : 0; part <= (masked ? 2 : 0); ++part) {
            const ModTex* t2 = masked ? modTexture(rt, modModel_, hudmods::spriteId(artSprite), artSprite, *artEl, part) : marks ? marks : tex;
            if (!t2)
                continue;
            const bool tint = blood || (rb && (!masked || part == 2));
            if (tint)
                gl::Uniform4f(uTint_, rc[0], rc[1], rc[2], blood ? 2.0f : 1.0f);
            gl::BindTexture(gl::TEXTURE_2D, t2->tex);
            gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
            if (tint)
                gl::Uniform4f(uTint_, 0.0f, 0.0f, 0.0f, 0.0f);
        }
        if (artEl == bar[0] && artEl && barCells) {   // h2play: the inside: the life left, just lost, lost (the bar's width at 0x54353A of 0x130)
            const float life = std::clamp(float(rt.mem.at<int16_t>(0x54353A)) / float(0x130), 0.0f, 1.0f);
            const int64_t went = int64_t(rt.frameCount) - int64_t(barFrame_);
            barRecent_ = went == 0 ? barRecent_ : went < 0 || went > 60 ? life : hudmods::barRecent(barRecent_, life, int(went));
            barFrame_ = rt.frameCount;
            const float fw = float(std::max(1, bar[0]->image->w)), fh = float(std::max(1, bar[0]->image->h));
            const float ix0 = st.inset[0] / fw, ix1 = (st.inset[2] > 0 ? st.inset[2] : fw) / fw, iy0 = st.inset[1] / fh, iy1 = (st.inset[3] > 0 ? st.inset[3] : fh) / fh;
            const float cut[4] = {0.0f, life, std::max(life, barRecent_), 1.0f};
            static const int kOrder[3] = {1, 3, 2};   // (left to right: left, just lost, lost)
            for (int j = 0; j < 3; ++j) {
                const hudmods::Element* e = bar[kOrder[j]] && bar[kOrder[j]]->image ? bar[kOrder[j]] : bar[2] && bar[2]->image ? bar[2] : nullptr;
                if (!e || cut[j + 1] <= cut[j]) continue;
                const ModTex* t2 = modTexture(rt, modModel_, hudmods::barId(e == bar[2] ? 2 : kOrder[j]), 0, *e);
                if (!t2) continue;
                const float a = X0 + pw * (ix0 + (ix1 - ix0) * cut[j]), b = X0 + pw * (ix0 + (ix1 - ix0) * cut[j + 1]);
                const float c = Y0 + ph * iy0, d = Y0 + ph * iy1;
                gl::Uniform4f(uRect_, -1.0f + 2.0f * a / float(ww), 1.0f - 2.0f * d / float(wh), 2.0f * (b - a) / float(ww), 2.0f * (d - c) / float(wh));
                gl::Uniform4f(uUV_, 0.0f, 1.0f, 1.0f, 0.0f);
                gl::BindTexture(gl::TEXTURE_2D, t2->tex);
                gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
            }
        }
    }
    if (ready) {
        gl::Uniform4f(uUV_, 0.0f, 1.0f, 1.0f, 0.0f);
        gl::BindVertexArray(0);
        gl::Disable(gl::BLEND);
        gl::Enable(gl::DEPTH_TEST);
    }
}

// Horde / Survival: a weapon's icon (the 3D model drawn in the view's overlay, Hud::weaponIcon) as the mod's w<n> picture
void Hud::drawModWeaponIcons(const Runtime& rt, int ww, int wh)
{
    const hudmods::Registry& reg = hudmods::registry();
    if (!reg.any())
        return;
    const int model = pc2D(rt) ? hudmods::kPc : hudmods::kArcade;
    const float s = float(wh) / 384.0f;
    bool ready = false;
    for (int p = 0; p < 4; ++p) {
        const WeaponIcon& w = weaponIcon[p];
        if (!weaponIconFresh(w, rt.frameCount))
            continue;
        const std::string id = hudmods::weaponId(w.weapon);
        const hudmods::Element* el = reg.find(model, id);
        if (!el || !el->image || el->style.hide)
            continue;
        const ModTex* tex = modTexture(rt, model, id, 0, *el);
        if (!tex)
            continue;
        const hudmods::Style& st = el->style;
        const float pw = w.size * st.scale * s, ph = pw * float(tex->h) / float(tex->w);
        const float cx = float(ww) / 2.0f + (w.x + st.dx) * s, cy = float(wh) / 2.0f - w.y * s + st.dy * s;
        if (!ready) {
            gl::Viewport(0, 0, ww, wh);
            gl::Disable(gl::DEPTH_TEST);
            gl::Enable(gl::BLEND);
            gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);
            gl::UseProgram(program_);
            gl::ActiveTexture(gl::TEXTURE0);
            gl::BindVertexArray(vao_);
            ready = true;
        }
        gl::Uniform4f(uRect_, -1.0f + 2.0f * (cx - pw / 2.0f) / float(ww), 1.0f - 2.0f * (cy + ph / 2.0f) / float(wh),
                      2.0f * pw / float(ww), 2.0f * ph / float(wh));
        gl::BindTexture(gl::TEXTURE_2D, tex->tex);
        gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
    }
    if (ready) {
        gl::BindVertexArray(0);
        gl::Disable(gl::BLEND);
        gl::Enable(gl::DEPTH_TEST);
    }
}

} // namespace hotd::game

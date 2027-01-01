// The Character Creator's test pictures (charmaker_probe.h)
#include "game/charmaker_probe.h"

#include "game/charmaker.h"
#include "game/charmaker_thumbs.h"
#include "game/creator_view.h"
#include "game/gallery.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace hotd::game {

namespace {
using KV = std::map<std::string, std::string>;

int num(const KV& kv, const char* k, int d)
{
    const auto it = kv.find(k);
    return it == kv.end() ? d : std::atoi(it->second.c_str());
}
float real(const KV& kv, const char* k, float d)
{
    const auto it = kv.find(k);
    return it == kv.end() ? d : float(std::atof(it->second.c_str()));
}

charmaker::Preset presetOf(const KV& kv)
{
    std::string ini = "[character]\n";
    for (const auto& [k, v] : kv)
        ini += k + " = " + v + "\n";   // (unknown keys are skipped)
    charmaker::Preset p;
    charmaker::parse(ini, p);
    return p;
}

int entryOf(int type)
{
    for (size_t e = 0; e < galleryEntries().size(); ++e)
        if (galleryEntries()[e].type == type) return int(e);
    return 0;
}

// a type's part models: per node its class, model, box and the base colors by area (arcade: the colour table's full
// brightness of the polygon's own base) with their mean texel brightness
void partsText(Gallery& g, int type, std::ostream& o)
{
    const StageData* sd = g.customStage();
    if (!sd) return;
    const CreatureAnimations& an = g.motionData();
    const Skeleton& sk = an.skeleton(type);
    const GalleryLook look = galleryLook(type);
    int set = -1;
    for (size_t i = 0; i < sd->textureSets.size(); ++i)
        if (look.area > 0 && sd->textureSets[i].romArea == look.area) set = int(i);
    for (size_t n = 0; n < sk.nodes.size(); ++n) {
        const auto it = sd->models.find(sk.nodes[n].model);
        o << "part type=" << type << " node=" << n << " parent=" << sk.nodes[n].parent << " joint=" << sk.nodes[n].joint << " cls=" << an.partClass(type, sk.nodes[n].joint) << " model=" << std::hex
          << sk.nodes[n].model << std::dec;
        if (it == sd->models.end()) {
            o << " none\n";
            continue;
        }
        const Model& m = it->second;
        o << " box=" << m.boundsMin[0] << "," << m.boundsMin[1] << "," << m.boundsMin[2] << ".." << m.boundsMax[0] << "," << m.boundsMax[1] << "," << m.boundsMax[2] << " set=" << set;
        const TextureSet* ts = set >= 0 ? &sd->textureSets[size_t(set)] : sd->textureSets.empty() ? nullptr : &sd->textureSets.front();
        std::map<std::string, std::pair<double, double>> area;   // color -> (area, area x brightness)
        for (const Mesh& me : m.meshes)
            for (size_t t = 0; ts && t + 2 < me.vertices.size(); t += 3) {
                const Vertex* v = &me.vertices[t];
                float a[3], b[3];
                for (int k = 0; k < 3; ++k) a[k] = v[1].pos[k] - v[0].pos[k], b[k] = v[2].pos[k] - v[0].pos[k];
                const float c[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
                const double ar = 0.5 * std::sqrt(double(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]));
                char key[32] = "pc";
                double lum = 1;
                if (ts->shading == Shading::Model2Indexed && !ts->xlat.empty()) {
                    int base[3] = {v[0].color[0], v[0].color[1], v[0].color[2]};
                    if (v[0].palette != 0xFFFF && v[0].palette < ts->basePalette.size()) {
                        const uint16_t e = ts->basePalette[v[0].palette];
                        base[0] = e & 31, base[1] = e >> 5 & 31, base[2] = e >> 10 & 31;
                    }
                    int full[3];
                    for (int k = 0; k < 3; ++k) full[k] = ts->xlat[size_t((k * 32 + base[k]) * 256 + 255)];
                    std::snprintf(key, sizeof key, "%02X%02X%02X", full[0], full[1], full[2]);
                    if (v[0].flags & 1) {   // (textured: the mean brightness of its texels)
                        float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
                        for (int q = 0; q < 3; ++q)
                            for (int k = 0; k < 2; ++k) lo[k] = std::min(lo[k], v[q].uv[k]), hi[k] = std::max(hi[k], v[q].uv[k]);
                        const std::vector<uint8_t>& L = ts->layers[std::min(size_t(v[0].layer), ts->layers.size() - 1)];
                        double s = 0;
                        int cnt = 0;
                        for (int j = 0; j < 8; ++j)
                            for (int i = 0; i < 8; ++i) {
                                const int uu = int(lo[0] + (hi[0] - lo[0]) * (float(i) + 0.5f) / 8), vv = int(lo[1] + (hi[1] - lo[1]) * (float(j) + 0.5f) / 8);
                                const int rw = std::max<int>(1, v[0].rect[2]), rh = std::max<int>(1, v[0].rect[3]);
                                const int x = v[0].rect[0] + ((uu % rw) + rw) % rw, y = v[0].rect[1] + ((vv % rh) + rh) % rh;
                                const size_t at = size_t(y) * size_t(ts->width) + size_t(x);
                                if (at >= L.size()) continue;
                                s += ts->luma[size_t(v[0].color[3]) * 128 + size_t(L[at] & 15) * 8] / 63.0, ++cnt;
                            }
                        lum = cnt ? s / cnt : 1;
                    }
                }
                area[key].first += ar, area[key].second += ar * lum;
            }
        for (const auto& [k, a] : area) o << " " << k << ":" << int(a.first * 100) / 100.0 << "@" << (a.first > 0 ? int(a.second / a.first * 100) / 100.0 : 0);
        o << "\n";
    }
}
}   // namespace

int charMakerProbe(Gallery& g, CharMakerThumbs& thumbs, const std::string& specFile)
{
    std::ifstream in(specFile);
    std::ofstream raw(specFile + ".raw", std::ios::binary), txt(specFile + ".txt");
    int made = 0;
    for (std::string line; std::getline(in, line);) {
        std::istringstream ls(line);
        std::string what, w;
        ls >> what;
        KV kv;
        while (ls >> w)
            if (const size_t q = w.find('='); q != std::string::npos) kv[w.substr(0, q)] = w.substr(q + 1);
        const bool pc = kv.count("src") && kv["src"] == "pc";
        g.setSource(pc ? Source::PC : Source::Arcade);
        if (what == "parts") {
            partsText(g, num(kv, "type", 2), txt);
            continue;
        }
        if (what == "motions") {   // (the motions a type can take: number, frames, name)
            const CreatureAnimations& an = g.motionData();
            for (int m = 0; m < an.motionCount(); ++m)
                if (an.motionJoints(m) == an.skeleton(num(kv, "type", 2)).joints)
                    txt << "motion " << m << " " << an.motionFrames(m) << " " << an.motionName(m) << "\n";
            continue;
        }
        std::vector<uint8_t> px;
        int pw = num(kv, "w", 160), ph = num(kv, "h", 240);
        if (what == "photo") {
            const int slot = num(kv, "slot", 1), type = num(kv, "type", 2);
            pw = CharMakerThumbs::kW, ph = CharMakerThumbs::kH;
            charmaker::Preset tint = presetOf(kv);   // (its colors only: the masks of the framing check)
            g.slotColors = num(kv, "slots", 0) != 0, g.flatColors = num(kv, "flat", 0), g.oneSample = num(kv, "one", 0) != 0;
            CharMakerThumbs::render(g, slot, type, px, kv.count("mask") ? &tint : nullptr);
            g.flatColors = 0, g.slotColors = g.oneSample = false;
        } else if (what == "floor") {   // the character on the page (no picture): his lowest point over his shadow, in menu units
            const charmaker::Preset p = presetOf(kv);
            const CreatorLayout l = creatorLayout(num(kv, "cw", 854), num(kv, "classic", 0) != 0);
            const float s = 1.5f;
            const int H = l.sh + 42 + l.under(), hh = int(float(H) * s), ww = int(float(l.sw) * s);
            const int frame[4] = {0, int(42 * s), ww, int(float(l.sh) * s)};
            g.overlay = true, g.reStage = false;
            g.setCustom(&p);
            g.autoTurn = g.sway = g.playing = false;
            g.overlayGround = (float(l.sy + l.sh + l.under()) - l.floorY()) / float(H);
            g.faceYaw(real(kv, "yaw", -20));
            g.settle();
            g.draw(1280, 720, 0, 0, ww, hh, 0, frame);
            txt << "floor gap=" << g.overlayGap * float(H) << " low=" << g.overlayLow * float(H) << " status=" << (g.status().empty() ? "ok" : g.status()) << " " << line << "\n";
            g.overlay = false;
            continue;
        } else if (what == "world") {
            g.makeWorld(num(kv, "bg", 1), pw, ph, real(kv, "yaw", 0), real(kv, "pitch", 0), num(kv, "blur", 0), px);
        } else if (what == "entry") {   // (a Gallery entry's own model, unmixed, posed on a body: what a mix is checked against)
            g.setCustom(nullptr);
            if (!g.selectKey(kv["key"])) continue;
            const int type = num(kv, "type", 2);
            const std::string mo = kv.count("motion") ? kv["motion"] : "MO_p_l_tomari";
            g.makePortrait(type, g.index(), mo.c_str(), pw, ph, real(kv, "yaw", -20), real(kv, "pitch", 0), real(kv, "dist", 0.84f),
                           real(kv, "panx", 0), real(kv, "pany", 0), px);
        } else if (what == "shot") {
            const charmaker::Preset p = presetOf(kv);
            g.setCustom(&p);
            g.portraitShape = true;
            g.slotColors = num(kv, "slots", 0) != 0, g.flatColors = num(kv, "flat", 0), g.oneSample = num(kv, "one", 0) != 0;
            g.hideClasses = uint32_t(num(kv, "hide", 0));
            const bool creature = p.group() == charmaker::kCreature;
            const std::string mo = kv.count("motion") ? kv["motion"] : p.special == charmaker::kMagician ? "MO_boss4" : creature ? "MO_z_kamae" : "MO_p_l_tomari";
            g.portraitHead = {};
            g.portraitFrame = num(kv, "frame", 1);
            if (num(kv, "headcam", 0)) {
                auto& hd = g.portraitHead;
                hd.on = true, hd.fovDeg = 30, hd.headYaw = 25, hd.frame = g.portraitFrame, hd.lightDeg = 300, hd.lightUp = 0.8f, hd.armDrop = -18;
            }
            g.makePortrait(p.bodyType(), entryOf(p.bodyType()), mo.c_str(), pw, ph, real(kv, "yaw", -20), real(kv, "pitch", 0), real(kv, "dist", 0.84f),
                           real(kv, "panx", 0), real(kv, "pany", 0), px);
            g.portraitHead = {};
            g.portraitFrame = 1;
            g.portraitShape = g.flatColors = 0, g.slotColors = g.oneSample = false, g.hideClasses = 0;
        } else
            continue;
        const bool ok = px.size() == size_t(pw) * size_t(ph) * 4;
        px.resize(size_t(pw) * size_t(ph) * 4, 0);
        raw.write(reinterpret_cast<const char*>(px.data()), std::streamsize(px.size()));
        txt << (ok ? "pic " : "none ") << pw << " " << ph << " " << line << "\n";
        ++made;
    }
    g.setCustom(nullptr);
    (void)thumbs;
    return made;
}

}   // namespace hotd::game

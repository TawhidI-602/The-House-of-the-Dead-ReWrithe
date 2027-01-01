#include "addon/hotd2/hotd1_engine.h"

#include "assets/arcade_anim.h"
#include "assets/arcade_loader.h"
#include "assets/mods.h"
#include "game/hud_mods.h"

#include <algorithm>
#include <map>

namespace hotd::hotd2 {
namespace {

// the triangles and pictures writeModelObj (assets/mods.cpp, the arcade branch) exports
H1Model exportedModel(const StageData& stage, const Model& model)
{
    H1Model out;
    out.id = model.key;
    out.name = model.name;
    const int set = std::clamp(model.preferredVariant, 0, std::max(int(stage.textureSets.size()) - 1, 0));
    std::map<std::string, int> materials;
    for (const Mesh& me : model.meshes) {
        if (me.variant >= 0 && me.variant != model.preferredVariant) continue;
        for (size_t i = 0; i + 2 < me.vertices.size(); i += 3) {
            const Vertex& v0 = me.vertices[i];
            const TextureSet& ts = stage.textureSets[size_t(set)];
            H1Triangle t;
            float w = 1, h = 1;
            std::string key;
            TexEntry e;
            uint16_t color = 0;
            if (v0.flags & kTextured) {
                e.set = set;
                e.sheet = v0.layer & 1;
                e.x = v0.rect[0];
                e.y = v0.rect[1];
                e.width = v0.rect[2];
                e.height = v0.rect[3];
                e.translucent = (v0.flags & kTranslucent) != 0;
                e.palette = v0.palette;
                e.lumaBase = uint8_t(v0.color[3] & 0x7F);
                if (ts.layers.size() < 2 || e.width > 2048 || e.height > 1024) continue;
                // (the export keeps one picture per rectangle, sheet and palette: the first one seen)
                key = "t" + std::to_string(e.sheet) + "," + std::to_string(e.x) + "," + std::to_string(e.y) + "," +
                      std::to_string(e.width) + "," + std::to_string(e.height) + "," + std::to_string(e.palette);
                w = float(e.width);
                h = float(e.height);
            } else {
                color = v0.palette < ts.basePalette.size() ? ts.basePalette[v0.palette] : 0x7FFF;
                key = "c" + std::to_string(color);
            }
            auto it = materials.find(key);
            if (it == materials.end()) {
                H1Material m;
                if (v0.flags & kTextured) {
                    ReplImage img;
                    if (textureRgba(stage, e, img)) m.width = img.width, m.height = img.height, m.rgba = std::move(img.rgba);
                    m.name = "tex_" + arcadeHash(ts, e.sheet, e.x, e.y, e.width, e.height) + "-c" + std::to_string(e.palette);
                } else {
                    m.rgb[0] = float(color & 31) / 31.0f, m.rgb[1] = float((color >> 5) & 31) / 31.0f;
                    m.rgb[2] = float((color >> 10) & 31) / 31.0f;
                    char name[32];
                    std::snprintf(name, sizeof name, "colour_%02x%02x%02x", int(m.rgb[0] * 255), int(m.rgb[1] * 255), int(m.rgb[2] * 255));
                    m.name = name;
                }
                it = materials.emplace(key, int(out.materials.size())).first;
                out.materials.push_back(std::move(m));
            }
            t.material = it->second;
            for (int k = 0; k < 3; ++k) {
                const Vertex& v = me.vertices[i + size_t(k)];
                for (int c = 0; c < 3; ++c) t.p[k][c] = v.pos[c];
                t.uv[k][0] = v.uv[0] / w;
                t.uv[k][1] = 1.0f - v.uv[1] / h;
            }
            out.tris.push_back(t);
        }
    }
    return out;
}

class ArcadeHotd1 : public Hotd1Data {
public:
    bool open(const std::string& regionsDir, std::string& err)
    {
        regions_ = regionsDir;
        if (!anim_.load(regionsDir, err)) return false;
        bodies_.resize(size_t(anim_.typeCount()));
        for (int b = 0; b < anim_.typeCount(); ++b)
            for (const SkeletonNode& n : anim_.skeleton(b).nodes)
                bodies_[size_t(b)].push_back({n.model, {n.offset[0], n.offset[1], n.offset[2]}, n.joint, n.parent});
        return true;
    }

    const std::vector<uint32_t>& modelIds() override { loadModels(); return ids_; }
    const H1Model* model(uint32_t id) override
    {
        loadModels();
        const auto done = models_.find(id);
        if (done != models_.end()) return &done->second;
        const auto at = where_.find(id);
        if (at == where_.end()) return nullptr;
        return &models_.emplace(id, exportedModel(*at->second, at->second->models.at(id))).first->second;
    }
    uint32_t modelId(const std::string& name) override
    {
        loadModels();
        const auto it = names_.find(name);
        return it == names_.end() ? 0 : it->second;
    }

    bool sprite(uint32_t id, H1Picture& out) override
    {
        std::string err;
        return hotd::game::hudmods::arcadeSpritePicture(regions_, id, out.width, out.height, out.rgba, err);
    }

    int bodyCount() const override { return int(bodies_.size()); }
    const std::vector<H1Node>& body(int b) const override { return bodies_[size_t(b)]; }
    int bodyJoints(int b) const override { return anim_.skeleton(b).joints; }

    int motionCount() const override { return anim_.motionCount(); }
    int motionFrames(int m) const override { return anim_.motionFrames(m); }
    int motionJoints(int m) const override { return anim_.motionJoints(m); }
    H1Frame frame(int m, int index) const override
    {
        H1Frame f;
        const float* r = anim_.frameRoot(m, index + 1);
        const int16_t* a = anim_.frameAngles(m, index + 1);
        for (int c = 0; c < 3; ++c) f.root[c] = r[c];
        f.angles.resize(size_t(anim_.motionJoints(m)));
        for (size_t j = 0; j < f.angles.size(); ++j) f.angles[j] = {a[3 * j], a[3 * j + 1], a[3 * j + 2]};
        return f;
    }

private:
    // as exportAllModels: a model is the first chapter's that has triangles of it
    void loadModels()
    {
        if (loaded_) return;
        loaded_ = true;
        ArcadeSource arc(ArcadeConfig{regions_, std::string(), std::string(), true, false});
        if (!arc.available()) return;
        std::vector<uint32_t> ids;
        for (uint32_t id = 1; id < 0x2000; ++id) ids.push_back(id);
        for (int c = 0; c < arc.stageCount(); ++c) {
            arc.requestModels(c, ids);
            std::string e;
            std::unique_ptr<StageData> st = arc.loadStage(c, e);
            if (!st) continue;
            for (const auto& [id, m] : st->models) {
                if (where_.count(id) || m.triangleCount() <= 0) continue;
                bool any = false;   // (writeModelObj fails without a triangle of the preferred variant)
                for (const Mesh& me : m.meshes)
                    any |= (me.variant < 0 || me.variant == m.preferredVariant) && me.vertices.size() >= 3;
                if (!any) continue;
                where_[id] = st.get();
                ids_.push_back(id);
                names_.emplace(m.name, id);
            }
            stages_.push_back(std::move(st));
        }
    }

    std::string regions_;
    CreatureAnimations anim_;
    std::vector<std::vector<H1Node>> bodies_;
    bool loaded_ = false;
    std::vector<std::unique_ptr<StageData>> stages_;
    std::map<uint32_t, const StageData*> where_;
    std::vector<uint32_t> ids_;
    std::map<std::string, uint32_t> names_;
    std::map<uint32_t, H1Model> models_;
};

} // namespace

std::unique_ptr<Hotd1Data> openArcadeHotd1(const std::string& regionsDir, std::string& err)
{
    auto d = std::make_unique<ArcadeHotd1>();
    if (!d->open(regionsDir, err)) return nullptr;
    return d;
}

} // namespace hotd::hotd2

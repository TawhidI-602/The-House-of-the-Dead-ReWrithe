// HOTD2 add-on: the PC version's bodies (pc_game.h).
#include "addon/hotd2/pc_game.h"

#include "addon/hotd2/cancel.h"
#include "addon/hotd2/pc_recap_files.h"
#include "addon/hotd2/pc_tables.h"
#include "addon/hotd2/prs.h"

#include <algorithm>

namespace hotd::hotd2 {

namespace {

constexpr int kNames = 800, kMotFiles = 50;

std::string stem(const std::string& file) { return file.size() > 4 ? file.substr(0, file.size() - 4) : file; }

} // namespace

bool PcGame::open(const PcSource& pc, std::string& err)
{
    pc_ = &pc;
    models_.clear(), bodies_.clear(), pols_.clear(), texs_.clear(), texNumber_.clear(), motNumber_.clear();
    if (const PcCheck c = checkPc(pc, pcRecapFiles()); !c.ok()) {
        err = "the recap's files are " + std::string(c.missing.empty() ? "changed: " : "missing: ") +
              (c.missing.empty() ? c.changed.front() : c.missing.front());
        return false;
    }
    std::optional<std::vector<uint8_t>> exe = pc.read("Hod2.exe");
    if (!exe || !exe_.parse(std::move(*exe), err)) {
        err = "Hod2.exe cannot be read";
        return false;
    }
    t_ = nullptr;
    for (const PcTables* t : {&kPcJapanese, &kPcEnglish})
        if (exe_.nameAt(t->texNames, 1) == "common.bin" && exe_.nameAt(t->polNames, 1) == "common.bin") t_ = t;
    if (!t_) {
        err = "Hod2.exe is another release: its tables are not known";
        return false;
    }
    std::map<int, std::string> polNames;
    for (int n = 1; n < kNames; ++n) {
        if (const std::string s = exe_.nameAt(t_->texNames, n); !s.empty()) texNumber_.emplace(s, n);
        if (const std::string s = exe_.nameAt(t_->polNames, n); !s.empty()) polNames[n] = s;
    }
    for (int n = 1; n <= kMotFiles; ++n)
        if (const std::string s = exe_.nameAt(t_->motNames, n); !s.empty()) motNumber_.emplace(s, n);

    // model id -> pol file, index: the first file listing it, unless the program's file-of-model table says another
    std::map<int, std::vector<int>> lists;
    for (const auto& [n, name] : polNames) {
        const int count = exe_.s16(t_->polIdCounts + 2ull * n);
        const uint64_t at = exe_.u32(t_->polIdLists + 4ull * n);
        if (count <= 0 || count >= 4096 || !exe_.valid(at)) continue;
        for (int i = 0; i < count; ++i) lists[n].push_back(exe_.s16(at + 2ull * i));
    }
    for (const auto& [n, ids] : lists)
        for (size_t i = 0; i < ids.size(); ++i)
            if (ids[i] > 0) models_.emplace(ids[i], FilePart{polNames[n], int(i)});
    for (auto& [id, part] : models_) {
        const auto l = lists.find(exe_.s16(t_->polOfModel + 2ull * id));
        if (l == lists.end()) continue;
        const auto i = std::find(l->second.begin(), l->second.end(), id);
        if (i != l->second.end()) part = {polNames[l->first], int(i - l->second.begin())};
    }

    // the body type table's skeletons, each named after the pol file most of its parts come from
    std::map<std::string, int> used;
    std::vector<uint64_t> seen;
    for (int type = 0; type < kPcBodyTypes; ++type) {
        const uint64_t root = exe_.u32(t_->bodyTypes + 4ull * type);
        std::vector<SkelNode> nodes;
        std::string why;
        if (!exe_.valid(root) || std::find(seen.begin(), seen.end(), root) != seen.end() || !readSkeleton(exe_, root, nodes, why))
            continue;
        seen.push_back(root);
        std::vector<std::pair<std::string, int>> files;   // (first seen wins a tie)
        Body b;
        b.root = root, b.type = type;
        for (const SkelNode& node : nodes) {
            b.slots = std::max(b.slots, node.slot + 1);
            const auto m = node.model ? models_.find(int(node.model)) : models_.end();
            if (m == models_.end()) continue;
            const std::string name = stem(m->second.file);
            auto f = std::find_if(files.begin(), files.end(), [&](const auto& x) { return x.first == name; });
            if (f == files.end()) files.push_back({name, 1});
            else ++f->second;
        }
        if (files.empty()) continue;
        const auto best = std::max_element(files.begin(), files.end(), [](const auto& a, const auto& c) { return a.second < c.second; });
        const int nth = ++used[best->first];
        b.name = nth == 1 ? best->first : best->first + "_" + std::to_string(nth);
        bodies_.push_back(std::move(b));
    }
    return true;
}

const Body* PcGame::body(const std::string& name) const
{
    for (const Body& b : bodies_)
        if (b.name == name) return &b;
    return nullptr;
}

std::vector<Belt> PcGame::belts(int type) const
{
    BeltTables t{&exe_, t_->beltLists, kPcBodyTypes, {}};
    t.joints = [this](int ty, uint32_t k, int (&joints)[5]) {
        int c = 5;
        if (ty >= 14 && ty < 14 + 0x46) {
            const uint8_t* b = exe_.at(t_->beltSwitch + uint64_t(ty - 14), 1);
            if (!b || *b > 5) return false;
            c = *b;
        }
        for (int j = 0; j < 5; ++j) {
            const uint64_t at = uint64_t(t_->beltCases[c]) + 20ull * k + 4ull * uint64_t(j);
            if (!exe_.at(at, 4)) return false;
            joints[j] = int(int32_t(exe_.u32(at)));
        }
        return true;
    };
    return beltsOf(t, type, models_);
}

std::map<int, std::vector<int>> PcGame::recapSections() const
{
    std::map<int, std::vector<int>> out;
    for (int s = 1; s <= 8; ++s)
        for (int k = 0; k < 12; ++k) {
            const uint16_t v = exe_.u16(t_->recapSections + 24ull * s + 2ull * k);
            if (v >= 8) break;   // (0xFFFF ends the list)
            out[s].push_back(int(exe_.u32(t_->recapObjects + 4ull * v)));
        }
    return out;
}

const CartFiles::Pol* PcGame::pol(const std::string& file)
{
    checkCancel();
    const auto have = pols_.find(file);
    if (have != pols_.end()) return have->second.get();
    std::unique_ptr<CartFiles::Pol> p;
    if (const std::optional<std::vector<uint8_t>> data = pc_->read("pol/" + file)) {
        p = std::make_unique<CartFiles::Pol>();
        p->data = prsLoad(data->data(), data->size());
        p->entries = polEntries(p->data);
    }
    return (pols_[file] = std::move(p)).get();
}

std::optional<Image> PcGame::texture(const std::string& file, int index)
{
    checkCancel();
    const auto n = texNumber_.find(file);
    if (n == texNumber_.end()) return std::nullopt;
    const uint64_t at = exe_.u32(t_->texDescs + 4ull * n->second);
    const int count = exe_.s16(t_->texCounts + 2ull * n->second);
    if (index < 0 || index >= count || count >= 4096 || !exe_.at(at + 16ull * index, 16)) return std::nullopt;
    auto t = texs_.find(file);
    if (t == texs_.end()) {
        const std::optional<std::vector<uint8_t>> data = pc_->read("tex/" + file);
        if (!data) return std::nullopt;
        t = texs_.emplace(file, prsLoad(data->data(), data->size())).first;
    }
    const uint64_t d = at + 16ull * index;
    const TexDesc desc{exe_.s16(d), exe_.s16(d + 2), exe_.u32(d + 4), exe_.u32(d + 8), exe_.u32(d + 12)};
    return decodeTexture(t->second.data(), t->second.size(), desc, nullptr);
}

bool PcGame::motions(const Body& body, std::vector<std::pair<CharClip, Motion>>& out, std::string& err)
{
    std::vector<std::string> families = motionFamiliesFor(body.name);
    if (scene_ && body.name == "boss4_hod1") families.insert(families.begin(), "boss5");
    if (scene_ && body.name == "player_gold") families.insert(families.begin(), "gold");
    for (const std::string& family : families) {
        const auto n = motNumber_.find(family + ".bin");
        if (n == motNumber_.end()) continue;
        checkCancel();
        const std::optional<std::vector<uint8_t>> d = pc_->read("mot/" + n->first);
        if (!d || d->size() < 4) {
            err = "mot/" + n->first + " is not in the PC version";
            return false;
        }
        const int count = exe_.s16(t_->motCounts + 2ull * n->second);
        const uint64_t ids = exe_.u32(t_->motIds + 4ull * n->second);
        if (count <= 0 || count >= 4096 || !exe_.valid(ids)) continue;
        auto u32 = [&](size_t a) {
            return uint32_t((*d)[a]) | uint32_t((*d)[a + 1]) << 8 | uint32_t((*d)[a + 2]) << 16 | uint32_t((*d)[a + 3]) << 24;
        };
        for (int k = 0; k < count && 4 * size_t(k + 1) <= d->size(); ++k) {
            const size_t start = u32(4 * size_t(k));
            const size_t end = k + 1 < count && 4 * size_t(k + 2) <= d->size() ? u32(4 * size_t(k + 1)) : d->size();
            if (start > end || end > d->size()) continue;
            std::optional<Motion> m = parseMotion(d->data() + start, end - start);
            if (!m || m->nodes != body.slots) continue;
            CharClip c;
            c.family = family, c.place = k, c.frames = m->frames;
            c.id = exe_.s16(ids + 2ull * k);
            c.ticks = exe_.s16(t_->ticks + 2ull * std::max(c.id, 0));
            out.push_back({std::move(c), std::move(*m)});
        }
    }
    return true;
}

} // namespace hotd::hotd2

// HOTD2 add-on: clip labels and the Gallery's clip order (character_passes.h). No table on the cartridge names a motion,
// so both are read from the motion itself. The prototype's clipnames.py and frontpack.py (clips).
#include "addon/hotd2/character_passes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <tuple>

namespace hotd::hotd2 {

namespace {

constexpr double kPi = 3.14159265358979323846;

double percentile(std::vector<double> v, double q)
{
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    const double at = q / 100.0 * double(v.size() - 1);
    const size_t lo = size_t(at);
    const double f = at - double(lo);
    return lo + 1 < v.size() ? v[lo] + (v[lo + 1] - v[lo]) * f : v[lo];
}

bool starts(const std::string& s, const char* head) { return s.rfind(head, 0) == 0; }

struct Mat {
    double m[3][3];
};
Mat matrix(double x, double y, double z, double w)
{
    return {{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
             {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
             {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}}};
}

// every node's world place in every frame of the clip: [frame][node]. The mesh nodes after the skeleton stay at the
// origin (they count in the measures below, as they did in the prototype's files).
std::vector<std::vector<D3>> pose(const CharacterModel& model, const CharClip& c, size_t meshes)
{
    const size_t N = model.nodes.size(), F = size_t(c.frames);
    std::vector<std::vector<D3>> out(F, std::vector<D3>(N + meshes, D3{0, 0, 0}));
    std::vector<const ClipChannel*> turns(N, nullptr), places(N, nullptr);
    for (const ClipChannel& ch : c.channels) (ch.rotation ? turns : places)[size_t(ch.node)] = &ch;
    std::vector<Mat> world(N);
    std::vector<char> done(N);
    for (size_t f = 0; f < F; ++f) {
        std::fill(done.begin(), done.end(), 0);
        auto visit = [&](auto&& self, size_t i) -> void {
            if (done[i]) return;
            done[i] = 1;
            const ClipChannel *r = turns[i], *t = places[i];
            const Mat local = r ? matrix(r->values[4 * f], r->values[4 * f + 1], r->values[4 * f + 2], r->values[4 * f + 3])
                                : matrix(0, 0, 0, 1);
            D3 at = model.nodes[i].translation;
            if (t) at = {t->values[3 * f], t->values[3 * f + 1], t->values[3 * f + 2]};
            const int p = model.nodes[i].parent;
            if (p < 0) {
                world[i] = local, out[f][i] = at;
                return;
            }
            self(self, size_t(p));
            const Mat& pm = world[size_t(p)];
            Mat m{};
            for (int a = 0; a < 3; ++a) {
                for (int b = 0; b < 3; ++b)
                    for (int k = 0; k < 3; ++k) m.m[a][b] += pm.m[a][k] * local.m[k][b];
                out[f][i][size_t(a)] = pm.m[a][0] * at[0] + pm.m[a][1] * at[1] + pm.m[a][2] * at[2] + out[f][size_t(p)][size_t(a)];
            }
            world[i] = m;
        };
        for (size_t i = 0; i < N; ++i) visit(visit, i);
    }
    return out;
}

size_t meshNodes(const CharacterModel& model)
{
    auto any = [](const Groups& g) {
        return std::any_of(g.begin(), g.end(), [](const std::vector<Triangle>& v) { return !v.empty(); });
    };
    return size_t(any(model.parts) || !model.band.empty()) + size_t(any(model.belt)) + size_t(any(model.gun));
}

// the families many bodies share
bool generic(const std::string& family)
{
    static const std::set<std::string> kShared{"zom", "hzom", "people", "player", "playerend", "hod1"};
    return kShared.count(family) != 0;
}

// clips picked by eye, by family and place in it (the arcade numbers its motions unlike the PC port): HOTD2's people
// family's standing, talking with the hands; Amy's (her calm clip holds her hand, and in it the pistol, at her ear)
struct Chosen {
    const char* family = nullptr;
    int place = 0;
};
Chosen chosenClip(const std::string& body, const std::set<std::string>& families)
{
    if (body == "player3") return {"player", 28};
    if (families.count("people") && body != "harold" && body != "char_adv04_2") return {"people", 147};
    return {};
}

// the clip to open on: upright, looping, at the body's standing height; people: the calmest; creatures and bosses: one
// that moves (their walk or stance), of the body's own family when it has one
size_t pick(const CharacterModel& model, const std::set<std::string>& own)
{
    const std::string& body = model.body;
    bool named = false;
    for (const CharNode& n : model.nodes) named = named || n.name.find("head") != std::string::npos;
    const char *headName = named ? "head" : "02_node", *hipsName = named ? "hips" : "09_node";
    size_t head = 0, hips = 0;
    for (size_t i = model.nodes.size(); i-- > 0;) {
        if (model.nodes[i].name.find(headName) != std::string::npos) head = i;
        if (model.nodes[i].name.find(hipsName) != std::string::npos) hips = i;
    }
    const size_t meshes = meshNodes(model);
    struct Measure {
        double height = 0, tilt = 0, step = 0, loop = 0, frames = 0, travel = 0;
    };
    std::vector<Measure> s;
    for (const CharClip& c : model.clips) {
        const std::vector<std::vector<D3>> p = pose(model, c, meshes);
        const size_t F = p.size(), N = F ? p[0].size() : 0;
        Measure m;
        m.frames = double(F);
        auto relative = [&](size_t f, size_t i, int a) { return p[f][i][size_t(a)] - (a == 1 ? 0.0 : p[f][hips][size_t(a)]); };
        for (size_t f = 0; f < F; ++f) {
            const double x = p[f][head][0] - p[f][hips][0], y = p[f][head][1] - p[f][hips][1], z = p[f][head][2] - p[f][hips][2];
            m.tilt += std::atan2(std::sqrt(x * x + z * z), y) * 180.0 / kPi / double(F);
            m.height += p[f][head][1] / double(F);
        }
        for (size_t f = 1; f < F; ++f)
            for (size_t i = 0; i < N; ++i) {
                double most = 0;
                for (int a = 0; a < 3; ++a) most = std::max(most, std::fabs(relative(f, i, a) - relative(f - 1, i, a)));
                m.step += most / double((F - 1) * N);
            }
        for (size_t i = 0; F && i < N; ++i)
            for (int a = 0; a < 3; ++a) m.loop = std::max(m.loop, std::fabs(relative(F - 1, i, a) - relative(0, i, a)));
        if (F) {
            const double x = p[F - 1][hips][0] - p[0][hips][0], z = p[F - 1][hips][2] - p[0][hips][2];
            m.travel = std::sqrt(x * x + z * z) / double(F);
        }
        s.push_back(m);
    }
    std::vector<double> heights;
    for (const Measure& m : s) heights.push_back(m.height);
    const double top = percentile(heights, 85);
    bool people = false;
    for (const char* h : {"hito_", "player", "deka", "logan", "hou", "tutorial", "curien", "char_adv", "harold"})
        people = people || starts(body, h);
    people = people && body != "harold" && body != "char_adv04_2";
    auto down = [](const CharClip& c) { return starts(c.name, "lying_") || starts(c.name, "death_") || starts(c.name, "getup_"); };
    bool usable = false;   // (a family of leaps and falls only: the shared one)
    for (const CharClip& c : model.clips) usable = usable || (own.count(c.family) && !down(c) && c.frames >= 8);
    double best = 0;
    size_t at = 0;
    bool any = false;
    for (size_t k = 0; k < model.clips.size(); ++k) {
        const CharClip& c = model.clips[k];
        const Measure& m = s[k];
        if (m.frames < 8 || down(c)) continue;
        double cost = std::fabs(m.height - top) * 1.0 + std::max(0.0, m.tilt - (people ? 3 : 12)) * 0.25 + m.loop * 1.5 +
                      m.travel * (people ? 6 : 1.5);
        cost += people ? m.step * 20 + (m.frames >= 30 ? 0 : 1) : 4 * std::max(0.0, 0.05 - m.step) * 20 + m.step * 4;
        if (!own.count(c.family) && usable) cost += 1000;
        if (!any || cost < best) best = cost, at = k, any = true;
    }
    return at;
}

} // namespace

void labelClips(CharacterModel& model)
{
    struct Root {
        const std::vector<float>* v = nullptr;
        size_t n = 0;
    };
    std::vector<Root> roots;
    std::vector<double> heights, activity;
    for (const CharClip& c : model.clips) {
        Root root;
        double sum = 0;
        int turns = 0;
        for (const ClipChannel& ch : c.channels) {
            if (!ch.rotation) {
                if (ch.node == 0 && c.frames >= 2) root = {&ch.values, size_t(c.frames)};
                continue;
            }
            double total = 0;
            for (size_t i = 4; i < ch.values.size(); ++i) total += std::fabs(double(ch.values[i]) - double(ch.values[i - 4]));
            sum += c.frames > 1 ? total / double(c.frames - 1) : 0.0;
            ++turns;
        }
        activity.push_back(turns ? sum / turns : 1.0);
        roots.push_back(root);
        for (size_t f = 0; f < root.n; ++f) heights.push_back((*root.v)[3 * f + 1]);
    }
    const double standing = percentile(heights, 90);
    for (size_t k = 0; k < model.clips.size(); ++k) {
        const Root& r = roots[k];
        if (!r.v) continue;
        double lowest = (*r.v)[1];
        for (size_t f = 1; f < r.n; ++f) lowest = std::min(lowest, double((*r.v)[3 * f + 1]));
        const double first = (*r.v)[1] / standing, last = (*r.v)[3 * (r.n - 1) + 1] / standing, low = lowest / standing;
        const bool loop = std::fabs(double((*r.v)[3 * (r.n - 1) + 1]) - double((*r.v)[1])) < 0.08 * standing;
        const char* label = "";
        if (low > 0.8 || (first > 0.8 && last > 0.8))
            label = loop && activity[k] < 0.02 && low > 0.85 ? "still" : "";
        else if (first > 0.8 && last < 0.45)
            label = "death";
        else if (first < 0.45 && last > 0.8)
            label = "getup";
        else if (first < 0.45 && last < 0.45)
            label = "lying";
        CharClip& c = model.clips[k];
        c.label = label;
        if (!c.label.empty()) c.name = c.label + "_" + c.name;
    }
}

void orderClips(CharacterModel& model)
{
    if (model.clips.empty()) return;
    std::set<std::string> families, own;
    for (const CharClip& c : model.clips) {
        families.insert(c.family);
        if (!generic(c.family)) own.insert(c.family);
    }
    std::stable_sort(model.clips.begin(), model.clips.end(), [&](const CharClip& a, const CharClip& b) {
        auto key = [&](const CharClip& c) { return std::make_tuple(own.count(c.family) == 0, c.family != "player", c.family, c.place); };
        return key(a) < key(b);
    });
    const Chosen want = chosenClip(model.body, families);
    size_t at = 0;
    bool found = false;
    for (size_t k = 0; want.family && k < model.clips.size() && !found; ++k)
        if (model.clips[k].family == want.family && model.clips[k].place == want.place) at = k, found = true;
    if (!found) {
        std::set<std::string> mine = own;
        if (starts(model.body, "player")) mine.insert("player");
        at = pick(model, mine);
    }
    std::rotate(model.clips.begin(), model.clips.begin() + std::ptrdiff_t(at), model.clips.begin() + std::ptrdiff_t(at + 1));
}

} // namespace hotd::hotd2

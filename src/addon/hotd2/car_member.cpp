// HOTD2 add-on: car-hotd2 (car_member.h). HOTD2's car is put together as its closed car is (body, both doors and their
// glass, windscreen, wiper, wheels) and laid onto HOTD1's car with ONE transform, so every part keeps its place, turn
// and side: z negated (HOTD2's space mirrors HOTD1's), one scale from the bounding boxes, the boxes centred, across by
// the cabins at the door. The places of the doors, wheels and wiper were measured on HOTD2's own closed car. Our own code.
#include "addon/hotd2/car_member.h"

#include "addon/hotd2/car_shadow.h"
#include "addon/hotd2/character.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hotd::hotd2 {

namespace {

constexpr const char* kPol = "car_1.bin";
// the models' places in the file
constexpr int kBody = 59, kDoorP = 60, kGlassP = 61, kDoorN = 62, kGlassN = 63, kScreen = 64, kWheels = 65, kWiper = 30;
constexpr V3 kHingeP{9.98, 6.18, 6.86}, kHingeN{-10.08, 6.24, 6.90};   // the doors in HOTD2's car
constexpr V3 kAxles[2] = {{0.0, 3.69, -12.12}, {0.0, 3.69, 17.16}};
constexpr V3 kWiperAt{0.0, 10.69, 11.32};
constexpr V3 kHotd1Hinge{-9.13, 0.0, -9.76};   // HOTD1's door on its body

std::string hex(uint32_t v)
{
    char s[12];
    std::snprintf(s, sizeof s, "%x", unsigned(v));
    return s;
}

struct Box {
    V3 lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
    void add(const V3& p)
    {
        for (size_t a = 0; a < 3; ++a) lo[a] = std::min(lo[a], p[a]), hi[a] = std::max(hi[a], p[a]);
    }
};

// the middle of the cabin's sides where HOTD1's door is
double cabinMiddle(const std::vector<V3>& pts)
{
    Box b;
    for (const V3& p : pts)
        if (p[2] > -9.76 && p[2] < -1.4 && p[1] > 3 && p[1] < 9) b.add(p);
    return (b.lo[0] + b.hi[0]) / 2;
}

using Tris = std::vector<PartTri>;

} // namespace

BuildResult carMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
                      std::vector<std::string>& notes, std::string& err)
{
    std::error_code ec;
    std::filesystem::create_directories(root / "models", ec);
    if (ec) {
        err = "cannot make the member's models folder: " + ec.message();
        return BuildResult::Failed;
    }
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    CharacterBuilder builder(cart, files);
    std::vector<std::shared_ptr<Model>> keep;   // the triangles point into them
    auto model = [&](int k, const V3& at) -> Tris {
        std::shared_ptr<Model> m = loadModel(builder, kPol, k);
        if (!m) {
            err = std::string(kPol) + " model " + std::to_string(k) + " cannot be read";
            return {};
        }
        keep.push_back(m);
        Tris t = partTriangles(*m);
        for (PartTri& tri : t)
            for (V3& p : tri.p) p = p + at;
        return t;
    };
    auto join = [](std::initializer_list<const Tris*> parts) {
        Tris out;
        for (const Tris* p : parts) out.insert(out.end(), p->begin(), p->end());
        return out;
    };
    const V3 zero{0, 0, 0};
    const Tris body = model(kBody, zero), screen = model(kScreen, zero), wiper = model(kWiper, kWiperAt);
    const Tris doorP = model(kDoorP, kHingeP), glassP = model(kGlassP, kHingeP);
    const Tris doorN = model(kDoorN, kHingeN), glassN = model(kGlassN, kHingeN);
    const Tris back = model(kWheels, kAxles[0]), front = model(kWheels, kAxles[1]);
    for (const Tris* t : {&body, &screen, &wiper, &doorP, &glassP, &doorN, &glassN, &back, &front})
        if (t->empty()) {
            if (err.empty()) err = "a model of HOTD2's car is empty";
            return BuildResult::Failed;
        }

    const uint32_t idBody = h1.modelId("kkruma_body"), idParked = h1.modelId("kkruma_doanasi"),
                   idDoor = h1.modelId("kkruma_doa"), idWheel = h1.modelId("kkruma_tiya");
    const H1Model* theirs = idBody ? h1.model(idBody) : nullptr;
    if (!theirs || !idParked || !idDoor || !idWheel) {
        err = "HOTD1's car cannot be read";
        return BuildResult::Failed;
    }
    std::vector<V3> dst;
    Box to;
    for (const H1Triangle& t : theirs->tris)
        for (const auto& p : t.p) dst.push_back({p[0], p[1], p[2]}), to.add(dst.back());
    std::vector<V3> src;
    Box from;
    for (const V3& p : corners(join({&body, &doorP, &doorN}))) src.push_back({p[0], p[1], -p[2]}), from.add(src.back());
    double volume = 1;
    for (size_t a = 0; a < 3; ++a) volume *= (to.hi[a] - to.lo[a]) / (from.hi[a] - from.lo[a]);
    const double s = std::cbrt(volume);
    V3 t{0, 0, 0};
    for (size_t a = 0; a < 3; ++a) t[a] = (to.lo[a] + to.hi[a]) / 2 - s * (from.lo[a] + from.hi[a]) / 2;
    for (V3& p : src) p = s * p + t;
    t[0] += cabinMiddle(dst) - cabinMiddle(src);
    const M3 m{{{s, 0, 0}, {0, s, 0}, {0, 0, -s}}};

    std::string ini = "; HOTD2's silver convertible (built from your own HOTD2 copy; never share)\n[mod]\n"
                      "name = HOTD2's Silver Convertible\nauthor = ReWrithe\nversion = 1\ntype = models\nmodels = both\n"
                      "lighting = source\n";
    PartExtra glass;
    glass.bakeAlpha = true;   // HOTD2 blends its glass at its material's alpha
    const Tris wheels = join({&back, &front});
    // the driving car has no glass in the driver's window: HOTD1's driver sits with his arm along the door top
    const Tris driving = join({&body, &screen, &wiper, &doorN, &doorP, &glassP, &wheels});
    // parked, its door opens: HOTD2's never does, a black wall stands behind it all along that side (two large triangles).
    // The driver's arm and leg came through it (seen once the wall was drawn at its true depth, 2026-12-29)
    Tris open = body;
    std::erase_if(open, [&](const PartTri& tri) {
        V3 q[3];
        bool there = true;
        for (size_t k = 0; k < 3; ++k) q[k] = m * tri.p[k] + t, there = there && std::fabs(q[k][0] - kHotd1Hinge[0]) < 1.0;
        return there && length(cross(q[1] - q[0], q[2] - q[0])) / 2 > 30;
    });
    const Tris parked = join({&open, &screen, &wiper, &doorP, &glassP, &wheels});
    const Tris door = join({&doorN, &glassN});
    struct Out {
        const char* name;
        std::string file;
        const Tris* tris;
        uint32_t id;   // 0: the PC models' door
        bool hinge;    // in the door's own space: its place on the car less the hinge
    };
    const Out outs[] = {{"kkruma_body", "car_kkruma_body_o" + hex(idBody) + ".glb", &driving, idBody, false},
                        {"kkruma_doanasi", "car_kkruma_doanasi_o" + hex(idParked) + ".glb", &parked, idParked, false},
                        {"kkruma_doa", "car_kkruma_doa_o" + hex(idDoor) + ".glb", &door, idDoor, true},
                        {"pc_door", "car_pc_door_o1d37.glb", &doorN, 0, true}};
    int done = 0;
    for (const Out& o : outs) {
        if (progress && !progress(done++, 4, o.file)) return BuildResult::Cancelled;
        const V3 at = o.hinge ? t - kHotd1Hinge : t;
        if (!writePartGlb(root / "models" / o.file, files, kPol, *o.tris, m, at, o.name, err, &glass)) return BuildResult::Failed;
        if (o.id)
            ini += "\n[model]\n; HOTD2's car -> HOTD1 " + std::string(o.name) + "\nid = " + hex(o.id) + "\nfile = models\\" +
                   o.file + "\n";
    }
    // its shadow in the place of HOTD1's car's (the arcade models'; the 1998 PC draws none)
    const uint32_t idShadow = h1.modelId("kkruma_kage");
    if (const H1Model* old = idShadow ? h1.model(idShadow) : nullptr; old && !old->tris.empty()) {
        const std::string file = "car_kkruma_kage_o" + hex(idShadow) + ".glb";
        if (!writeCarShadow(root / "models" / file, parked, m, t, old->tris[0].p[0][1], err)) return BuildResult::Failed;
        ini += "\n[model]\n; HOTD2's car's shadow -> HOTD1 kkruma_kage\nmodels = arcade\nid = " + hex(idShadow) + "\nfile = models\\" + file + "\n";
    }
    if (!writeEmptyGlb(root / "models" / "empty.glb", err)) return BuildResult::Failed;
    ini += "\n[model]\nid = " + hex(idWheel) + "\nfile = models\\empty.glb\n";   // HOTD2's wheels are in the body
    ini += "\n[model]\n; PC models: the car body 1d36 (driving and parked, its door drawn apart) = the parked body\n"
           "models = pc\nid = 1d36\nfile = models\\" + outs[1].file + "\n"
           "\n[model]\n; PC models: the door 1d37 (also drawn while driving: no glass in its window)\n"
           "models = pc\nid = 1d37\nfile = models\\car_pc_door_o1d37.glb\n";
    notes.clear();
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2

// HOTD2 add-on: the recap's event table (evt_walk.h).
#include "addon/hotd2/evt_walk.h"

#include <algorithm>
#include <cstring>

namespace hotd::hotd2 {

namespace {

constexpr uint32_t kStageBase = 0x0CEB5A00;   // the file's pointers (Dreamcast addresses) minus this = offsets

// how long an instruction is: its bytes, or one of these
enum : int { kList = -1, kPp = -2, kEnv20 = -3, kEnvi = -4, kBlock30 = -5 };
const std::map<uint32_t, int>& lengths()
{
    static const std::map<uint32_t, int> m = [] {
        std::map<uint32_t, int> o;
        for (uint32_t i = 1; i <= 0x0D; ++i) o[i] = kList;
        o[0x0E] = 24, o[0x0F] = kList, o[0x10] = kList, o[0x11] = kList, o[0x12] = kList, o[0x13] = kList;
        o[0x14] = 8, o[0x15] = 8, o[0x16] = 16, o[0x17] = 16, o[0x18] = 12, o[0x19] = 12;
        for (uint32_t i = 0x1A; i <= 0x1F; ++i) o[i] = 8;
        o[0x20] = kEnv20, o[0x21] = kEnvi, o[0x22] = 8, o[0x23] = kEnvi, o[0x24] = kEnv20, o[0x25] = kEnvi, o[0x26] = 8,
        o[0x27] = kEnvi, o[0x28] = 8, o[0x29] = 8, o[0x2B] = 4, o[0x2C] = 8, o[0x2D] = 8, o[0x2E] = 4, o[0x2F] = 8,
        o[0x30] = kBlock30, o[0x31] = 8, o[0x32] = 8, o[0x33] = 12, o[0x35] = 8, o[0x36] = 8, o[0x37] = 8, o[0x38] = 8,
        o[0x39] = 16, o[0x3A] = 8, o[0x3B] = 16, o[0x3D] = 16, o[0x3E] = 8, o[0x3F] = 4, o[0x40] = 4;
        for (uint32_t i = 0x41; i <= 0x46; ++i) o[i] = 8;
        o[0x47] = 4, o[0x48] = 8, o[0x49] = kPp, o[0x4A] = kPp, o[0x4B] = kPp, o[0x4D] = 4, o[0x4E] = 4, o[0x4F] = 4;
        for (uint32_t i = 0x50; i <= 0x57; ++i) o[i] = 8;
        o[0x58] = 4, o[0x59] = 4, o[0x5A] = 4, o[0x5B] = 4, o[0x5C] = 4, o[0x5D] = 12, o[0x5E] = 8, o[0x5F] = 20;
        return o;
    }();
    return m;
}

struct File {
    const std::vector<uint8_t>& d;
    bool ok = true;
    uint32_t u32(uint64_t at)
    {
        if (at + 4 > d.size()) return ok = false, 0xFFFFFFFFu;
        return uint32_t(d[at]) | uint32_t(d[at + 1]) << 8 | uint32_t(d[at + 2]) << 16 | uint32_t(d[at + 3]) << 24;
    }
    uint16_t u16(uint64_t at) const { return at + 2 <= d.size() ? uint16_t(d[at] | d[at + 1] << 8) : 0; }
    float f32(uint64_t at)
    {
        const uint32_t v = u32(at);
        float f;
        std::memcpy(&f, &v, 4);
        return f;
    }
    int length(uint32_t a)
    {
        const auto it = lengths().find(u32(a));
        if (it == lengths().end()) return 0;
        const int k = it->second;
        if (k > 0) return k;
        if (k == kList || k == kPp) {
            const uint32_t end = k == kList ? 0xFFFFFFFFu : 0xFFFFFFFEu;
            uint32_t n = 1;
            while (ok && n < 4096 && u32(a + 4ull * n) != end) ++n;
            return int(4 * (n + 1));
        }
        const uint32_t sub = u32(a + 4);
        if (k == kEnv20) return sub == 5 || sub == 9 ? 20 : sub <= 10 ? 12 : 8;
        if (k == kEnvi) return sub <= 10 ? 16 : 8;
        const int32_t n = int32_t(sub);
        return n >= 0 && n < 4096 ? (n / 16) * 4 + 8 : 0;
    }
};

RecapActor actorAt(File& f, uint32_t at)
{
    RecapActor r;
    r.at = at;
    r.type = f.u32(at);
    for (int i = 0; i < 3; ++i) r.pos[i] = f.f32(at + 8ull + 4 * i);
    r.yaw = double(int32_t(f.u32(at + 24ull))) * 360.0 / 65536.0;
    for (uint64_t o = at + 36ull; o + 2 <= f.d.size() && r.params.size() < 64; o += 2) {
        const uint16_t v = f.u16(o);
        if (v == 0xFFFF) break;
        r.params.push_back(v);
    }
    if (r.type == 0x24 && r.params.size() > 5) {
        r.kind = r.params[2] & 0xFF, r.sub = r.params[2] >> 8, r.motion = r.params[5];
    } else if (r.params.size() > 10) {
        r.kind = r.params[0] & 0xFF, r.motion = r.params[10];
        r.walks = true;
        r.path = (uint32_t(r.params[7]) << 16 | r.params[6]) - kStageBase;
    } else {
        f.ok = false;
    }
    return r;
}

} // namespace

bool walkRecap(const std::vector<uint8_t>& d, RecapTimeline& out, std::string& err)
{
    File f{d};
    out = {};
    int T = 0, camStart = 0, camTick = 0, camEnd = 0, black = -1;
    std::array<int, 3> fog{151, 0, 0};
    std::map<uint32_t, float> env{{0, -500.f}, {1, 3000.f}, {6, 0.9f}, {7, 0.4f}, {8, 0.2f}, {10, 1.f}};
    std::map<uint32_t, float> actor{{6, 0.9f}, {7, 0.4f}, {8, 0.2f}, {10, 1.f}};
    auto emit = [&] {
        out.env.push_back({T, fog, 2 * env[0], 2 * env[1]});
        out.light.push_back({T, {env[6], env[7], env[8]}, env[10]});
        if (env[10] == 0 && black < 0) black = T;
        else if (env[10] > 0 && black >= 0) out.black.push_back({black, T - 1}), black = -1;
    };

    // the first scene's variants (variant 0 only chooses the next one)
    const uint32_t scene = f.u32(0) - kStageBase;
    std::vector<uint32_t> variants;
    for (uint64_t v = scene; f.ok && variants.size() < 64; v += 4) {
        const uint32_t q = f.u32(v);
        if (q == 0xFFFFFFFFu) break;
        variants.push_back(q - kStageBase);
    }
    for (size_t vi = 1; f.ok && vi < variants.size(); ++vi) {
        bool dirty = false;
        std::vector<size_t> mine;
        uint32_t a = variants[vi];
        for (int guard = 0; f.ok && guard < 4000; ++guard) {
            const uint32_t op = f.u32(a);
            const int n = f.length(a);
            if (n < 4) {
                err = "adv2evtbl.bin: an unknown instruction";
                return false;
            }
            auto arg = [&](int i) { return f.u32(a + 4ull * uint32_t(i + 1)); };
            auto real = [&](uint32_t pointer) { return f.f32(uint64_t(pointer - kStageBase)); };
            if (op == 0x20) {   // env_set
                if (arg(0) == 5) fog = {int(arg(1)), int(arg(2)), int(arg(3))};
                else env[arg(0)] = real(arg(1));
                dirty = true;
            } else if (op == 0x24) {   // the actors' light
                actor[arg(0)] = real(arg(1));
                out.actorLight.push_back({T, {actor[6], actor[7], actor[8]}, actor[10]});
            } else if (op == 0x19) {
                out.actorTurn.push_back({T, arg(0), arg(1)});
            } else {
                if (dirty) emit(), dirty = false;
                switch (op) {
                case 0x1B: out.sky.push_back({T, false, int(arg(0))}); break;
                case 0x1C: out.sky.push_back({T, true, int(arg(0))}); break;
                case 0x50: out.loaded.push_back({T, int(arg(0))}); break;
                case 0x18: out.lightTurn.push_back({T, arg(0), arg(1)}); break;
                case 0x29: out.sections.push_back({T, int(arg(0))}); break;
                case 0x30: {   // cam_queue {64, start, end, camera}
                    const int start = int(arg(1)), end = int(arg(2));
                    camStart = T, camTick = start, camEnd = T + (end - start);
                    out.cams.push_back({T, camEnd, start, int(arg(3))});
                    break;
                }
                case 0x41: T = std::max(T, camStart + int(arg(0)) - camTick); break;
                case 0x40: T = std::max(T, camEnd); break;
                case 0x42: T += int(arg(0)); break;
                case 0x45: T += 150; break;   // (the date caption: about 2.5 s)
                case 0x2D: out.voices.push_back({T, int(arg(0))}); break;
                case 0x38:
                case 0x39: out.sounds.push_back({T, arg(0)}); break;
                case 0x0B:   // spawn0b
                    for (int i = 0; 4 * (i + 1) < n; ++i) {
                        const uint32_t p = arg(i);
                        if (p == 0xFFFFFFFFu) continue;
                        RecapActor r = actorAt(f, p - kStageBase);
                        r.from = T, r.variant = int(vi);
                        mine.push_back(out.actors.size());
                        out.actors.push_back(std::move(r));
                    }
                    break;
                default: break;
                }
            }
            if (op == 0x4E || op == 0x4F) break;   // halt, next_variant
            if (T < 0 || T > 100000) f.ok = false;
            a += uint32_t(n);
        }
        if (dirty) emit();
        for (size_t i : mine) out.actors[i].to = std::max(T, out.actors[i].from);   // (stays to its variant's end)
    }
    if (black >= 0) out.black.push_back({black, T + 1});
    out.length = T + 1;
    if (!f.ok || out.cams.empty()) {
        err = "adv2evtbl.bin cannot be read";
        return false;
    }
    return true;
}

std::vector<std::pair<int, int>> walkerSteps(const std::vector<uint8_t>& d, uint32_t at, int first)
{
    // 2,1,M: start with M; 4,1,0x13,N: keep it N frames; 3,3,M / 3,0x14,M: change to M; 4,2: wait its end; 0x10,a,b,c: unknown
    File f{d};
    std::vector<uint16_t> v(96);
    for (size_t i = 0; i < v.size(); ++i) v[i] = f.u16(uint64_t(at) + 2 * i);
    std::vector<std::pair<int, int>> steps;
    int cur = first;
    for (size_t i = 3; i < v.size();) {
        const uint16_t c = v[i];
        if (c == 4 && i + 3 < v.size() && v[i + 1] == 1) steps.push_back({cur, v[i + 3]}), i += 4;
        else if (c == 3 && i + 2 < v.size() && (v[i + 1] == 3 || v[i + 1] == 0x14)) cur = v[i + 2], i += 3;
        else if (c == 4 && i + 1 < v.size() && v[i + 1] == 2) steps.push_back({cur, -1}), i += 2;
        else if (c == 0x10) i += 4;
        else if (c == 0x25 && i + 1 < v.size() && v[i + 1] == 0) break;   // (the next record)
        else ++i;
    }
    return steps;
}

} // namespace hotd::hotd2

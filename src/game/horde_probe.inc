// horde_probe.inc (horde2, 2026-12-17; testing only, HOTD_HORDE_SMOOTH=1): measures how smooth Horde looks, in the plain
// game too (the Arcade reference). Included by horde.cpp inside its anonymous namespace; prints `HSM` lines.
//  - pops: a creature whose first frame inside the view frustum (the camera's 384 x 224 view, focal 496) comes within
//    kPopAge frames of its appearance (a copy set going / an original spawned) = it appeared in view instead of walking
//    in (a copy that is under 25 % faded in at that frame is no pop: Horde fades its copies in). Counted by who (copy / original) and by distance (< 150 units: close enough to see it come from nowhere).
//  - camera: the view's rotation (degrees) and position change each frame in play (mode 4, no letterbox): max, p99, p99.9.
//  - motion: per frame, for the creatures in view that walk: heading change (turns over 22.5 degrees in one frame),
//    position jumps over 8 units (a place set, not walked), and heading flip-flops (two turns of opposite sign over 6 degrees
//    in a row: jitter).
// Every kPrintEvery frames and at the last one: the totals (`HSM total ...`).
struct SmoothTrack { uint32_t task = 0, serial = 0; bool copy = false; uint64_t born = 0; bool seen = false, have = false; float p[3] = {0, 0, 0}; int32_t h = 0; int lastTurn = 0;
                     const char* org = ""; float bornBear = 0, bornDist = 0; uint64_t slotAt = 0; float slotBear = 0, slotDist = 0; bool held = false; };
// horde3 (2026-12-17): where a copy came from (set by horde.cpp when it is set going: lane / pioneer / moved / placed / stand) and the camera turns it is in
std::map<uint32_t, const char*> gSmOrigin;
struct BigTurn { bool on = false; uint64_t start = 0; float peak = 0, sum = 0; int len = 0; bool onCopy = false; std::vector<uint32_t> tasks; };
float gRing[10] = {}; int gRi = 0;
BigTurn gBig; long long gBigTotal = 0, gBigCopy = 0;
// horde3: each copy that takes an attack position: the camera's turn over the next 30 frames (HSMSLOT)
struct SlotWatch { uint32_t task; const char* org; uint64_t at, age; float bornBear, bornDist, bear, dist; int n; float sum, peak; int chapter, event; float pre10 = 0, r[10] = {}, max10 = 0; };
std::vector<SlotWatch> gSlotW; long long gSlotN = 0, gSlotBig = 0, gSlotNo = 0, gSlotBigO = 0;   // (copies / originals)
struct SmoothTotals {
    long long popCopy = 0, popOrig = 0, popCopyNear = 0, popOrigNear = 0, firstCopy = 0, firstOrig = 0;
    long long turnSnap[2] = {0, 0}, jump[2] = {0, 0}, flip[2] = {0, 0}, frames[2] = {0, 0}, slide[2] = {0, 0};
    float maxTurn[2] = {0, 0}, maxStep[2] = {0, 0};
    std::vector<float> rot, move, rotStop, rotCopyHeld;   // rotCopyHeld: the stop frames while a copy holds attack position 0-3 (the look-at-the-attackers sub-state turns to its aim point)   // rotStop: the frames at a stop (camera_stopped 2: the look-at-the-attackers turns)
    long long camFrames = 0, rotOver3 = 0, lookAtCopy = 0;   // lookAtCopy: stop frames the camera looks where a copy is held
    int printed = 0;
};
SmoothTotals gSm;
std::vector<SmoothTrack> gSmTracks;
float gSmCamPrev[12];
bool gSmCamHave = false;
int gSmSegShake = 0; int gSmSegLen = 0; float gSmSegPeak = 0; uint64_t gSmSegStart = 0; long long gSmSegs = 0;   // runs of frames over 3 degrees (a camera turn): `HSMSEG`
bool smoothOn() { static const bool s = std::getenv("HOTD_HORDE_SMOOTH") != nullptr; return s; }
float smoothPct(std::vector<float> v, double q)
{
    if (v.empty())
        return 0.0f;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, size_t(q * double(v.size())))];
}
float smoothBearing(const float* m, float dx, float dz)   // the angle between the camera's look direction (horizontal) and the way to (dx, dz), degrees
{
    const float fl = std::max(1e-4f, std::hypot(m[2], m[8])), dl = std::max(1e-4f, std::hypot(dx, dz));
    return std::acos(std::clamp((m[2] * dx + m[8] * dz) / (fl * dl), -1.0f, 1.0f)) * 57.29578f;
}
void smoothPrint(const Runtime& rt, const char* tag)
{
    const SmoothTotals& s = gSm;
    std::printf("HSMBIGTOTAL %llu big camera turns %lld, with a copy holding / just holding a position %lld; copies that took a position %lld, camera (calm before) big in the 30 frames after %lld; originals %lld, %lld\n", (unsigned long long)rt.frameCount, gBigTotal, gBigCopy, gSlotN, gSlotBig, gSlotNo, gSlotBigO);
    std::printf("HSM %s %llu pops: copies %lld (within 150: %lld) of %lld first-seen, originals %lld (%lld) of %lld | camera rot deg max %.2f p99 %.3f p99.9 %.3f "
                "(%lld frames, %lld turns over 3 deg), at stops (%zu frames) max %.2f p99 %.3f p99.9 %.3f, with a copy holding an attack position (%zu frames, camera looking at a copy %lld) max %.2f p99 %.3f mean %.3f, move max %.2f p99 %.3f | copies: turn>22deg %lld max %.1f deg, jumps>8 %lld max %.1f, flips %lld of %lld frames, slides %lld "
                "| originals: turn>22deg %lld max %.1f, jumps %lld max %.1f, flips %lld of %lld frames\n",
                tag, (unsigned long long)rt.frameCount, s.popCopy, s.popCopyNear, s.firstCopy, s.popOrig, s.popOrigNear, s.firstOrig,
                smoothPct(s.rot, 1.0), smoothPct(s.rot, 0.99), smoothPct(s.rot, 0.999), s.camFrames, gSmSegs, s.rotStop.size(), smoothPct(s.rotStop, 1.0), smoothPct(s.rotStop, 0.99), smoothPct(s.rotStop, 0.999), s.rotCopyHeld.size(), s.lookAtCopy, smoothPct(s.rotCopyHeld, 1.0), smoothPct(s.rotCopyHeld, 0.99), s.rotCopyHeld.empty() ? 0.0f : std::accumulate(s.rotCopyHeld.begin(), s.rotCopyHeld.end(), 0.0f) / float(s.rotCopyHeld.size()), smoothPct(s.move, 1.0),
                smoothPct(s.move, 0.99), s.turnSnap[1], s.maxTurn[1], s.jump[1], s.maxStep[1], s.flip[1], s.frames[1], s.slide[1], s.turnSnap[0], s.maxTurn[0],
                s.jump[0], s.maxStep[0], s.flip[0], s.frames[0]);
}
void smoothProbe(const Runtime& rt, const std::vector<HordeMode::Made>& made)
{
    constexpr uint64_t kPopAge = 12;
    constexpr uint32_t kRoutineNop = 0x14E90;
    const bool play = rt.mem.at<int16_t>(G::game_mode) == 4 && rt.letterbox == 0;
    const float* m = rt.camera;
    if (play && gSmCamHave) {
        // relative rotation R1 R0^T: cos(angle) = (trace - 1) / 2 (the 3 x 3 columns)
        float tr = 0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                tr += m[3 * j + i] * gSmCamPrev[3 * j + i];
        const float rot = std::acos(std::clamp((tr - 1.0f) * 0.5f, -1.0f, 1.0f)) * 57.29578f;
        const float cw[3] = {-(m[0] * m[9] + m[1] * m[10] + m[2] * m[11]), -(m[3] * m[9] + m[4] * m[10] + m[5] * m[11]), -(m[6] * m[9] + m[7] * m[10] + m[8] * m[11])};
        const float* q = gSmCamPrev;
        const float pw[3] = {-(q[0] * q[9] + q[1] * q[10] + q[2] * q[11]), -(q[3] * q[9] + q[4] * q[10] + q[5] * q[11]), -(q[6] * q[9] + q[7] * q[10] + q[8] * q[11])};
        const float mv = std::hypot(cw[0] - pw[0], cw[1] - pw[1], cw[2] - pw[2]);
        gSm.rot.push_back(rot), gSm.move.push_back(mv);
        bool onCopyFrame = false;
        if (rt.mem.u32(G::camera_stopped) == 2)
        {
            gSm.rotStop.push_back(rot);
            bool copyHeld = false;
            for (uint32_t s = 0; s < 4; ++s)
                if (rt.mem.at<uint8_t>(G::attack_slots + s * 0x14) != 0) {
                    const uint32_t h = rt.mem.u32(G::attack_slots + s * 0x14 + 4);
                    for (const HordeMode::Made& t : made)
                        if (t.copy && t.task == h && t.serial != 0 && rt.mem.u32(t.task + 8) == t.serial)
                            copyHeld = true;
                }
            if (copyHeld)
                gSm.rotCopyHeld.push_back(rot);
            {   // (the look-at point the camera eases to now is a copy's aim point, or the midpoint of a pair with a copy in it)
                float aim[4][3] = {};
                bool tk[4] = {}, cp[4] = {};
                for (uint32_t s = 0; s < 4; ++s) {
                    tk[s] = rt.mem.at<uint8_t>(G::attack_slots + s * 0x14) != 0;
                    const uint32_t h = rt.mem.u32(G::attack_slots + s * 0x14 + 4);
                    for (int k = 0; k < 3; ++k)
                        aim[s][k] = rt.mem.f32(h + 0x2D4 + 4 * uint32_t(k));
                    for (const HordeMode::Made& t : made)
                        if (t.copy && t.task == h && t.serial != 0 && rt.mem.u32(t.task + 8) == t.serial)
                            cp[s] = true;
                }
                const uint32_t la = G::game_cam_attackers_look;
                const auto at = [&](const float* p) { return std::abs(rt.mem.f32(la) - p[0]) < 0.05f && std::abs(rt.mem.f32(la + 4) - p[1]) < 0.05f && std::abs(rt.mem.f32(la + 8) - p[2]) < 0.05f; };
                bool onCopy = false;
                for (uint32_t s = 0; s < 4; ++s)
                    onCopy = onCopy || (tk[s] && cp[s] && at(aim[s]));
                for (uint32_t s = 0; s < 4; s += 2)
                    if (tk[s] && tk[s + 1] && (cp[s] || cp[s + 1])) {
                        const float mid[3] = {(aim[s][0] + aim[s + 1][0]) / 2, (aim[s][1] + aim[s + 1][1]) / 2, (aim[s][2] + aim[s + 1][2]) / 2};
                        onCopy = onCopy || at(mid);
                    }
                gSm.lookAtCopy += onCopy ? 1 : 0;
                onCopyFrame = onCopy;
            }
        }
        if (static const char* cf = std::getenv("HOTD_HORDE_CAMFOLLOW"); cf && rt.frameCount >= std::strtoull(cf, nullptr, 10) && rt.frameCount < std::strtoull(cf, nullptr, 10) + 24)   // (testing: each frame from F)
            std::printf("HSMCF %llu rot %.2f move %.2f stopped %u shake %u enemies %d alive %d event %d slots %d%d%d%d sub %u look %.0f %.0f %.0f\n", (unsigned long long)rt.frameCount, rot, mv, rt.mem.u32(G::camera_stopped), rt.mem.u32(G::shake_timer), int(rt.mem.at<int16_t>(G::enemy_count)), int(rt.mem.at<uint16_t>(G::enemies_alive)), int(rt.mem.at<int8_t>(G::event_index)), rt.mem.at<uint8_t>(G::attack_slots), rt.mem.at<uint8_t>(G::attack_slots + 0x14), rt.mem.at<uint8_t>(G::attack_slots + 0x28), rt.mem.at<uint8_t>(G::attack_slots + 0x3C), rt.mem.u32(G::camera_drive_flag), rt.mem.f32(G::game_cam_attackers_look), rt.mem.f32(G::game_cam_attackers_look + 4), rt.mem.f32(G::game_cam_attackers_look + 8));
        if (static const char* cf2 = std::getenv("HOTD_HORDE_CAMFOLLOW"); cf2 && rt.frameCount >= std::strtoull(cf2, nullptr, 10) && rt.frameCount < std::strtoull(cf2, nullptr, 10) + 24)
            for (uint32_t s = 0; s < 4; ++s)
                if (rt.mem.at<uint8_t>(G::attack_slots + s * 0x14) != 0) {
                    const uint32_t h = rt.mem.u32(G::attack_slots + s * 0x14 + 4);
                    std::printf("   slot %u holder %X routine %X type %d at %.0f %.0f %.0f aim %.0f %.0f %.0f; camera %.0f %.0f %.0f look dir %.2f %.2f %.2f\n", s, h, rt.mem.u32(h), int(rt.mem.at<int16_t>(h + 0xCC)), rt.mem.f32(h + 0x20), rt.mem.f32(h + 0x24), rt.mem.f32(h + 0x28), rt.mem.f32(h + 0x2D4), rt.mem.f32(h + 0x2D8), rt.mem.f32(h + 0x2DC), -(m[0] * m[9] + m[1] * m[10] + m[2] * m[11]), -(m[3] * m[9] + m[4] * m[10] + m[5] * m[11]), -(m[6] * m[9] + m[7] * m[10] + m[8] * m[11]), m[2], m[5], m[8]);
                }
        {   // horde3: big camera turns (over 8 degrees in a frame, or over 30 degrees in 10 frames) and the copies holding / just holding a position
            gRing[gRi++ % 10] = rot;
            for (size_t i = 0; i < gSlotW.size();) {   // (horde3: the camera over the 30 frames after a copy took an attack position)
                SlotWatch& w = gSlotW[i];
                w.sum += rot, w.peak = std::max(w.peak, rot);
                w.r[w.n % 10] = rot;
                if (w.n >= 9)
                    w.max10 = std::max(w.max10, std::accumulate(w.r, w.r + 10, 0.0f));
                if (++w.n < 30) {
                    ++i;
                    continue;
                }
                const bool isOrig = w.org[0] == 'o';
                (isOrig ? gSlotNo : gSlotN)++;
                const bool bigW = w.peak > 8.0f || w.max10 > 30.0f;
                (isOrig ? gSlotBigO : gSlotBig) += bigW && w.pre10 < 6.0f ? 1 : 0;
                std::printf("HSMSLOT %llu %s chapter %d event %d age %llu bornBear %.0f bornDist %.0f slotBear %.0f slotDist %.0f camera30 pre10 %.1f max10 %.1f peak %.1f%s\n", (unsigned long long)w.at, w.org,
                            w.chapter, w.event, (unsigned long long)w.age, w.bornBear, w.bornDist, w.bear, w.dist, w.pre10, w.max10, w.peak, bigW ? (w.pre10 < 6.0f ? " BIG" : " BIG-already-turning") : "");
                gSlotW.erase(gSlotW.begin() + std::ptrdiff_t(i));
            }
            float s10 = 0;
            for (float r : gRing)
                s10 += r;
            static const float bigDeg = std::getenv("HOTD_HORDE_BIGDEG") ? float(std::atof(std::getenv("HOTD_HORDE_BIGDEG"))) : 8.0f;   // (testing: lower it to see smaller turns; 10 frames: 30 degrees at the default)
            const bool big = rot > bigDeg || (s10 > bigDeg * 3.75f && rot > 2.0f);
            if (big) {
                if (!gBig.on)
                    gBig = BigTurn{true, rt.frameCount, 0, 0, 0, false, {}};
                gBig.peak = std::max(gBig.peak, rot), gBig.sum += rot, ++gBig.len;
                gBig.onCopy = gBig.onCopy || onCopyFrame;
                for (const SmoothTrack& k : gSmTracks)
                    if (k.copy && (k.held || (k.slotAt && rt.frameCount - k.slotAt < 60)) && std::find(gBig.tasks.begin(), gBig.tasks.end(), k.task) == gBig.tasks.end())
                        gBig.tasks.push_back(k.task);
            } else if (gBig.on) {
                ++gBigTotal;
                if (!gBig.tasks.empty())
                    ++gBigCopy;
                std::printf("HSMBIG %llu len %d peak %.1f sum %.1f chapter %d event %d lookAtCopy %d copies %zu:", (unsigned long long)gBig.start, gBig.len, gBig.peak, gBig.sum,
                            int(rt.mem.at<int8_t>(G::chapter)), int(rt.mem.at<int8_t>(G::event_index)), gBig.onCopy ? 1 : 0, gBig.tasks.size());
                for (uint32_t t : gBig.tasks)
                    for (const SmoothTrack& k : gSmTracks)
                        if (k.task == t && k.copy)
                            std::printf(" [%s born %llu age %llu bornBear %.0f bornDist %.0f slotAt %llu slotBear %.0f slotDist %.0f]", k.org, (unsigned long long)k.born,
                                        (unsigned long long)(gBig.start - k.born), k.bornBear, k.bornDist, (unsigned long long)k.slotAt, k.slotBear, k.slotDist);
                std::printf("\n");
                gBig = BigTurn{};
            }
        }
        ++gSm.camFrames;
        // (a turn = a run of frames over 3 degrees: its start, length and peak, `HSMSEG`, ended by a quieter frame)
        if (rot > 3.0f) {
            if (gSmSegLen++ == 0)
                gSmSegShake = 0;
            if (gSmSegLen == 1)
                gSmSegStart = rt.frameCount, gSmSegPeak = 0;
            gSmSegPeak = std::max(gSmSegPeak, rot);
            gSmSegShake = std::max(gSmSegShake, int(rt.mem.u32(G::shake_timer)));
        } else if (gSmSegLen > 0) {
            ++gSmSegs;
            std::printf("HSMSEG %llu len %d peak %.2f chapter %d event %d shake %d\n", (unsigned long long)gSmSegStart, gSmSegLen, gSmSegPeak,
                        int(rt.mem.at<int8_t>(G::chapter)), int(rt.mem.at<int8_t>(G::event_index)), gSmSegShake);
            gSmSegLen = 0;
        }
        if (rot > 3.0f) {
            ++gSm.rotOver3;
            if (gSm.printed++ < 0) {
                int inView = 0;
                float nearest = 1e9f;
                for (const HordeMode::Made& t : made) {
                    if (t.serial == 0 || rt.mem.u32(t.task + 8) != t.serial || rt.mem.u32(t.task) == kRoutineNop)
                        continue;
                    const float vz = m[2] * rt.mem.f32(t.task + 0x20) + m[5] * rt.mem.f32(t.task + 0x24) + m[8] * rt.mem.f32(t.task + 0x28) + m[11];
                    if (vz > 0)
                        ++inView, nearest = std::min(nearest, std::hypot(rt.mem.f32(t.task + 0x20) - cw[0], rt.mem.f32(t.task + 0x28) - cw[2]));
                }
                std::printf("HSMCAM %llu rot %.2f move %.2f chapter %d event %d stopped %u shots %u creatures in front %d nearest %.0f\n",
                            (unsigned long long)rt.frameCount, rot, mv, int(rt.mem.at<int8_t>(G::chapter)), int(rt.mem.at<int8_t>(G::event_index)),
                            rt.mem.u32(G::camera_stopped), rt.mem.u32(G::shot_enable), inView, nearest);
            }
        }
    }
    if (play) {
        std::copy(m, m + 12, gSmCamPrev);
        gSmCamHave = true;
    } else
        gSmCamHave = false;
    if (play) {   // (horde3: which copies hold an attack position now, and when each first did)
        for (SmoothTrack& k : gSmTracks)
            k.held = false;
        for (uint32_t s = 0; s < 4; ++s)
            if (rt.mem.at<uint8_t>(G::attack_slots + s * 0x14) != 0) {
                const uint32_t h = rt.mem.u32(G::attack_slots + s * 0x14 + 4);
                for (SmoothTrack& k : gSmTracks)
                    if (k.task == h && rt.mem.u32(h + 8) == k.serial) {
                        k.held = true;
                        if (k.slotAt == 0) {
                            const float cx0 = -(m[0] * m[9] + m[1] * m[10] + m[2] * m[11]), cz0 = -(m[6] * m[9] + m[7] * m[10] + m[8] * m[11]);
                            k.slotAt = rt.frameCount;
                            k.slotBear = smoothBearing(m, rt.mem.f32(h + 0x20) - cx0, rt.mem.f32(h + 0x28) - cz0);
                            k.slotDist = std::hypot(rt.mem.f32(h + 0x20) - cx0, rt.mem.f32(h + 0x28) - cz0);
                            gSlotW.push_back({k.task, k.org, rt.frameCount, rt.frameCount - k.born, k.bornBear, k.bornDist, k.slotBear, k.slotDist, 0, 0, 0, int(rt.mem.at<int8_t>(G::chapter)), int(rt.mem.at<int8_t>(G::event_index)), std::accumulate(gRing, gRing + 10, 0.0f)});
                        }
                    }
            }
    }
    // the creatures
    for (const HordeMode::Made& t : made) {
        if (t.serial == 0 || rt.mem.u32(t.task + 8) != t.serial)
            continue;
        SmoothTrack* tr = nullptr;
        for (SmoothTrack& k : gSmTracks)
            if (k.task == t.task && k.serial == t.serial)
                tr = &k;
        if (!tr) {
            gSmTracks.push_back({t.task, t.serial, t.copy, t.born});
            tr = &gSmTracks.back();
            {   // (horde3: where it began, relative to the camera: bearing off the look direction in degrees, and distance)
                const float cx0 = -(m[0] * m[9] + m[1] * m[10] + m[2] * m[11]), cz0 = -(m[6] * m[9] + m[7] * m[10] + m[8] * m[11]);
                tr->bornBear = smoothBearing(m, rt.mem.f32(t.task + 0x20) - cx0, rt.mem.f32(t.task + 0x28) - cz0);
                tr->bornDist = std::hypot(rt.mem.f32(t.task + 0x20) - cx0, rt.mem.f32(t.task + 0x28) - cz0);
                const auto o = gSmOrigin.find(t.task);
                tr->org = !t.copy ? "orig" : o != gSmOrigin.end() ? o->second : "lane";
            }
        }
        if (rt.mem.u32(t.task) == kRoutineNop || !play)
            continue;
        const float p[3] = {rt.mem.f32(t.task + 0x20), rt.mem.f32(t.task + 0x24), rt.mem.f32(t.task + 0x28)};
        const float vx = m[0] * p[0] + m[3] * (p[1] + 12) + m[6] * p[2] + m[9], vy = m[1] * p[0] + m[4] * (p[1] + 12) + m[7] * p[2] + m[10],
                    vz = m[2] * p[0] + m[5] * (p[1] + 12) + m[8] * p[2] + m[11];
        const bool inView = vz > 2.0f && std::abs(vx) < vz * 192.0f / 496.0f + 12.0f && std::abs(vy) < vz * 112.0f / 496.0f + 14.0f;
        const float cx = -(m[0] * m[9] + m[1] * m[10] + m[2] * m[11]), cz = -(m[6] * m[9] + m[7] * m[10] + m[8] * m[11]);
        const float dist = std::hypot(p[0] - cx, p[2] - cz);
        const int w = tr->copy ? 1 : 0;
        if (inView && !tr->seen) {
            tr->seen = true;
            const uint64_t age = rt.frameCount - tr->born;
            (tr->copy ? gSm.firstCopy : gSm.firstOrig)++;
            if (age <= kPopAge) {
                (tr->copy ? gSm.popCopy : gSm.popOrig)++;
                if (dist < 150.0f)
                    (tr->copy ? gSm.popCopyNear : gSm.popOrigNear)++;
                std::printf("HSMPOP %llu %s task %X age %llu dist %.0f view %.0f %.0f %.0f type %d state %d sub %d chapter %d event %d stopped %u\n",
                            (unsigned long long)rt.frameCount, tr->copy ? "copy" : "original", t.task, (unsigned long long)age, dist, vx, vy, vz,
                            int(rt.mem.at<int16_t>(t.task + 0xCC)), int(rt.mem.at<int16_t>(t.task + 0x5C)), int(rt.mem.at<int16_t>(t.task + 0x60)),
                            int(rt.mem.at<int8_t>(G::chapter)), int(rt.mem.at<int8_t>(G::event_index)), rt.mem.u32(G::camera_stopped));
            }
        }
        const int32_t h = int32_t(rt.mem.u32(t.task + 0x30) & 0xFFFF);
        if (inView && tr->have) {
            ++gSm.frames[w];
            const float step = std::hypot(p[0] - tr->p[0], p[2] - tr->p[2]);
            int32_t d = (h - tr->h) & 0xFFFF;
            if (d > 0x8000)
                d -= 0x10000;
            const float deg = std::abs(float(d)) * 360.0f / 65536.0f;
            if (deg > 22.5f) {
                ++gSm.turnSnap[w];
                if (gSm.turnSnap[w] <= 5 && w)
                    std::printf("HSMTURN %llu copy task %X turn %.1f deg state %d sub %d dist %.0f\n", (unsigned long long)rt.frameCount, t.task, deg,
                                int(rt.mem.at<int16_t>(t.task + 0x5C)), int(rt.mem.at<int16_t>(t.task + 0x60)), dist);
            }
            gSm.maxTurn[w] = std::max(gSm.maxTurn[w], deg);
            {   // (a slide: it moves over 0.25 units a frame in a state that does not walk, alive: states 1 / 3 / 5 walk, 6 and up fall / die)
                const int st = int(rt.mem.at<int16_t>(t.task + 0x5C));
                if (step > 0.25f && step < 8.0f && (st == 0 || st == 2 || st == 4) && rt.mem.u32(t.task) == A::F::enemy_main) {
                    ++gSm.slide[w];
                    if (gSm.slide[w] <= 4 && w)
                        std::printf("HSMSLIDE %llu copy task %X step %.2f state %d sub %d dist %.0f\n", (unsigned long long)rt.frameCount, t.task, step, st, int(rt.mem.at<int16_t>(t.task + 0x60)), dist);
                }
            }
            if (step > 8.0f)
                ++gSm.jump[w];
            gSm.maxStep[w] = std::max(gSm.maxStep[w], step);
            const int sgn = deg > 6.0f ? (d > 0 ? 1 : -1) : 0;
            if (sgn != 0 && tr->lastTurn == -sgn)
                ++gSm.flip[w];
            if (sgn != 0 || deg < 1.0f)
                tr->lastTurn = sgn;
        }
        tr->have = inView, tr->h = h;
        std::copy(p, p + 3, tr->p);
    }
    if (rt.frameCount % 3000 == 0) {
        gSmTracks.erase(std::remove_if(gSmTracks.begin(), gSmTracks.end(),
                                       [&](const SmoothTrack& k) { return rt.mem.u32(k.task + 8) != k.serial || rt.mem.u32(k.task) == 0; }),
                        gSmTracks.end());
        smoothPrint(rt, "total");
    }
}

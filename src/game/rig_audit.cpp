// The mods' rigs audited against HOTD1's motions (rigqa, 2026-12-21). See rig_audit.h.
#include "game/rig_audit.h"

#include "assets/arcade_anim.h"
#include "assets/mods.h"
#include "assets/rig.h"
#include "game/rigswap.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <vector>

namespace hotd::game {

namespace {
constexpr float kStretchLimit = 1.5f, kJawLimit = 0.05f, kHeadMeanLimitDeg = 15.0f;

struct Job {
    std::string mod, file;
    ModPack::RigRepl opt;
    std::vector<int> types;
};

// over the limit and over HOTD1's own body in the same frames (its rigid parts: only a part's drawn scale stretches)
bool stretchFails(float rig, float hotd1) { return rig > kStretchLimit && rig > hotd1 * 1.001f; }

// pictures (HOTD_RIG_AUDIT_DUMP=<rig stem>:<type>:<motion>:<frame>:<file.obj>): that rig posed by that frame, as an OBJ
// (game space; group "stretched": its triangles over the limit, "ok" the others) for a picture of it
void dumpPose(const rig::RigModel& m, const rig::Fit& fit, const rig::GameRig& g, const CreatureAnimations& anim, int type, int motion,
              int frame, const std::string& file)
{
    std::vector<Xform> xf;
    std::vector<float> mats, out;
    if (motion < 0 || motion >= anim.motionCount() || fit.nodeMode) return;
    anim.pose(type, motion, frame, xf);
    const rig::GamePose p = rig::gamePoseOf(g, xf);
    if (!rig::poseRig(m, fit, g, p, mats)) return;
    rig::skinRig(m, mats, out);
    FILE* f = std::fopen(file.c_str(), "w");
    if (!f) return;
    const float k = fit.k * p.scale;
    for (size_t c = 0; c * 3 + 2 < out.size(); ++c) std::fprintf(f, "v %.5f %.5f %.5f\n", out[c * 3], out[c * 3 + 1], out[c * 3 + 2]);
    for (int pass = 0; pass < 2; ++pass) {
        std::fprintf(f, "g %s\n", pass ? "stretched" : "ok");
        for (size_t t = 0; t * 3 + 2 < m.bind.size(); ++t) {
            float worst = 1;
            for (int e = 0; e < 3; ++e) {
                const size_t i = t * 3 + size_t(e), j = t * 3 + size_t((e + 1) % 3);
                const float dx = m.bind[i][0] - m.bind[j][0], dy = m.bind[i][1] - m.bind[j][1], dz = m.bind[i][2] - m.bind[j][2];
                const float lb = std::sqrt(dx * dx + dy * dy + dz * dz) * k;
                if (lb < 1e-4f) continue;
                const float ex = out[i * 3] - out[j * 3], ey = out[i * 3 + 1] - out[j * 3 + 1], ez = out[i * 3 + 2] - out[j * 3 + 2];
                const float s = std::sqrt(ex * ex + ey * ey + ez * ez) / lb;
                worst = std::max(worst, std::max(s, s > 1e-6f ? 1 / s : 1e6f));
            }
            if ((worst > kStretchLimit) == (pass == 1)) std::fprintf(f, "f %zu %zu %zu\n", t * 3 + 1, t * 3 + 2, t * 3 + 3);
        }
    }
    std::fclose(f);
}
} // namespace

int rigAuditMods(const std::string& root, const std::string& regions, const std::string& outPrefix)
{
    CreatureAnimations anim;
    std::string err;
    if (!anim.load(regions, err)) { std::fprintf(stderr, "--rig-audit-mods: %s\n", err.c_str()); return -1; }
    std::vector<Job> jobs;
    for (const ModPack& p : findModPacks(std::vector<std::string>{root})) {
        for (const ModPack::RigRepl& rg : p.rigs) {
            Job j{p.id, rg.file, rg, {}};
            for (const std::string& n : rg.replaces)
                for (int t : rigTypesOf(n))
                    if (std::find(j.types.begin(), j.types.end(), t) == j.types.end()) j.types.push_back(t);
            if (j.types.empty()) j.types = rigTypesOf("rogan");
            jobs.push_back(j);
        }
        for (const ModPack::CharDef& c : p.chars) jobs.push_back({p.id, c.rig, c.opt, {2}});
    }
    if (jobs.empty()) { std::fprintf(stderr, "--rig-audit-mods: no rigs under %s\n", root.c_str()); return -1; }
    FILE* fb = std::fopen((outPrefix + "bodies.tsv").c_str(), "w");
    FILE* fm = std::fopen((outPrefix + "motions.tsv").c_str(), "w");
    if (!fb || !fm) {
        if (fb) std::fclose(fb);
        if (fm) std::fclose(fm);
        std::fprintf(stderr, "--rig-audit-mods: cannot write %s*.tsv\n", outPrefix.c_str());
        return -1;
    }
    std::fprintf(fb, "mod\trig\ttype\tbody\tfit\tsmoothed\tneck_band\trigid_joints\tmotions\tframes\tpct_over_1.5\tstretch\tstretch_bone\tstretch_motion"
                     "\tstretch_frame\thotd1_stretch\tjaw\tjaw_motion\tjaw_frame\tface_corners\tstretch_fail\tjaw_fail"
                     "\tstretch_rigid\trigid_motion\trigid_frame\trigid_fail\tstretch_own\town_motion\town_frame\town_waist_deg\thead_own_mean_deg\thead_fail\n");
    std::fprintf(fm, "mod\trig\ttype\tmotion\tname\tframes\tstretch\tstretch_frame\tpct_over_1.5\thotd1_stretch\tjaw\tjaw_frame\tstretch_fail\tjaw_fail"
                     "\tstretch_rigid\tstretch_own\twaist_deg\n");
    int rows = 0, stretchBad = 0, jawBad = 0, rigidBad = 0, headBad = 0, motionStretchBad = 0, motionJawBad = 0, motionRigidBad = 0;
    float worstStretch = 1, worstJaw = 0, worstRigid = 1, worstHead = 0;
    for (const Job& j : jobs) {
        rig::RigOptions opt;
        opt.scale = j.opt.scale;
        std::copy(j.opt.rotation, j.opt.rotation + 3, opt.rotation);
        opt.joints = j.opt.joints, opt.variants = j.opt.variants, opt.roll = j.opt.roll, opt.fold = j.opt.fold, opt.blend = j.opt.blend;
        opt.attach = j.opt.attach;
        rig::RigModel m;
        if (!rig::loadRig(j.file, opt, rig::kGameForwardZ, m, err)) { std::fprintf(stderr, "%s: %s\n", j.mod.c_str(), err.c_str()); continue; }
        const std::string stem = std::filesystem::path(j.file).stem().string();
        for (int t : j.types) {
            if (t < 0 || t >= anim.typeCount()) continue;
            const rig::GameRig g = rig::buildGameRig(anim, t);
            bool roles = g.ok;
            for (int ro : {rig::kHips, rig::kChest, rig::kHead, rig::kUpperArmL, rig::kUpperArmR, rig::kThighL, rig::kThighR})
                roles = roles && g.nodeOfRole[size_t(ro)] >= 0 && m.boneOfRole[size_t(ro)] >= 0;
            const rig::Fit fit = roles ? rig::fitRig(m, g) : rig::fitNodes(m, g, j.opt.nodes);
            if (!roles && !fit.nodeMode) continue;
            const rig::Audit au = rig::auditRig(m, fit, g, anim, t);
            if (const char* e = std::getenv("HOTD_RIG_AUDIT_DUMP")) {   // (pictures: rigs' frames as OBJs, ';' between them)
                const std::string all = e;
                for (size_t at = 0; at < all.size();) {
                    size_t end = all.find(';', at);
                    if (end == std::string::npos) end = all.size();
                    char st[128] = {}, path[512] = {};
                    int dt = -1, dm = -1, df = 0;
                    if (std::sscanf(all.substr(at, end - at).c_str(), "%127[^:]:%d:%d:%d:%511[^\n]", st, &dt, &dm, &df, path) == 5 && stem == st && dt == t)
                        dumpPose(m, fit, g, anim, t, dm, df, path);
                    at = end + 1;
                }
            }
            const bool sf = stretchFails(au.triWorst.value, au.hotd1Worst.value), jf = au.jawWorst.value > kJawLimit;
            const bool rf = stretchFails(std::max(1.0f, au.rigidWorst.value), au.hotd1Worst.value);
            const bool hf = au.headOwnMeanDeg > kHeadMeanLimitDeg;
            ++rows, stretchBad += sf, jawBad += jf, rigidBad += rf, headBad += hf;
            worstHead = std::max(worstHead, au.headOwnMeanDeg);
            worstStretch = std::max(worstStretch, au.triWorst.value), worstJaw = std::max(worstJaw, au.jawWorst.value);
            worstRigid = std::max(worstRigid, au.rigidWorst.value);
            const std::string bone = au.triWorstBone >= 0 && size_t(au.triWorstBone) < m.bones.size() ? m.bones[size_t(au.triWorstBone)].name : "";
            std::fprintf(fb, "%s\t%s\t%d\t%s\t%s\t%zu\t%zu\t%zu\t%d\t%d\t%.3f\t%.2f\t%s\t%d\t%d\t%.3f\t%.3f\t%d\t%d\t%zu\t%d\t%d\t%.2f\t%d\t%d\t%d\t%.2f\t%d\t%d\t%.1f\t%.1f\t%d\n", j.mod.c_str(),
                         stem.c_str(), t, anim.bodyName(t).c_str(), roles ? "roles" : "nodes", m.smoothed, m.neckStub, m.bandsRefused, au.motions,
                         au.frames, au.triTests ? 100.0 * double(au.stretchedTris) / double(au.triTests) : 0.0, au.triWorst.value, bone.c_str(),
                         au.triWorst.motion, au.triWorst.frame, au.hotd1Worst.value, au.jawWorst.value, au.jawWorst.motion, au.jawWorst.frame,
                         au.faceCorners, sf ? 1 : 0, jf ? 1 : 0, std::max(1.0f, au.rigidWorst.value), au.rigidWorst.motion, au.rigidWorst.frame, rf ? 1 : 0,
                         std::max(1.0f, au.ownWorst.value), au.ownWorst.motion, au.ownWorst.frame, au.ownWorstWaistDeg, au.headOwnMeanDeg, hf ? 1 : 0);
            for (const rig::Audit::MotionRow& r : au.perMotion) {
                const bool msf = stretchFails(r.stretch, r.hotd1), mjf = r.jaw > kJawLimit;
                motionStretchBad += msf, motionJawBad += mjf, motionRigidBad += stretchFails(r.stretchRigid, r.hotd1);
                const std::string name = r.motion >= 0 ? anim.motionName(r.motion)
                                         : r.motion == rig::kLookYawL ? "look_yaw+45" : r.motion == rig::kLookYawR ? "look_yaw-45"
                                         : r.motion == rig::kLookPitchU ? "look_pitch+25" : "look_pitch-25";
                std::fprintf(fm, "%s\t%s\t%d\t%d\t%s\t%d\t%.2f\t%d\t%.3f\t%.3f\t%.3f\t%d\t%d\t%d\t%.2f\t%.2f\t%.1f\n", j.mod.c_str(), stem.c_str(), t, r.motion,
                             name.c_str(), r.frames, r.stretch, r.stretchFrame, r.tests ? 100.0 * double(r.over) / double(r.tests) : 0.0, r.hotd1, r.jaw,
                             r.jawFrame, msf ? 1 : 0, mjf ? 1 : 0, r.stretchRigid, r.stretchOwn, r.waistDeg);
            }
            std::printf("rig-audit-mods: %-20s %-18s type %2d: stretch %8.2f (HOTD1 %.2f)%s, of it outside the file's own blend band %.2f%s, jaw %.3f%s\n",
                        j.mod.c_str(), stem.c_str(), t, au.triWorst.value, au.hotd1Worst.value, sf ? " FAIL" : "", std::max(1.0f, au.rigidWorst.value),
                        rf ? " FAIL" : "", au.jawWorst.value, jf ? " FAIL" : "");
            std::fflush(stdout);
        }
    }
    std::fclose(fb);
    std::fclose(fm);
    std::printf("rig-audit-mods: %d rig x type rows: %d over the stretch limit (worst %.2f), %d of them outside the file's own blend band (worst %.2f), "
                "%d over the jaw limit (worst %.3f), %d heads turned on the chest over %.0f degrees in the type's own motions (worst %.1f); "
                "motions: %d stretch, %d outside the band, %d jaw\n",
                rows, stretchBad, worstStretch, rigidBad, worstRigid, jawBad, worstJaw, headBad, kHeadMeanLimitDeg, worstHead, motionStretchBad,
                motionRigidBad, motionJawBad);
    return stretchBad + jawBad + headBad;
}

} // namespace hotd::game

// HOTD2 add-on: gun-flash-hotd2: HOTD2's flash on HOTD1's shot effect. HOTD2 (NAOMI program 0x0C099A10, HOTD1's routine)
// draws for 10 frames, one picture a frame: the petals (common.bin models 149..158 player 1, 159..168 player 2; added) and
// the glow (386..395, 400..409; blended); the ball of a shot that hit nothing is the glow's third picture. HOTD2's screen is
// 640 x 480 at focal length 640, HOTD1's 384 high at 496. The prototype's gunflashpack.py.
#include "addon/hotd2/around.h"
#include "addon/hotd2/blood_geometry.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>
#include <cstdio>

namespace hotd::hotd2 {

namespace {

bool flashPart(CartFiles& files, int model, double scale, bool add, Surface& out, std::string& err)
{
    const std::optional<Model> m = cartModel(files, "common.bin", model);
    std::optional<Image> img;
    if (m && !m->chunks.empty()) img = files.texture("common.bin", int(m->chunks[0].texture));
    if (!img) {
        err = "gun flash: common.bin model " + std::to_string(model) + " cannot be read";
        return false;
    }
    corners(*m, scale, out);
    for (size_t i = 0; i < out.nrm.size(); ++i) out.nrm[i] = i % 3 == 1 ? 1.f : 0.f;   // (drawn as the picture is: no light)
    for (float& t : out.uv) t = std::clamp(t, 0.f, 1.f);
    out.img = std::move(*img);
    out.material = add ? "petals" : "glow";
    if (add) out.extras = "\"hotd2_blend\":\"add\"";
    return true;
}

} // namespace

BuildResult gunFlashMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                           std::string& err)
{
    struct Player {
        int petals, glow;
        unsigned first, ball;   // HOTD1's flash frames, its ball
    };
    static constexpr Player kPlayers[] = {{149, 386, 0x2D, 0x660}, {159, 400, 0x200, 0x661}};
    constexpr double kSize = (640.0 / 480) / (496.0 / 384);
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    std::string ini = "; HOTD2's gun flash, built from your own copy\n[mod]\nname = Gun Flash\nauthor = ReWrithe\nversion = 1\n"
                      "type = models\nmodels = both\nlighting = source\nscene_tint = 0\nsource_light = 1,0\n";
    char line[96], name[32];
    for (int p = 0; p < 2; ++p) {
        const Player& pl = kPlayers[p];
        for (int f = 0; f <= 10; ++f) {   // (the 11th: the ball)
            if (progress && !progress(p * 11 + f, 22, "gun flash")) return BuildResult::Cancelled;
            std::vector<Surface> parts(f < 10 ? 2 : 1);
            if (f < 10) {
                std::snprintf(name, sizeof name, "p%d_%d.glb", p + 1, f);
                if (!flashPart(files, pl.glow + f, 0.5 * kSize, false, parts[0], err) ||
                    !flashPart(files, pl.petals + f, kSize, true, parts[1], err))
                    return BuildResult::Failed;
            } else {
                std::snprintf(name, sizeof name, "p%d_ball.glb", p + 1);
                if (!flashPart(files, pl.glow + 2, 1.0, false, parts[0], err)) return BuildResult::Failed;
            }
            if (!writeSurfaces(root / "models" / name, "flash", parts, true, err)) return BuildResult::Failed;
            std::snprintf(line, sizeof line, "\n[model]\nid = %x\nfile = models\\%s\ngun_flash = hotd2\n",
                          f < 10 ? pl.first + unsigned(f) : pl.ball, name);
            ini += line;
        }
    }
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2

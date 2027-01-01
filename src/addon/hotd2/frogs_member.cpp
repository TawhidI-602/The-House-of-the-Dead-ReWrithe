// HOTD2 add-on: the creatures-hotd2 member (frogs_member.h). HOTD2's frog has HOTD1's skeleton: every joint offset is
// HOTD1's with z negated, the body's 1.5625 times (gold 1.953125), the legs' 1.25 times (gold 1.5625). So each part goes
// on its own HOTD1 part by that alone. The head (node 2) goes with the body: HOTD1 draws one jaw model twice, so a head
// there would come out double; the jaws and HOTD1's separate hind toes stay empty. Our own code.
#include "addon/hotd2/frogs_member.h"

#include "addon/hotd2/bats_part.h"
#include "addon/hotd2/character.h"
#include "addon/hotd2/keith_part.h"
#include "addon/hotd2/murrer_part.h"
#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"
#include "util/file64.h"

#include <cstdio>

namespace hotd::hotd2 {

namespace {

struct Frog {
    const char* body;     // HOTD2's
    const char* prefix;   // of HOTD1's part names
    double scale, legs;
};
constexpr Frog kFrogs[] = {{"frog", "frog_", 1.5625, 1.25}, {"frog_gold", "gfrog_", 1.953125, 1.5625}};
constexpr struct { int node; const char* part; } kParts[] = {{1, "adou"}, {3, "akar"}, {4, "audr"},  {5, "ater"}, {6, "akal"},
                                                             {7, "audl"}, {8, "atel"}, {9, "amor"},  {10, "asur"}, {11, "aasr"},
                                                             {12, "amol"}, {13, "asul"}, {14, "aasl"}};
constexpr const char* kEmpty[] = {"uago", "sago", "atul", "atur"};
constexpr int kHead = 2;

std::string hex(uint32_t v)
{
    char s[16];
    std::snprintf(s, sizeof s, "%x", v);
    return s;
}

bool frog(const CharacterBuilder& b, Hotd1Data& h1, const Frog& f, const std::filesystem::path& member, std::string& ini,
          bool& emptyWritten, std::string& err)
{
    const Body* body = b.body(f.body);
    std::vector<SkelNode> nodes;
    if (!body || !readSkeleton(b.tables().block(), body->root, nodes, err)) {
        err = std::string("the cartridge has no body ") + f.body;
        return false;
    }
    std::string pol;
    auto node = [&](int k) -> std::shared_ptr<Model> {
        if (size_t(k) >= nodes.size()) return nullptr;
        const auto at = b.models().find(int(nodes[size_t(k)].model));
        if (at == b.models().end()) return nullptr;
        pol = at->second.file;
        return loadModel(b, at->second.file, at->second.index);
    };
    const std::shared_ptr<Model> head = node(kHead);
    for (const auto& part : kParts) {
        const std::string name = std::string(f.prefix) + part.part;
        const uint32_t id = h1.modelId(name);
        const std::shared_ptr<Model> model = node(part.node);
        if (!id || !model) {
            err = name + " cannot be built";
            return false;
        }
        std::vector<PartTri> tris = partTriangles(*model);
        const bool withHead = part.node == 1 && head;
        if (withHead)
            for (const PartTri& t : partTriangles(*head)) tris.push_back(t);
        const double s = part.node == 1 ? f.scale : f.legs;
        const M3 m{{{s, 0, 0}, {0, s, 0}, {0, 0, -s}}};
        const std::string file = std::string(f.body) + "_" + name + "_o" + hex(id) + ".glb";
        PartExtra cut;   // (cut out, never blended, as the pack has the frogs)
        cut.cutOut = true;
        if (!writePartGlb(member / "models" / file, b.files(), pol, tris, m, V3{0, 0, 0}, name, err, &cut)) return false;
        char comment[256];
        std::snprintf(comment, sizeof comment, "%s node %d -> HOTD1 %s: HOTD1's own joint, x %.4f, z mirrored%s", f.body,
                      part.node, name.c_str(), s, withHead ? ", with the head (node 2)" : "");
        ini += std::string("\r\n[model]\r\n; ") + comment + "\r\nid = " + hex(id) + "\r\nfile = models\\" + file + "\r\n";
    }
    for (const char* part : kEmpty) {
        const uint32_t id = h1.modelId(std::string(f.prefix) + part);
        if (!id) continue;
        if (!emptyWritten && !writeEmptyGlb(member / "models" / "empty.glb", err)) return false;
        emptyWritten = true;
        ini += "\r\n[model]\r\nid = " + hex(id) + "\r\nfile = models\\empty.glb\r\n";
    }
    return true;
}

} // namespace

BuildResult frogsMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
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
    std::string ini = "; HOTD2's frogs (green and gold), bats and Murrers on HOTD1's (built from your own HOTD2 copy; never share)\r\n"
                      "[mod]\r\nname = Frogs, Bats and Murrers\r\nauthor = ReWrithe\r\nversion = 1\r\ntype = models\r\nmodels = both\r\n"
                      "lighting = source\r\n";
    bool emptyWritten = false;
    for (int i = 0; i < 2; ++i) {
        if (progress && !progress(i, 2, kFrogs[i].body)) return BuildResult::Cancelled;
        if (!frog(builder, h1, kFrogs[i], root, ini, emptyWritten, err)) return BuildResult::Failed;
        files.dropCache();
    }
    if (!batParts(builder, h1, root, ini, err)) return BuildResult::Failed;
    if (!murrerPart(builder, root, ini, err)) return BuildResult::Failed;
    if (!keithPart(builder, h1, root, ini, err)) return BuildResult::Failed;
    const std::u8string u = (root / "mod.ini").u8string();
    std::FILE* f = hotd::fopenLong(std::string(u.begin(), u.end()), "wb");
    const bool ok = f && std::fwrite(ini.data(), 1, ini.size(), f) == ini.size();
    if (!f || std::fclose(f) != 0 || !ok) {
        err = "cannot write the member's mod.ini";
        return BuildResult::Failed;
    }
    notes.clear();
    return BuildResult::Ok;
}

} // namespace hotd::hotd2

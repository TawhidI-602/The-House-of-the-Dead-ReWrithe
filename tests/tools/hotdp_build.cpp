// hotdp_build <the prototype's dump: a zip or folder> <packs folder>: builds the prototype add-on without the game
// (testing: its pack looked at after a change of the importer). Prints each member and the result
#include "addon/hotdp/pack.h"
#include "addon/hotdp/source.h"

#include <cstdio>

int main(int argc, char** argv)
{
    if (argc < 3) return std::fprintf(stderr, "hotdp_build <dump> <packs folder>\n"), 2;
    hotd::hotdp::Source source;
    source.offerPath(argv[1]);
    std::string err;
    if (!source.finish(err)) return std::printf("dump: %s\n", err.c_str()), 1;
    const auto r = hotd::hotdp::buildPack(source.regions(), argv[2], [](int i, int n, const std::string& m) { return std::printf("%d/%d %s\n", i + 1, n, m.c_str()), true; }, err);
    std::printf("result %d %s\n", int(r), err.c_str());
    return r == hotd::hotdp::Result::Ok ? 0 : 1;
}

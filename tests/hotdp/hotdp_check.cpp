// The prototype importer's test tool (the developer's own dump; never packaged):
//   hotdp_check <dump: zip / folder> <packs folder>
#include "addon/hotdp/pack.h"

#include <chrono>
#include <cstdio>

int main(int argc, char** argv)
{
    using namespace hotd::hotdp;
    if (argc != 3) {
        std::printf("usage: hotdp_check <dump> <packs folder>\n");
        return 2;
    }
    const auto t0 = std::chrono::steady_clock::now();
    auto ms = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    Source s;
    s.offerPath(argv[1]);
    std::string err;
    if (!s.finish(err)) {
        std::printf("%s\n", err.c_str());
        return 1;
    }
    const Regions r = s.regions();
    std::printf("read: %.0f ms\n", ms());
    if (buildPack(r, argv[2], {}, err) != Result::Ok) {
        std::printf("%s\n", err.c_str());
        return 1;
    }
    std::printf("pack: %.0f ms\n", ms());
    return 0;
}

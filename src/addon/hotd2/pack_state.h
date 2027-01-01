// HOTD2 add-on: what is in the player's mods\packs\hotd2-in-hotd1 (the importer's stamp: comment lines of its pack.ini,
// pack_build.cpp), and removing a pack the importer made. A pack without the stamp is never touched. Our own code.
#pragma once

#include <string>

namespace hotd::hotd2 {

struct PackStamp {
    int importer = 0;      // 0: no stamp
    std::string dump;      // dumpFingerprint of the files it was built from
    bool hotd1 = false;    // the parts fitted to HOTD1 are in
    bool pc = false;       // the PC version's exclusives are in
};
PackStamp readStamp(const std::string& packDir);   // (UTF-8)

// None: no pack; Current / Outdated: the importer's, of this kImporterVersion or an older one; Foreign: not the
// importer's (made by hand or by another tool)
enum class PackState { None, Current, Outdated, Foreign };
PackState packState(const std::string& packsDir);
// the pack folder was made by the importer, by an older one than this (current: the version to compare with, tests)
bool packOlder(const std::string& packDir, int current);
bool packOlder(const std::string& packDir);

// Deletes the pack only when the importer made it. false and `err` else.
bool removePack(const std::string& packsDir, std::string& err);

} // namespace hotd::hotd2

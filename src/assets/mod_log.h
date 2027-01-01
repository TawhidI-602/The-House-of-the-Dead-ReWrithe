// The mod log (modsfolder, 2026-12-19; docs/modding.md "The mods log"), in the spirit of GTA San Andreas' modloader: every mod's
// name, folder, kind, format, on / off, what it replaces or adds (by the ID it overrides) and every problem with it, in
// mods.log in the settings folder (the previous run's as mods.prev.log). Nothing is silently skipped: an unknown category,
// an unknown file, a bad mod.ini line, a picture / model / sound that fails to load, two mods replacing the same ID.
// Also the crash attribution: the mod file loaded last (util/crash_log.h setCrashAsset) is named in a crash report.
#pragma once

#include "assets/mods.h"

#include <string>
#include <utility>
#include <vector>

namespace hotd::modlog {

// a problem with a mod, printf style: on stderr (as the "mods: ..." lines always were) and kept for the log and the Mods page.
// The line starts "mods: <mod id>: ..." or names a file inside the mod's folder; others are "general"
void warn(const char* fmt, ...);
void warnStr(const std::string& line);
// an informational line (a rig's match report, what was blended): same format, shown as INFO: in mods.log and not a problem
// (not counted, not in problemsFor / the Mods page's problem mark). When unsure, use warn()
void note(const char* fmt, ...);
void noteStr(const std::string& line);
// forgets the kept problems (the mods are read again)
void clear();
// menulag: mods.log is written at most once a second while lines come in; flush writes the lines not written yet
void flush();
void flushSoon();   // the same on a worker, for the frame loop: does not wait for the file
const std::vector<std::string>& problems();
// the problems of one mod (its id after "mods: ", or a path in its folder), without the "mods: <id>: " start
std::vector<std::string> problemsFor(const ModPack& p);
// every problem's count (the mods log's last line)
int problemCount();
const std::vector<std::string>& notes();
std::vector<std::string> notesFor(const ModPack& p);

// crash attribution: a mod's file the game is about to load / use. The mod is found by the file's path (the mods given to
// setKnownMods); the folder name is the mod id when none matches
void setKnownMods(const std::vector<ModPack>& mods);
struct AssetScope {
    explicit AssetScope(const std::string& file);
    std::string mod, file;
    ~AssetScope();
};

// the log's text: `order` are all the mods in the Mods page's order with their on / off (the first On mod has the highest
// priority); `languageLines` the languages\ report (game/lang.h report())
std::string buildLog(const std::vector<std::pair<const ModPack*, bool>>& order, const std::vector<std::string>& languageLines);
// writes it to <folder>mods.log (the old one first becomes mods.prev.log, once per run); false: not writable
// the log of the running game: remembers the mods and the folder (setSnapshot also writes it); after that every new problem
// (a file that fails to load later, in a chapter) rewrites mods.log at once, so it is complete even when the game crashes later
void setSnapshot(const std::string& folder, const std::vector<std::pair<const ModPack*, bool>>& order, const std::vector<std::string>& languageLines);
bool writeLog(const std::string& folder, const std::string& text);

// compat (2026-12-20): the log's conflicts per pair of On mods (order as above): `winner` (higher on the list) and `loser` change
// `items` of the same things (textures, models, sounds, HUD pieces ...); the winner's are used. Members of one pack never
// count against each other. In the order the pairs are met
struct Overlap {
    std::string winner, loser;
    int items = 0;
};
std::vector<Overlap> overlaps(const std::vector<std::pair<const ModPack*, bool>>& order);

} // namespace hotd::modlog

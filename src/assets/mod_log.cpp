#include "assets/mod_log.h"

#include "assets/mod_audio.h"
#include "game/hud_mods.h"
#include "util/crash_log.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <mutex>
#include <set>
#include <sstream>

namespace hotd::modlog {

namespace fs = std::filesystem;

namespace {
std::mutex gMu;
std::vector<std::string> gProblems, gNotes;   // (notes: informational lines, not counted as problems)
std::set<std::string> gSeen, gSeenNotes;
std::vector<std::pair<std::string, std::string>> gKnown;   // (mod dir with a slash at the end, id), normalized
std::set<std::string> gRotated;   // the folders whose log of the run before was kept (once per run)

std::string lowerS(std::string s)
{
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    return s;
}
std::string norm(std::string s)
{
    for (char& c : s)
        if (c == '\\') c = '/';
    return lowerS(s);
}
// the id of the mod a problem line belongs to: "mods: <id>: ..." (the id may hold no space or colon), else a path inside a folder
std::string whose(const std::string& line, const std::vector<ModPack>* mods)
{
    if (!mods) return {};
    const std::string l = norm(line);
    for (const ModPack& p : *mods) {
        const std::string id = lowerS(p.id);
        if (l.rfind("mods: " + id + ": ", 0) == 0 || l.rfind("mods: " + id + " ", 0) == 0) return p.id;
    }
    const ModPack* best = nullptr;   // (the longest folder: a pack's member before the pack)
    for (const ModPack& p : *mods)
        if (!p.dir.empty() && l.find(norm(p.dir) + "/") != std::string::npos && (!best || p.dir.size() > best->dir.size())) best = &p;
    return best ? best->id : std::string();
}
} // namespace

static void writeSnapshot();
static void snapshotSoon();
void warnStr(const std::string& line)
{
    std::fprintf(stderr, "%s\n", line.c_str());
    bool added = false;
    {
        std::lock_guard<std::mutex> lk(gMu);
        if (gSeen.insert(line).second) gProblems.push_back(line), added = true;
    }
    if (added) snapshotSoon();
}

void warn(const char* fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    std::string s = buf;
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    warnStr(s);
}

// an informational line (not a problem): same format as warn(); written as INFO: in mods.log and left out of the problem count
void noteStr(const std::string& line)
{
    std::fprintf(stderr, "%s\n", line.c_str());
    bool added = false;
    {
        std::lock_guard<std::mutex> lk(gMu);
        if (gSeenNotes.insert(line).second) gNotes.push_back(line), added = true;
    }
    if (added) snapshotSoon();
}

void note(const char* fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    std::string s = buf;
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    noteStr(s);
}

void clear()
{
    std::lock_guard<std::mutex> lk(gMu);
    gProblems.clear();
    gSeen.clear();
    gNotes.clear();
    gSeenNotes.clear();
}

const std::vector<std::string>& problems() { return gProblems; }
int problemCount() { return int(gProblems.size()); }

static std::vector<std::string> linesFor(const std::vector<std::string>& src, const ModPack& p)
{
    std::vector<ModPack> one{p};
    std::vector<std::string> out;
    std::lock_guard<std::mutex> lk(gMu);
    for (const std::string& l : src)
        if (lowerS(whose(l, &one)) == lowerS(p.id)) {
            std::string s = l;
            const std::string start = "mods: " + p.id + ": ";
            if (s.size() > start.size() && lowerS(s.substr(0, start.size())) == lowerS(start)) s = s.substr(start.size());
            else if (s.rfind("mods: ", 0) == 0) s = s.substr(6);
            out.push_back(s);
        }
    return out;
}
std::vector<std::string> problemsFor(const ModPack& p) { return linesFor(gProblems, p); }
std::vector<std::string> notesFor(const ModPack& p) { return linesFor(gNotes, p); }
const std::vector<std::string>& notes() { return gNotes; }

void setKnownMods(const std::vector<ModPack>& mods)
{
    std::lock_guard<std::mutex> lk(gMu);
    gKnown.clear();
    for (const ModPack& p : mods)
        if (!p.dir.empty()) gKnown.push_back({norm(p.dir) + "/", p.id});
}

AssetScope::AssetScope(const std::string& f)
{
    std::lock_guard<std::mutex> lk(gMu);
    const std::string n = norm(f);
    size_t bestLen = 0;   // (the longest folder: a pack's member before the pack)
    for (const auto& [dir, mid] : gKnown)
        if (n.rfind(dir, 0) == 0 && dir.size() > bestLen) {
            bestLen = dir.size();
            mod = mid;
            file = f;
        }
    for (size_t k; (k = mod.find('/')) != std::string::npos;) mod.replace(k, 1, " > ");   // ("pack > mod")
    if (!mod.empty()) util::setCrashAsset(mod.c_str(), file.c_str(), true);
}

AssetScope::~AssetScope()
{
    if (!mod.empty()) util::setCrashAsset(mod.c_str(), file.c_str(), false);   // (kept: the last mod file the game loaded)
}

namespace {
// what a mod replaces or adds: (key, what) rows; the keys decide the conflicts between mods
struct Item {
    std::string key, text;
};
std::vector<Item> itemsOf(const ModPack& p)
{
    std::vector<Item> v;
    std::error_code ec;
    for (const auto& [id, file] : p.pngs)
        if (!p.bloodShapes.count(id)) v.push_back({"texture " + id, "texture " + id + "  <- " + fs::path(file).filename().string()});
    for (const std::string& id : p.bloodShapes)  // bloodmask: drawn in the blood colour the player chose
        v.push_back({"texture " + id, "blood shape " + id + "  <- " + fs::path(p.pngs.at(id)).filename().string()});
    for (const auto& [id, file] : p.bloodMasks)
        v.push_back({"blood mask " + id, "blood shape " + id + "  <- " + fs::path(file).filename().string() + " (the page's blood texels)"});
    for (const auto& [id, file] : p.objs) {
        char b[24];
        std::snprintf(b, sizeof b, "%X", unsigned(id));
        v.push_back({std::string("model ") + b, std::string("model ") + b + "  <- " + fs::path(file).filename().string()});
    }
    for (const ModPack::ModelRepl& m : p.modelRepls) {
        char b[24];
        std::snprintf(b, sizeof b, "%X", unsigned(m.id));
        v.push_back({std::string("model ") + b, std::string("model ") + b + "  <- " +
                                                    (m.file.empty() ? "game model " + std::to_string(m.gameId) : fs::path(m.file).filename().string())});
    }
    for (const char* sub : {"sounds", "music"}) {
        const fs::path d = fs::path(p.dir) / sub;
        if (!fs::is_directory(d, ec)) continue;
        std::vector<fs::path> files;
        for (auto it = fs::recursive_directory_iterator(d, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) break;
            if (it->is_regular_file(ec)) files.push_back(it->path());
        }
        std::sort(files.begin(), files.end());
        for (const fs::path& f : files) {
            std::string prefix, stem = f.stem().string();
            uint32_t n = 0;
            const int onlyCh = sub[0] == 'm' ? splitModTrackChapter(stem) : 0;
            if (!parseModAudioName(stem, prefix, n)) continue;   // (said by the audio loader)
            const std::string ext = lowerS(f.extension().string());
            if (ext != ".wav" && ext != ".ogg" && ext != ".remap" && ext != ".mp3") continue;
            const std::string what = std::string(sub[0] == 's' ? "sound " : "song ") + prefix + std::to_string(n) + (onlyCh ? " in Chapter " + std::to_string(onlyCh) : std::string());
            v.push_back({what, what + "  <- " + f.filename().string()});
        }
    }
    if (!p.rules.empty() || p.bloodRgb >= 0) v.push_back({"recolour", "recolour rules (" + std::to_string(p.rules.size()) + (p.bloodRgb >= 0 ? ", blood color" : "") + ")"});
    if (fs::is_regular_file(fs::path(p.dir) / "weapons" / "weapons.ini", ec)) v.push_back({"weapons.ini", "weapons\\weapons.ini"});
    if (const fs::path hd = fs::path(p.dir) / "hud"; fs::is_directory(hd, ec))   // hudmods: the HUD pieces a mod replaces, by id
        for (const auto& e : fs::recursive_directory_iterator(hd, ec))
            if (e.is_regular_file(ec) && lowerS(e.path().extension().string()) == ".png") {
                const std::string id = hotd::game::hudmods::idOfStem(e.path().stem().string());
                if (!id.empty()) v.push_back({"hud " + id, "hud\\" + e.path().filename().string()});
            }
    if (std::ifstream hi(fs::path(p.dir) / "hud" / "hud.ini"); hi) {   // (the pieces' layout / tints, each its own: two mods' files are laid together piece by piece)
        std::stringstream ss;
        ss << hi.rdbuf();
        for (const auto& [id, style] : hotd::game::hudmods::parseIni(ss.str()).styles)
            v.push_back({"hud.ini [" + id + "]", "hud\\hud.ini [" + id + "] (layout / tint)"});
    }
    for (const auto& e : fs::directory_iterator(p.dir, ec))   // (a splash screen: splash.<png|jpg>, or a splash mod's logo.<png|jpg>)
        if (e.is_regular_file(ec) && (lowerS(e.path().filename().string()).rfind("splash.", 0) == 0 || (p.type == "splash" && lowerS(e.path().filename().string()).rfind("logo.", 0) == 0)))
            v.push_back({"splash", "splash screen <- " + e.path().filename().string()});
    if (p.type == "arena") v.push_back({"arena " + p.id, "a Survival arena (the Survival menu's Custom tab)"});
    if (p.type == "character")
        for (const auto& e : fs::directory_iterator(p.dir, ec))
            if (e.is_regular_file(ec) && lowerS(e.path().extension().string()) == ".ini" && lowerS(e.path().filename().string()) != "mod.ini")
                v.push_back({"character " + e.path().filename().string(), "a character: " + e.path().filename().string()});
    if (p.type != "textures" && p.type != "arena" && p.type != "character" && p.type != "splash")
        v.push_back({"code " + p.type, "the game's own code mod \"" + p.type + "\" (its settings are on its page)"});
    const fs::path sub = fs::path(p.dir) / "subtitles";
    if (fs::is_directory(sub, ec))
        for (const auto& e : fs::directory_iterator(sub, ec))
            if (e.is_regular_file(ec)) v.push_back({"subtitles " + e.path().filename().string(), "subtitles\\" + e.path().filename().string()});
    return v;
}
} // namespace

std::string buildLog(const std::vector<std::pair<const ModPack*, bool>>& order, const std::vector<std::string>& languageLines)
{
    std::vector<ModPack> mods;
    for (const auto& [p, on] : order) mods.push_back(*p);
    std::ostringstream o;
    o << "The House of the Dead: ReWrithe mods log (docs/modding.md \"The mods log\")\n"
         "The first On mod has the highest priority: where two mods change the same thing, it wins.\n\n";
    int nMods = 0, nProblems = 0, nNotes = 0;
    std::map<std::string, std::vector<std::string>> byKey;   // key -> the On mods that change it, in priority order
    std::vector<std::string> conflictOrder;
    std::set<std::string> used;
    std::set<const ModPack*> problemMods;
    std::set<std::string> attributed;
    {
        std::lock_guard<std::mutex> lk(gMu);
        for (const std::string& l : gProblems) {
            const std::string id = whose(l, &mods);
            if (!id.empty()) attributed.insert(l);
        }
    }
    for (const auto& [p, on] : order) {
        ++nMods;
        {
            std::string shown = p->name.empty() ? p->id : p->name;
            if (!p->parent.empty()) {
                std::string pn = p->parent;
                for (const ModPack& q : mods) if (q.id == p->parent) pn = q.name.empty() ? q.id : q.name;
                shown = pn + " > " + shown;   // (pack X > mod Y)
            }
            o << "[" << shown << "]  " << (on ? "ON" : "off") << "\n";
        }
        o << "  folder:   " << (p->dir.empty() ? std::string("(built into the game)") : p->dir) << "\n";
        o << "  kind:     " << p->type << (p->category.empty() ? "" : "  (category: " + p->category + ")") << "\n";
        o << "  format:   " << p->format << (p->hasIni ? "" : "  (no mod.ini: the category decides)") << "\n";
        if (!p->author.empty() || !p->version.empty()) o << "  author:   " << p->author << "   version: " << p->version << "\n";
        const bool isPack = p->type == "pack";
        if (isPack) {
            o << "  members:  ";
            for (size_t i = 0; i < p->members.size(); ++i) o << (i ? ", " : "") << p->members[i];
            o << (p->members.empty() ? "(none found: a pack holds category folders with mods in them)" : "") << "\n";
            for (const std::string& cl : p->choiceLog) o << "  choice:   " << cl << "\n";
            for (const auto& [k, v] : p->uses) o << "  uses:     " << k << " = " << v << "\n";   // (packuses)
        }
        for (const std::string& rl : p->ruleLog) o << "  rules:    " << rl << "\n";
        if (!p->parent.empty()) o << "  pack:     " << p->parent << " (its mods are switched together; a problem here names the pack and the mod)\n";
        const std::vector<Item> items = p->dir.empty() || isPack ? std::vector<Item>{} : itemsOf(*p);
        if (items.empty() && !p->dir.empty() && !isPack) o << "  changes:  (nothing found: no textures, models, sounds, music, weapons or code)\n";
        for (const Item& it : items) {
            o << "  changes:  " << it.text << "\n";
            if (on) {
                auto& v = byKey[it.key];
                if (std::find(v.begin(), v.end(), p->id) == v.end()) v.push_back(p->id);
            }
        }
        const std::vector<std::string> pr = problemsFor(*p);
        for (const std::string& s : pr) o << "  PROBLEM:  " << s << "\n";
        nProblems += int(pr.size());
        const std::vector<std::string> nt = notesFor(*p);
        for (const std::string& s : nt) o << "  INFO:     " << s << "\n";
        nNotes += int(nt.size());
        o << "\n";
    }
    // conflicts: the same thing changed by two On mods
    bool anyConflict = false;
    for (const auto& [key, ids] : byKey)
        if (ids.size() > 1) {
            if (!anyConflict) o << "Conflicts (two On mods change the same thing):\n";
            anyConflict = true;
            o << "  CONFLICT: " << key << ": " << ids[0] << " wins (priority)";
            for (size_t i = 1; i < ids.size(); ++i) o << ", " << ids[i] << " is not used for it";
            o << "\n";
            ++nProblems;
        }
    if (anyConflict) o << "\n";
    // problems no mod owns (an unknown category, a stray file, the loaders' general lines)
    std::vector<std::string> general;
    {
        std::lock_guard<std::mutex> lk(gMu);
        for (const std::string& l : gProblems)
            if (!attributed.count(l)) general.push_back(l);
    }
    if (!general.empty()) {
        o << "Other problems:\n";
        for (const std::string& g : general) o << "  PROBLEM:  " << (g.rfind("mods: ", 0) == 0 ? g.substr(6) : g) << "\n";
        o << "\n";
        nProblems += int(general.size());
    }
    std::vector<std::string> generalNotes;
    {
        std::lock_guard<std::mutex> lk(gMu);
        for (const std::string& l : gNotes)
            if (whose(l, &mods).empty()) generalNotes.push_back(l);
    }
    if (!generalNotes.empty()) {
        o << "Other notes:\n";
        for (const std::string& g : generalNotes) o << "  INFO:     " << (g.rfind("mods: ", 0) == 0 ? g.substr(6) : g) << "\n";
        o << "\n";
        nNotes += int(generalNotes.size());
    }
    if (!languageLines.empty()) {
        o << "Languages (languages\\):\n";
        for (const std::string& l : languageLines) {
            o << "  " << l << "\n";
            if (l.find("PROBLEM") != std::string::npos) ++nProblems;
        }
        o << "\n";
    }
    o << "Summary: " << nMods << " mod" << (nMods == 1 ? "" : "s") << ", " << nProblems << " problem" << (nProblems == 1 ? "" : "s") << ", " << nNotes << " note" << (nNotes == 1 ? "" : "s") << "\n";
    return o.str();
}

std::vector<Overlap> overlaps(const std::vector<std::pair<const ModPack*, bool>>& order)
{
    // (the log's own rule: an On mod's items in priority order; the first to change a key wins it)
    std::map<std::string, const ModPack*> owner;
    std::map<std::pair<std::string, std::string>, int> n;
    std::vector<std::pair<std::string, std::string>> seen;   // (the pairs in the order met)
    for (const auto& [p, on] : order) {
        if (!on || p->dir.empty() || p->type == "pack") continue;
        std::set<std::string> keys;
        for (const Item& it : itemsOf(*p)) keys.insert(it.key);
        for (const std::string& k : keys) {
            auto o = owner.find(k);
            if (o == owner.end()) {
                owner.emplace(k, p);
                continue;
            }
            if (!p->parent.empty() && p->parent == o->second->parent) continue;   // (a pack's own members: never a conflict)
            const auto key = std::make_pair(o->second->id, p->id);
            if (!n[key]++) seen.push_back(key);
        }
    }
    std::vector<Overlap> out;
    for (const auto& k : seen) out.push_back({k.first, k.second, n[k]});
    return out;
}

bool writeLog(const std::string& folder, const std::string& text)
{
    std::error_code ec;
    const fs::path cur = fs::path(folder) / "mods.log", prev = fs::path(folder) / "mods.prev.log";
    if (gRotated.insert(folder).second) {
        if (fs::exists(cur, ec)) {
            fs::remove(prev, ec);
            fs::rename(cur, prev, ec);
        }
    }
    std::ofstream f(cur, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << text;
    return bool(f);
}

} // namespace hotd::modlog

namespace hotd::modlog {
namespace {
std::mutex gSnapMu;
std::string gFolder;
std::vector<ModPack> gSnapMods;
std::vector<bool> gSnapOn;
std::vector<std::string> gSnapLang;
bool gSnap = false;
} // namespace

static void writeSnapshot()
{
    std::lock_guard<std::mutex> lk(gSnapMu);
    if (!gSnap || gFolder.empty()) return;
    std::vector<std::pair<const ModPack*, bool>> order;
    for (size_t i = 0; i < gSnapMods.size(); ++i) order.push_back({&gSnapMods[i], bool(gSnapOn[i])});
    writeLog(gFolder, buildLog(order, gSnapLang));
}

// menulag (2026-12-22): a new line no longer rewrites mods.log at once: the whole log was built and written again for
// every new line (a rig pack's first view: thousands of INFO lines, seconds of the menu's frames). Now at most once a
// second while lines come, and flush() writes what is left (the view's end, the mods applied, the exit)
namespace {
std::atomic<bool> gDirty{false};
std::atomic<long long> gLastWriteMs{-1000000};
long long nowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// perf (2026-12-29): while the game runs the log is written by a worker: building it looks through every mod's folders (37 ms
// with the HOTD2 pack: a hitch at the first zombie of a type to lose a part). One writer at a time; a line that comes
// while it works waits for the next write or flush()
std::mutex gWriterMu;
std::future<void> gWriter;
void waitWriter()
{
    std::future<void> w;
    {
        std::lock_guard<std::mutex> lk(gWriterMu);
        w = std::move(gWriter);
    }
    if (w.valid()) w.wait();
}
} // namespace

static void writeInBackground()
{
    std::lock_guard<std::mutex> lk(gWriterMu);
    if (gWriter.valid() && gWriter.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        gDirty = true;
        return;
    }
    gDirty = false;
    gLastWriteMs = nowMs();
    gWriter = std::async(std::launch::async, [] { writeSnapshot(); });
}

static void snapshotSoon()
{
    if (nowMs() - gLastWriteMs.load() < 1000) {
        gDirty = true;
        return;
    }
    writeInBackground();
}

void flushSoon()
{
    if (gDirty) writeInBackground();
}

void flush()
{
    waitWriter();
    if (gDirty.exchange(false)) {
        gLastWriteMs = nowMs();
        writeSnapshot();
    }
}

void setSnapshot(const std::string& folder, const std::vector<std::pair<const ModPack*, bool>>& order, const std::vector<std::string>& languageLines)
{
    {
        std::lock_guard<std::mutex> lk(gSnapMu);
        gFolder = folder;
        gSnapMods.clear();
        gSnapOn.clear();
        for (const auto& [p, on] : order) gSnapMods.push_back(*p), gSnapOn.push_back(on);
        gSnapLang = languageLines;
        gSnap = true;
    }
    static const bool atExit = [] { return std::atexit([] { flush(); }) == 0; }();   // (menulag: the last lines at the exit)
    (void)atExit;
    waitWriter();
    gDirty = false;
    gLastWriteMs = nowMs();
    writeSnapshot();
}

} // namespace hotd::modlog

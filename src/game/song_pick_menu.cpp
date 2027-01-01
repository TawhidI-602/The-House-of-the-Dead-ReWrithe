// Options > Audio's rows of the player's own music (game/song_pick.h): the four chapters, the ending credits and the
// Custom Soundtracks folder's button. The lists are read as the page opens (never while it is drawn).
#include "game/menu_pages.h"

#include "game/lang.h"

#include <algorithm>
#include <memory>

namespace hotd::game {

void menuSongPickRows(std::vector<Frontend::Extra>& r, LaunchConfig& c, const MenuHooks& h)
{
    if (!h.song || !h.song->songSources)
        return;
    c.menuMusicToPick();
    const SongHooks& hooks = *h.song;
    const SongSources from = hooks.songSources();
    const auto list = std::make_shared<const std::vector<SongEntry>>(songMenuList(from));
    const bool anyOwn = std::any_of(list->begin(), list->end(), [](const SongEntry& e) { return e.value.rfind("own:", 0) == 0; });
    const bool anyHotd2 = std::any_of(list->begin(), list->end(), [](const SongEntry& e) { return e.tab == 1; });
    const auto save = h.save;
    const auto preview = hooks.songPreview;
    std::vector<std::string> names = {"Default"};
    for (const SongEntry& e : *list) {
        lang::keep(e.name);   // a title or a file's name is shown as it is in every language
        names.push_back(e.name);
    }
    for (const int slot : kSongSlotOrder) {
        std::string* value = &c.songPick[slot];
        // the value's place in the list (0 Default; -1: a pick that is gone)
        const auto at = [value, list]() {
            if (value->empty())
                return 0;
            for (size_t i = 0; i < list->size(); ++i)
                if ((*list)[i].value == *value)
                    return int(i) + 1;
            return -1;
        };
        const auto set = [value, list, save, preview, slot](int k) {
            *value = k <= 0 || k > int(list->size()) ? std::string() : (*list)[size_t(k) - 1].value;
            if (preview)
                preview(slot);
            if (save)
                save();
        };
        const auto step = [at, set, list](int d) {
            const int n = int(list->size()) + 1, k = at();
            set(k < 0 ? 0 : (k + d + n) % n);
        };
        // a pick that is gone or could not be read: said on the row
        const SongTarget t = songTarget(*value, from);
        const auto failed = hooks.songFailed;
        const std::string file = t.file, then = *value;
        const bool gone = t.missing;
        Frontend::Extra row;
        row.name = songSlotName(slot);
        row.keepName = true;
        row.value = [value, list, at, from, file, then, gone, failed]() {
            const int k = at();
            if (k == 0)
                return std::string("Default");
            const bool bad = k < 0 || (*value == then && (gone || (failed && !file.empty() && failed(file))));
            const std::string name = k > 0 ? (*list)[size_t(k) - 1].name : songShownName(*value, from);
            lang::keep(name);
            if (!bad)
                return name;
            const std::string said = lang::fmt("(missing) {name}", {{"name", name}});
            lang::keep(said);
            return said;
        };
        row.click = [step]() { step(1); };
        row.clickBack = [step]() { step(-1); };
        row.choices = names;
        row.choiceNow = at;
        row.pickAt = set;
        // the games' songs apart (user 2026-12-26), as in the Jukebox: HOTD1, HOTD2 (while its music mod is on), the files
        row.choiceTabs = {"HOTD1", "HOTD2", "Custom"};
        if (!anyHotd2) row.choiceTabs.erase(row.choiceTabs.begin() + 1);
        row.choiceTab = [list, anyHotd2](int k) {
            const int t = k <= 0 || k > int(list->size()) ? -1 : (*list)[size_t(k) - 1].tab;
            return t == 2 && !anyHotd2 ? 1 : t;
        };
        row.help = gone ? "That song is gone or cannot be read: the game's own song plays"
                   : !anyOwn ? "No songs of your own yet: Open Custom Soundtracks Folder and put .mp3, .ogg or .wav files in it"
                             : "Default: the game's own song. Your own files are in Custom Soundtracks (Open Custom Soundtracks Folder below)";
        row.choiceHelp = [list, help = row.help](int k) {   // (where its game plays it)
            const std::string where = k <= 0 || k > int(list->size()) ? std::string() : (*list)[size_t(k) - 1].where;
            return where.empty() ? help : where;
        };
        row.off = [&c]() { return c.music ? std::string() : std::string("The music is off (Music above)"); };
        r.push_back(row);
    }
    if (const auto open = hooks.openSongFolder)
        r.push_back({"Open Custom Soundtracks Folder", []() { return std::string(); }, [open]() { open(); },
                     "Your own songs for the rows above: .mp3, .ogg or .wav files with any name (read when this page opens)"});
}

} // namespace hotd::game

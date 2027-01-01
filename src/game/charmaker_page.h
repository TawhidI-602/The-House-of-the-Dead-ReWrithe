// The Character Maker's pages (Extras > Character Maker; charmaker.h): the list of characters (the player's own, then
// the mods', read-only) with New / Paste Code, and a character's page: name, group, body, head (hair / hat), top,
// bottom, sizes, colors, hurt sound, Copy / Copy Code / Delete. Every change is saved at once. Rows of the settings
// pages (Frontend::Extra, both menu styles); the host draws the live turntable beside them (preview()) and routes
// typed text while the name is being edited (editing(), as the Online pages do)
#pragma once

#include "game/charmaker.h"
#include "game/creator_view.h"
#include "game/frontend.h"

#include <functional>
#include <string>
#include <vector>

namespace hotd::game {

inline constexpr const char* kShareHelpText =
    "Only use character files and codes from people you trust. Codes are the safest way to share; they only hold choices, never files.";
inline constexpr const char* kUnlockHelp = "Creature characters unlock after you clear the game once (any Chapter 4 finish)";

class CharMakerPage {
public:
    std::string prefDir;
    std::function<void(const std::string&)> copy;   // to the clipboard
    std::function<std::string()> paste;             // from the clipboard
    std::function<void()> show;                     // the host shows rows() under title() (Frontend::screenExtras)
    std::function<void()> back;                     // leave the maker (Extras)
    std::function<void()> changed;                  // the library changed (Character Select's names: syncCharacterTable)
    std::function<bool()> creatureUnlocked;         // the Creature group: after clearing the game once (unlocks.h)
    // the turntable's motion, paused at the start (user 12-27): is it running; start / stop it (unset: no button)
    std::function<bool()> moving;
    std::function<void()> toggleMoving;
    // maker2 (user 12-22: "want visual pickers"): the picture of body `type` for slot `slot` (charmaker::Slot; kSlotBody
    // the whole body) for the picker grids (charmaker_thumbs.h); null: not made yet. Unset: the grids show empty tiles
    std::function<const std::vector<uint8_t>*(int slot, int type, int& w, int& h)> thumb;

    static constexpr int kPackThumb = 1000;   // (thumb: kPackThumb + a pack character's list index)

    void open();   // the list page
    std::string title() const;
    std::vector<Frontend::Extra> rows();
    // the character the turntable shows: the open one, else the list's first (null: none)
    const charmaker::Preset* preview() const;
    // makerpolish: the settings row under the pointer / focus (Frontend::hoveredExtra), each frame: on the list, a
    // character's row makes it the one the turntable shows (it stays when the pointer leaves the rows)
    void hover(int row);
    bool onEditPage() const { return index_ >= 0; }
    void openEntry(int index) { edit(index); }   // (tests: a character's page)
    // makerpolish: a character's page in parts: the main rows, then Colors / Size / More, each its own short page
    enum Sub : int { kSubMain, kSubColors, kSubSize, kSubMore };
    void openSub(int sub);
    void back1();   // Back / Escape: a part to the main rows, a character to the list, the list to Extras

    // creator (user 12-22, "Build it"): the page as the menus show it (frontend_creator.cpp): the list of characters, or
    // the open one: its parts at the left, the selected part's choices at the right. The choices are the rows' own (rows())
    CreatorView view();
    bool saveAtOnce = true;   // false (the menus): Save writes the file; Back asks when there are changes
    std::function<void(const charmaker::Preset&)> playHurt;   // the hurt sound, now
    enum Part : int { kPartBody, kPartHead, kPartTop, kPartBottom, kPartColors, kPartSize, kPartHurt, kPartCount };
    int part() const { return part_; }
    void selectPart(int part);
    enum ColorOf : int { kColorSkin, kColorHair, kColorTop, kColorBottom, kColorBlood, kColorVeins, kColorWorms, kColorCount };   // (creator2: Blood: the Creature group; the Magician: Skin, Horns, Armor, Flesh, Blood)
    int colorCount() const;   // (Veins, Worms: a pack's Magician)
    bool partShown(int part) const;   // (a character that is colors only: his body, colors and cries)
    std::function<int()> gameBlood;   // the Blood Color option as a color (Default's square; unset: red)
    void selectColor(int of);
    int ownColorOf(int of) const;
    std::function<bool()> pcModels;   // the page shows the PC's models
    void setCustomColor(int of, float h, float s, float v);   // (each 0..1)
    bool dirty() const;      // changes not saved
    bool canUndo() const { return !undo_.empty(); }
    void undo();             // the change before
    void reset();            // the body's own look (undo brings the look back)
    bool save();
    void leave(bool keep);   // the question's answers: saved / not, then the list
    bool asking() const { return asking_; }

    // the name being typed (Enter keeps, Escape cancels; a pad: Up / Down the letter, Right a new one, Left deletes)
    bool editing() const { return naming_; }
    void typed(const std::string& text);
    void backspace();
    void pick(int dir);
    void pickNext();
    void endEdit(bool keep);

    // the colors offered (Own first) and their names
    static const std::vector<std::pair<const char*, int>>& colors();

private:
    int index_ = -1;            // the open character (library index), -1 the list
    charmaker::Preset draft_;   // its choices now (saved at each change)
    charmaker::Preset opened_;  // makerpolish: as it was when its page opened (Undo Changes)
    std::vector<int> rowEntry_; // makerpolish: the list's rows() -> their library index (-1 not a character)
    int listFocus_ = -1;        // makerpolish: the list's character the turntable shows (library index; -1 the first)
    bool naming_ = false;
    std::string nameBackup_;
    bool confirmDelete_ = false;
    std::string note_;          // the last action's result ("Code copied", "Not a character code")
    std::string noteAt_;        // makerpolish: the row it is shown under (its name; "" the page's top)
    bool codeCopied_ = false;   // makerpolish: Copy Code clicked since the last change (its row says "Copied")
    int sub_ = kSubMain;
    void placeNote(std::vector<Frontend::Extra>& r);   // makerpolish: note_ as an info row under noteAt_
    void edit(int index);
    void commit(const char* tag = "");   // draft_ saved (and the host told); tag: a bar's changes one after another are one step to undo
    charmaker::Preset last_, saved_;     // creator: as of the last commit / the last save
    std::vector<charmaker::Preset> undo_;
    std::string undoTag_;
    int part_ = kPartHead, color_ = kColorSkin;
    float hsv_[kColorCount][3] = {{0.07f, 0.45f, 0.80f}, {0.07f, 0.60f, 0.35f}, {0.60f, 0.60f, 0.60f}, {0.60f, 0.40f, 0.40f}, {0.33f, 0.85f, 0.65f}, {0.55f, 0.10f, 0.45f}, {0.96f, 0.60f, 0.80f}};   // (the bars; a color set: its own)
    bool asking_ = false;
    std::vector<Frontend::Extra> editRows(bool unlocked);   // a character's page: every row
    std::vector<Frontend::Extra> splitRows(std::vector<Frontend::Extra> all);   // the rows of the part shown (sub())
    CreatorView listView();
    void moveButton(CreatorView& v);   // Play / Pause in the bottom row
    void packView(CreatorView& v, bool ro, bool unlocked);   // creator (charmaker_packview.cpp): a pack's bodies
    std::vector<int> packChoices(int slot) const;
    void setPackBody(int def);
    void fresh();               // a page opened: no steps to undo
    bool readOnly() const;
};

}   // namespace hotd::game

// fe2 (user 2026-12-22: "I would like the hotd2 characters to be categorized by types like players, human npcs,
// creatures, and bosses if they are humanoid while separated by chapters"; "the hotd1 character selector category ... is
// fine but just make the same format for hotd2"): a mod character's type and chapters, the one place both are decided.
// Character Select's HOTD2 tab orders its grid by them (game/charsel_tabs.h orderByKind) and the Gallery's HOTD2 section
// files its entries by them (game/gallery.cpp galleryRegisterMods).
//
// mod.ini [character] keys (assets/mods.cpp parseCharLine):
//   category = player | human | creature | boss       (the type; the body is group = human / creature as before)
//   chapter = 1, 2, intro, recap, ending, training    (the chapters it appears in; none: listed last)
// A character that names no type: its rig file's family (HOTD2's file names: player* the players, boss* / b6boss* the
// bosses), else its group (creature: Creatures, human: Human NPCs).
#pragma once

#include <string>
#include <vector>

namespace hotd::game::charkind {

enum Kind : int { kPlayer = 0, kHuman = 1, kCreature = 2, kBoss = 3, kCount = 4 };
// chapter codes (ModPack::CharDef::chapters): 1-9 the chapters, and these
constexpr int kPrologue = 0;   // intro / recap / prologue: before Chapter 1
constexpr int kEnding = 10;
constexpr int kTraining = 11;   // HOTD2's Training mode

// the type's name in Character Select ("Players", "Human NPCs", "Creatures", "Bosses"; the language files translate it)
const char* name(int kind);

// the type: `declared` the [character]'s own (category =: 0-3; -1 none), `group` its body group ("human" /
// "creature"), `rigFile` its rig (the file's name decides when nothing is declared)
int kindOf(int declared, const std::string& group, const std::string& rigFile);

// the chapter a list is ordered and labelled by: its first numbered chapter (1-9), else the first of prologue, ending,
// training; -1: an empty list
int first(const std::vector<int>& chapters);

// the order key inside a franchise: by type, then first chapter (none last); ties keep the mods' order
int orderKey(int kind, int firstChapter);
// h2front: Character Select's HOTD2 tab: a character with an `order =` line (1-999) comes before every one without, by its
// number; the rest by orderKey
int selectKey(int order, int kind, int firstChapter);

// a chapter code's name ("Chapter 2", "Prologue", "Ending", "Training"; English: the language files translate it)
std::string chapterName(int chapter);

// Character Select's group line for a HOTD2 character, translated: "Creatures" / "Creatures, Chapter 2" (its first)
std::string groupLine(int kind, int firstChapter);

// the Gallery's "Appears" line, English: "Chapter 6" / "Chapters 1, 2, 3, Prologue, Ending" ("" none)
std::string appears(const std::vector<int>& chapters);

} // namespace hotd::game::charkind

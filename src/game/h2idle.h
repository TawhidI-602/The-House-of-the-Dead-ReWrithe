// The standing idle a HOTD2 body starts in (the Gallery) and stands in (the Character Creator, h2StandFirst): one table, body ->
// clip. A body not in it keeps its card's first clip.
#pragma once

#include <string>

namespace hotd {
struct ImportSkin;
}

namespace hotd::game {

// the clip's family and place ("zom_32") for the rig file's body, nullptr: the card's own first clip
const char* h2IdleClip(const std::string& rigFile);
// HOTD1's bodies (the same table's other half): the calm motion a creature type stands in where its own first one is an
// attack pose (a weapon over the head, arms up), nullptr: its own first
const char* h1IdleMotion(int type);
// degrees the Gallery turns the model so that clip faces the camera (the flying bosses' is side-on)
float h2IdleYaw(const std::string& rigFile);
// that clip moved to the front; false: the body has none in the table (or the file lacks it)
bool h2IdleFirst(ImportSkin& skin, const std::string& rigFile);
// then the ways it walks up to the player, as the next ones (a creature; the same lists). After h2IdleFirst
void h2WalksNext(ImportSkin& skin, const std::string& rigFile);
// the Gallery's order (user 12-28: "the walking paused should be the default"): a creature's walks, then its wait; the
// others as h2IdleFirst
void h2WalkFirst(ImportSkin& skin, const std::string& rigFile);
// the Character Creator's: a creature upright, its front and parts to be seen (the zombies' waiting stance), not down on
// its hands or bent double as some of them wait; the others as h2IdleFirst
bool h2StandFirst(ImportSkin& skin, const std::string& rigFile);

}   // namespace hotd::game

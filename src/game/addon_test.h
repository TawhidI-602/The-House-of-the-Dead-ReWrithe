// (testing) HOTD_ADDON_TEST=<script file>: the setup's HOTD2 Add-on page driven through its own event handling, as a
// player uses it: files dropped, its buttons clicked where they are drawn. No window is needed and nothing is shown.
#pragma once

#include <string>

namespace hotd::game {

class Launcher;

// One command a line (UTF-8):
//   check                 the files check (the HOTD1 files of launcher.ini)
//   open                  the Game files page, its "HOTD2 Add-on..." button clicked
//   free <MB>             (before open) the free disk space the build sees
//   drop <path>           a file or folder dropped on the page
//   click <name>          build | cancel | remove | back | yes | no | play | beside
//   key <enter|esc>
//   wait                  until nothing is checked or built (the progress printed as it goes)
//   waitfrac <0..1>       until the build is that far
//   shot <png>            the page's picture
//   text                  the page's lines, as drawn
// Prints "ADDON ..." lines. 0: every command could be done.
int runAddonPageScript(Launcher& menu, const std::string& file);

} // namespace hotd::game

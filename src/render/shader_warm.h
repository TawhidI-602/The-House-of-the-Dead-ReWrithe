// A PC's first start: the 3D's shaders take the graphics driver 5-12 s to compile (it keeps them on the disk after that), and a
// driver lets the program that asks do nothing else with it meanwhile, on any of its threads (NVIDIA, measured). So they are
// compiled once by a second, hidden copy of the program (--warm-shaders <file>) while the launcher and the menu run, which hands
// them over as the driver's own bytes in a file. A note in the settings folder says for which driver and shaders that was done; it is
// written first, so a driver that cannot do it is asked once. Windows with OpenGL only; elsewhere the first view waits
#pragma once

#include <string>

namespace hotd::shaderwarm {

void start(const std::string& noteFile);   // after the game's context is made
bool ready();                              // the copy is done, or none was needed (asked each frame)
void wait();                               // until then (at most a minute): before the views' own shaders
int child(const std::string& file);        // --warm-shaders <file>: the copy's whole work; the exit code

} // namespace hotd::shaderwarm

// setupwindow (user 2026-12-23: "the size of the rewrithe setup needs to change to be modern sized and resizeable"):
// how large the setup window opens and how small it can be dragged. The page scales to whatever size it has
// (launcher.cpp render()).
#pragma once

namespace hotd::game {

struct SetupSize { int w, h; };

// workW x workH: the display's usable area (window units); scale: Windows' display scaling (1, 1.5, 2)
// the smallest size: the 960 x 600 design at the display's scale, smaller where the screen is
SetupSize setupWindowMinimum(int workW, int workH, float scale);
// the size to open at: the remembered one (savedW x savedH; 0: none) while it fits the screen; else about 65 % of the
// work area's height, not under the design's size at the display's scale, not over the screen, in the design's 8 : 5
SetupSize setupWindowSize(int workW, int workH, float scale, int savedW, int savedH);

} // namespace hotd::game

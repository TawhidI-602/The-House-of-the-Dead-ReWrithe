// Character Creator, testing only (HOTD_MAKER_PROBE=<spec file>, with HOTD_MAKER_SHOT for the hidden window): pictures and
// numbers of many custom characters in one run, for the checks of the colors, the waist and the photographs
// (docs/charmaker.md "Checks"). Each line of the spec: a word and key=value pairs
//   shot body=2 head=2 top=13 bottom=17 [height= build= head_size= skin=#RRGGBB hair= top_color= bottom_color=]
//        [src=pc] [w= h= yaw= dist= panx= pany=] [frame=] [motion=MO_...] [headcam=1]
//   photo slot=1 type=13 [src=pc]     the page's photograph (charmaker_thumbs.h) with its framing
//   parts type=13                     its part models: class, model, base colors, sizes (text)
// The pictures (RGBA, w x h each) go one after another into <spec>.raw, a line for each into <spec>.txt
#pragma once

#include <string>

namespace hotd::game {
class Gallery;
class CharMakerThumbs;
int charMakerProbe(Gallery& g, CharMakerThumbs& thumbs, const std::string& specFile);   // the pictures made
}   // namespace hotd::game

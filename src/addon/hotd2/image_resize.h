// HOTD2 add-on: a picture made smaller or larger with a 3-lobe Lanczos filter (two passes, 22-bit fixed point weights).
// Our own code.
#pragma once

#include "addon/hotd2/formats.h"

namespace hotd::hotd2 {

Image resizeLanczos(const Image& src, int w, int h);
// the same with a 4-tap cubic
Image resizeBicubic(const Image& src, int w, int h);
// the same on premultiplied colors (transparent pixels give none), as the prototype's library resizes an RGBA picture
Image resizeLanczosRgba(const Image& src, int w, int h);

} // namespace hotd::hotd2

// A pack's gun flash in HOTD2's way (gunflash, user 2026-12-23; a [model] with gun_flash = hotd2, docs/modding/models.md). HOTD2 kept
// HOTD1's shot effect (0x95270: the flash at the aim for 10 frames and the ball flying into the picture for 60) with other models; two
// things differ: its ball is drawn only when the shot hit nothing (NAOMI program 0x0C09996C), and the flash has one size (the PC's
// HOTD1 draws its own at 0.8 of the arcade's). Drawing only: the game's tasks run as ever.
#pragma once

namespace hotd::game {

// the active packs give the shot's flash and ball so (looked up again when the packs change)
bool packGunFlash();
// a frame's end (the shots are resolved): with such a pack the balls of the shots that hit something are not drawn, their first frame too
class Runtime;
void gunFlashFrame(Runtime& rt);

} // namespace hotd::game

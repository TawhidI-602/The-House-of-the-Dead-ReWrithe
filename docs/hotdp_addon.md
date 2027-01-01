# The prototype add-on

The 1997 arcade prototype of The House of the Dead (its title screen says "The House of Dead"; MAME calls the set `hotdp`)
as looks for the normal game. As with the HOTD2 Add-on ([hotd2_addon.md](hotd2_addon.md)), the player drops their own dump
into the setup, the pack is built on their PC, and no game data is in the repository or in a release. Playing the prototype
itself is not part of it. Code: `src/addon/hotdp/`, setup page `src/game/proto_page.*`; tests: `hotd_unit hotdp`.

## Input
The 25 chips are found by CRC32 in a zip, a zip inside a zip, a folder or loose files. Two dumps of `tex1.27` are in use; both
are accepted.

## What the pack holds
One switch each; anything identical in Revision A is left out.
- Title logo: the prototype's "The House of Dead", or the same with a second "The" (its own first one copied over "Dead", as
  the release has it; not in the prototype); chapter cards 1 and 2 (one switch: the game takes one set of cards; the prototype has no cards 3 and 4).
- Continue with its digits; Game Over.
- The boss pictures of the Chariot ("Bacchus") and the Hangedman ("Devilon").
- Cyril's axe, held and thrown; Kenfis in its three kinds, without wings. These two are models for the arcade models: with PC
  models the PC game's own are drawn.

- Kenfis, a choice on the pack's page (importer 5): Automatic (each release dog gets its own prototype one), Version 1 / 2 / 3
  (every Kenfis is that one of the prototype's three, all parts and wound steps of the release types 0, 8 and 40) or Off.

The places of the logo and of Continue on the screen are ours; the prototype's were not read from its program.

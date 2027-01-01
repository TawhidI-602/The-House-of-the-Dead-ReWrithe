# Shot Damage (GitHub #65)

Options > Gameplay "Shot Damage": 25, 50, 75, 100, 125, 150, 200, 300, 400 %. launcher.ini `shotdamage=` (25-400),
`--shot-damage N` for one run. Default 100%: the arcade's own numbers, not one of them touched.

- **What it scales** (`port/shot_damage.h`; rounded, a hit that did damage keeps at least 1): what a shot takes from a
  creature's life (every creature and prop with body parts), the Chariot's plates and hand, the Magician. Armour and
  blow-off counts, and the small things that take a set number of shots (fireballs, the Magician's pieces), are as before.
- **Where:** Story (Arcade, Chapter Select, co-op, Sonic Mode) and Horde. **Not** PC Mode (the character's own damage
  is the base and nothing is put on top), Survival (its shop is balanced on the arcade's numbers), Boss Mode (its times),
  The Typing of the Dead 0 or the attract demo.
- **High scores:** not 100%: the game enters no table, as with the cheats.
- **Online:** the host's value goes to every PC with the other settings (protocol 24: all PCs need this version); a PC
  joining a running game gets it too, so its catch-up replays the same hits.
- Changed during a game: it counts from the next game.
- **Above 100% and the scripts:** the Hanged Man still cannot die before Chapter 4's part where he flies off.

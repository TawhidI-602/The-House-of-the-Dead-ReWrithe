MOD PACKS: drop a pack's folder in here. A pack is one entry in Options > Mods that switches a whole set of mods
together (for example "HOTD 2 in HOTD 1": the characters, the HUD, the gun sound, the music). Its panel on the Mods
page lists its parts, each with its own switch, and its choices ("Player 1: James / Kate / Rogan").

A pack is a folder with the same category folders inside as mods\, one mod per folder, and an optional pack.ini:

  packs\my-pack\pack.ini
  packs\my-pack\preview.png                 the picture on its panel (optional; 16:9, e.g. 320 x 180)
  packs\my-pack\models\hotd2-kate\...
  packs\my-pack\hud\hotd2-hud\...
  packs\my-pack\sounds\hotd2-gun\...

pack.ini:

  [pack]
  name = My Pack
  author = you
  version = 1.0
  description = One line about it

  [choice.players]                          exactly one of these is on (the panel shows it as a setting)
  label = Player 1
  options = hotd2-james, hotd2-kate
  default = hotd2-james

  [uses]                                    the game's own mods switched on (and set) while the pack is on
  hotd2-effects = on
  hotd2-effects.sink = On

Turning the pack off gives the game's own mods back as you had them. Unzip a downloaded pack here: zips are not read.
How it all works, step by step: docs/modding/packs.md (the Modding Guide).

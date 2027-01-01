MODS: drag and drop. Put a mod's folder into the category folder it belongs to, start the game, done.
A new mod is switched ON at the next start; Options > Mods turns it off, changes the order (the mod higher in
the list wins where two change the same thing) and shows its settings. Nothing here changes the game's own files.

  textures\    texture packs: pictures that replace the game's (PNGs named by texture ID)
  models\      model packs: your own 3D models in place of the game's (OBJ, glTF or GLB); rig\<character>.glb: a rigged character (docs/rigged_characters.md, Highly Experimental)
  sounds\      sound mods: your sounds in place of the game's (WAV or OGG)
  music\       music mods: your songs in place of the CD tracks (OGG, MP3 or WAV)
  weapons\     weapon mods: changed weapons for Horde and Survival (weapons.ini and their sounds)
  hud\         HUD mods: your own pictures for the HUD (hud\<label>_<id>.png and hud.ini: docs/modding.md "Custom HUDs")
  maps\        maps: custom Survival arenas (a mod.ini with an [arena] section)
  characters\  characters: Character Creator characters (.ini files) to play as
  gameplay\    gameplay mods: the game's own code mods (Ragdoll, Big Head ...); they need a mod.ini
  packs\       mod packs: a folder with category folders inside it (a "HOTD 2 in HOTD 1" collection); one switch for all of it

A mod is a folder: mods\sounds\My Sounds\sounds\cue30.wav. A mod.ini in it is optional (it gives the name, the
author, a description and settings); without one the category says what the mod is and the folder name is its name.

Something wrong? Options > Mods > Open Mods Log (mods.log in the settings folder) lists every mod, what it
changes and every problem (a broken file, a file the game does not use, two mods changing the same thing). If the
game crashes, its crash report names the mod whose file it loaded last: turn that mod off.

How to make every kind of mod, step by step, with the file names and the rules: the Modding Guide, docs/modding.md (in the source: docs/modding/ has one page per kind of mod) or the project's page on GitHub.
Do not share files exported from the game.
Languages are not mods: they go in the languages\ folder next to this one.

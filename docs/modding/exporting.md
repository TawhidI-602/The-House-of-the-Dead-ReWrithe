# Exporting the originals (`--export-all`)

[Modding Guide](../modding.md) > Exporting

**What it is.** Every mod starts from the original: the export writes the game's own models, pictures, sounds and 2D
sprites **from your own game files** with exactly the names a mod uses. Edit a file, drop it in a mod folder under the
same name, and it replaces the original.

```
hotd --export-all C:\work\hotd-export [--models arcade|pc]
```

From **your own** arcade ROMs and PC install (both when both are set up; `--models` picks one). It writes:

```
C:\work\hotd-export\
    README.txt              what is where (and: never share these files)
    models\<arcade|pc>\     every model, each ID once: <name>_o<ID>.gltf (+ .bin, .png: Blender opens it directly) and .obj (+ .mtl)
    models_index.tsv        ID, name, files, triangle count, first stage that has it
    textures\<arcade|pc>\   every texture as <label>_<ID>.png, index.tsv (textures page)
    hud\<arcade|pc>\        every 2D sprite as <label>_<ID>.png (the HUD, cards, labels); hud_index.tsv lists them ("Custom HUDs")
    sounds\cue<N>_<label>.wav   every PC cue's sound (16-bit mono at its own rate)
    sounds_index.tsv        cue, file, what it plays, length in seconds
    music_index.tsv         the CD tracks the game found (your own rips), by number
```

Models keep the game's own space and units, so an edited file lines up without any transform. Textures and models of the
arcade carry the texture IDs in their names, so editing the picture next to a model works as on the textures page.
The songs themselves are not copied: they are the files you ripped (`music_index.tsv` says where each is), and the
arcade board's own songs and effects, which the board makes, are not exported (their PC cue's sound is). To get a song
of the arcade board as a file, record the Jukebox with `--jukebox-test <folder>` (it writes WAVs).

**The export is made from your files and is yours alone: never share it, and never put exported files in a mod you
share.** Share only what you made.

## Smaller exports

| Command | Writes |
|---|---|
| `hotd --export-all <folder> [--models arcade\|pc]` | everything above |
| `hotd --export-textures <folder> [--models arcade\|pc]` | the textures and `index.tsv` ([textures](textures.md)) |
| `hotd --export-models <folder> --model-ids 781,a23 [--models arcade\|pc]` | the models you name, as OBJ ([models](models.md)) |
| `hotd --export-hud <folder> [--models arcade\|pc]` | the 2D sprites only ([hud](hud.md)) |
| `hotd --export-rigs <folder> <regions>` | the rig templates and motions as clips ([rigged characters](../rigged_characters.md)) |
| `hotd --export-lang <code>` | the language keys ([languages](languages.md)) |
| `hotd --jukebox-test <folder>` | the Jukebox's songs as WAV files ([music](music.md)) |

All of them need your game files set up the usual way (the launcher's first-run page, or `--arcade <zip> --pc <folder>`).

## Tutorial: export and look around

1. Make an empty folder, for example `C:\work\export`.
2. In the game folder run `bin\hotd.exe --export-all C:\work\export`. (Your own arcade ROMs and PC install must be set up, as
   for playing. It takes a few minutes.)
3. It prints what it wrote. On the test machine: arcade **7465 models, 6190 textures, 628 HUD sprites**; PC **4147 models,
   84 textures, 1689 HUD sprites**; 217 sound files; the 2 skeleton families of the rigs.
4. Open the index files, they say what is what: `models_index.tsv` (ID, name, triangles, first stage), `textures\arcade\index.tsv`
   (ID, size, which chapters and models use it), `sounds_index.tsv` (cue, what it plays, length), `hud_index.tsv`,
   `music_index.tsv`.
5. Open a model in Blender (the `.gltf` next to its `.bin`), a texture in an image editor, a sound in Audacity. Edit, then put
   the file into your mod's folder **under the same name**: the next pages say which folder.

Never share the exported files, they are the game's.

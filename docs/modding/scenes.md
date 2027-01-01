# Scripted scenes

[Modding Guide](../modding.md) > Scenes

**What it changes.** Adds a real-time cut-scene of your own: glTF scenery, rigged glTF actors playing their own clips (or
the game's own bodies playing the game's own motions), camera moves on smooth curves, fog and light that change over time,
black-outs, sounds, music, pictures and captions. A scene that says `intro = on` can be picked as the game's intro
(Options > Video > **Intro**) and as the Remake menu's background (Options > Video > **Menu Background**). **How the game uses it.** It draws the scene in its own
renderer; nothing in it touches game state, scores or online play.

## Where the files go

```
mods\maps\<scene>\
    mod.ini          [mod] with type = scene
    scene.ini        the scene (below)
    models\          your glTF / GLB files (any folder inside the mod works)
    audio\           WAV / OGG / MP3 (music) and WAV / OGG (sounds)
    pictures\        PNG
```

Try the example: turn on **Example: Scene** (`mods\maps\example-scene\`, off until you do). Check a scene without the menu:

```
bin\hotd.exe --scene mods\maps\example-scene --size 1280x720 --shot-at 0 --shot-at 120 --shot-dir C:\work\shots
```

writes `scene_f0.png` and `scene_f120.png` (no window, no sound) and prints the scene's problems (`scene: note: line 12: ...`).
Behind the menu a scene has no captions or pictures, its black-outs are passed over and each cut is cross-faded, as the
game's own intro there. `--scene-menu` draws the frames that way.
`--scene-standins` draws every actor that has a stand-in as its stand-in (as when its rigs are not wanted).

## mod.ini

```ini
[mod]
name = My Scene
author = you
type = scene
default = off
```

## scene.ini

Times are **frames** (60 a second unless `rate =` says otherwise). Places are the game's space: x right, y up, z forward
(left-handed). File names are relative to the mod's folder and must stay inside it. `;` starts a comment. A line the game
does not understand is left out with a note naming the line; a scene with no usable camera does not play.

### [scene]

| Key | Meaning | Default |
|---|---|---|
| `name` | shown on the Intro option | the folder |
| `rate` | frames a second | 60 |
| `length` | frames | the last camera's end |
| `fov` | vertical field of view, degrees | 41.1 |
| `near`, `far` | the camera's planes | 0.8, 8000 |
| `ambient`, `diffuse` | the light's two shares: ambient = color x intensity x ambient, diffuse the same | 0.3, 1.0 |
| `clear` | the empty picture's color: `fog` (the fog's color, black without fog) or `r, g, b` (0-255) | fog |
| `intro` | `on`: offered as the intro and the menu's background | off |
| `menu_filter` | `off`: behind the menu, the models in their own colors: no fog, white light as bright as the scene's strongest channel | on |
| `caption_font`, `caption_size`, `caption_spacing`, `caption_bold` | a TTF / OTF / TTC in the mod for the captions (a letter it lacks: the subtitle font mod's, then the game's fonts); their size (em on a 480-line screen); extra space after each letter (a share of the em); `on`: thickened letters | none, 20, 0, off |
| `rigs_with` | a mod id: the actors' rigs only while that mod is On; Off: their stand-ins (a pack's scene whose models are another member) | |

### [environment]

Each key holds from its frame until the next key of its kind.

| Key | Values |
|---|---|
| `fog` | `frame, r, g, b, near, far` (0-255; linear fog by view depth, `near` may be below 0) |
| `light` | `frame, r, g, b, intensity` (0-1) |
| `light_dir` | `frame, pitch, yaw` (degrees: pitch down from level, yaw from +z toward +x) |
| `black` | `from, to` (the picture black: fades and cuts) |
| `actor_light`, `actor_light_dir` | the same as `light` / `light_dir`, for the actors only (none: the scene's light) |

Every model is lit as color x (ambient + diffuse x |n . light|), then fogged.

### [piece] (scenery, as many as you like)

`file` (glTF / GLB), `from`, `to` (frames shown; default always), `sky = on` (a backdrop: drawn first, round the camera, behind everything; its pictures clamped at their edges) or `sky = follow` (round the camera, drawn as scenery: repeating pictures, lit evenly (no facets: half the diffuse), not fogged; a sky dome made to tile), `scale` (one number or x, y, z), `rotation` (degrees about
x, then y, then z), `offset`. The file's points are taken as the game's space, as a [model pack](models.md) takes them
(`scale = -1, 1, 1` mirrors a file made right-handed).

### [camera] (one segment each)

`from`, `to`: the frames it covers (a later segment wins an overlap). `start`: the curves' time at `from` (default 0).
Then one key a line for each channel:

```
pos.x = time, value, out, in      ; time from the segment's own zero; slopes in value per frame
```

Channels: `pos.x pos.y pos.z target.x target.y target.z` (all six needed), `roll` (degrees, positive turns the picture
clockwise) and `fov` (degrees). Between two keys the value follows a cubic Hermite curve (the slopes times the keys' distance
in time); `out` alone sets both slopes; none: 0 (an eased stop). Before the first key and after the last, the end values.

### [actor]

| Key | Meaning |
|---|---|
| `name` | for the notes |
| `rig` | a rigged glTF / GLB (a skin); without a skin it is drawn rigid at the actor's place |
| `clip` | the clip by name, or `#<n>` its index (default the first) |
| `clip_start`, `clip_speed`, `loop` | seconds into the clip at `from`, its speed, `on` / `off` |
| `from`, `to` | frames it is there |
| `pos`, `rotation`, `scale` | where it stands |
| `space` | `gltf` (the default: the file is right-handed, turned into the game's space as a [rig mod's](../rigged_characters.md)) or `game` (its points are the game's space already) |
| `attach` | `<bone>, <file>`: an unskinned model hung on that bone of the rig (a bone name, or the number its name starts with), as a rig mod's `attach.<bone>`; as many lines as you like |
| `move` | `frame, x, y, z` (a path: straight between its keys; as many lines as you like) |
| `standin` | one of the game's own bodies: its developers' name (`BO_...`, the prefix optional) or type number |
| `standin_motion` | its motion (`MO_...` or a number; none: its standing frame, held: from its own motions when its parts are built for them, as Dr. Curien's `MO_kyu...`); `standin_speed` (motion frames per scene frame), `standin_loop` |
| `standin_offset`, `standin_rotation`, `standin_scale` | the stand-in's place against the actor's |

An actor with only `standin` is always the game's body. An actor with both is the rig, and the stand-in when the rig is
not wanted (`--scene-standins`, or a pack that switches its models off). The stand-ins come from the player's own files,
by the **Models** setting (the arcade's first, else the PC's).

### [sound]

`file`, `at` (frame), `volume` (0-1), `music = on` (the music channel: one at a time, the Music volume; else a sound).

### [picture] and [caption]

`file` (PNG) or `text`, `from`, `to`, `fade` (frames in and out), `rect = x, y, w, h` on a 640 x 480 screen (fitted 4:3 in
the middle of the picture; a caption is centred in its box).

## Limits

- Draw only: no hit areas, no game state. Online the scene is not sent.
- A rig is skinned on the CPU (4 weights a corner): keep actors under ~20,000 triangles each.
- 256 actors at most; pictures PNG only.

## Credits

The format is ReWrithe's own (MIT). Its camera curve (position / target / roll on Hermite keys with in and out slopes) follows
how Sega's games of the period store camera paths, as documented by HOTD2RE (GitFist, MIT).

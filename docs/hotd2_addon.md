# The HOTD2 add-on importer (design)

Status: design + foundations (2026-12-21). Code: `src/addon/hotd2/`. Tests: `hotd_unit mods` (`hotd2_*` cases).

## What it is

A player who owns *The House of the Dead 2* drops their own copy of it into ReWrithe's setup, the same way they drop their
own HOTD1 files. ReWrithe then builds, on their PC, an ordinary mod pack, **HOTD2 in HOTD1**: HOTD2's people as
playable characters; its zombies, civilians and bosses in place of HOTD1's; its HUD, gun, sounds, music, blood, frogs,
car and subtitle font.

- We ship **only our own importer code** (MIT). No HOTD2 file, picture, model, sound, table or number taken from HOTD2 is
  in the repository or in a release, exactly as ReWrithe never ships HOTD1's data.
- The importer's output is a normal pack (`docs/modding/packs.md`); the engine loads it like any other. Nothing in the
  engine knows where the pack came from.
- `author = ReWrithe` in its `pack.ini` (the importer made it; the art stays Sega's / Wow Entertainment's).

### Legal stance (the same as for HOTD1)

- The player supplies their own files. The importer reads them and writes the converted copy on the player's own disk.
- Nothing from HOTD2 is distributed: not in the source, not in releases, not in tests (the unit tests use made-up data).
- The format knowledge is credited: **HOTD2RE by GitFist (MIT)** (cartridge layout, program tables, file formats) and
  **Typing of the Dead EX by Tenome (MIT)** (PRS, texture formats). Our code is our own.
- The importer never runs HOTD2 code (no emulation, no executing `Hod2.exe`); it reads data.
- Children: the importer never converts a child's model (`hito_boyaa`, `hito_garl`, `hito_garl2`, `hitoc`): see
  "The no-children rule" below.

## Inputs and their verification

### Primary input: the MAME `hotd2` set (NAOMI cartridge)

| Set | Program chip (ic22) | CRC32 | Use |
| --- | --- | --- | --- |
| `hotd2` (USA) | `epr-21585.ic22` | `b23d1a0c` | **supported** (the program tables' addresses are known) |
| `hotd2o` | `epr-21385.ic22` | `dedffe5f` | recognized; supported once its table addresses are found (see "Other sets") |
| `hotd2e` (export) | `epr-21805.ic22` | `cc404674` | recognized; as `hotd2o` |
| `hotd2p` (prototype) | `hotd2proto.ic22` | `676318a6` | recognized, refused for now (a prototype program and an extra `rom21.ic21s`) |

All four sets share the same 20 data chips (`mpr-21386.ic1` ... `mpr-21405.ic20s`, 8 MB each; CRCs as MAME lists them).
`hod2bios` (the NAOMI BIOS) is not needed: nothing the importer reads is in it.

Verification:
- Chips are matched **by CRC32, not by name** (MAME split sets keep the data chips in the parent `hotd2.zip` and only
  the program in `hotd2o.zip`; romsets renamed by other tools still work). The player may drop one zip, several zips,
  a folder or loose chip files.
- Each chip's bytes are CRC-checked after reading (the zip directory's CRC is not trusted). A missing, short or wrong
  chip stops the import with its name and the CRC it should have.
- The cartridge is laid out as MAME's `rom_board` region: ic22 at 0 and again at `0x200000`, chip `icN` at
  `N * 0x800000`, the rest `0xFF`. The ISO9660 volumes inside it (textures at `0x800000`, cameras `0x4700000`, models
  `0x4800000`, motions `0x7000000`, sound `0x7800000`, a 1-file volume at `0x4600000`) give the files by name
  (`TRANS.TBL`).

### Optional second input: the HOTD2 PC port

The 2001 PC port's folder (`Hod2.exe`, `pol\`, `tex\`, `mot\`, `sound\`, `evt\`, `cam\`). Checked by `Hod2.exe`'s size and
SHA-1 (the build whose table addresses are known; another build: the tables are looked for by content, as the prototype's
`find_tables.py` does) and the files the steps need being present.

What only the PC port has:
- **The HOTD1 Recap** (the `adv2` stage: `*_hod1` bodies, `curien`, `bg_adv*`, `st_adver*`, `char_adv*`, the `hod1` / `g`
  motions, the `op_demo` camera, `advevtbl` / `adv2evtbl` events, its voices): the `hotd1-recap` scene and the
  `*-recap` boss members.
- PC-only clips, if any turn up.

### What the cartridge gives (step 2a, 2026-12-24, USA set)

Checked against the PC port with private tools; offsets are into the program (`P`, loaded at `0x0C020000`) or RAM
addresses in the 4 MB data block (cart `0x4200000`, loaded at `0x0C800000`). "File n" is the 1-based place in a name table.

| Data | Where on the cartridge | Format |
| --- | --- | --- |
| Texture / model file names | P `0x0D84F4` | `char*[194]` |
| Motion file names | P `0x0D8800` | `char*[19]` (the last has no file) |
| Model ids of each pol file | P `0x0E4D94` lists, `0x0E50A0` counts | `s16*[1+194]`, `s16[1+194]` (157 / 157 counts = models in the file) |
| Motion ids of each mot file | P `0x0DFC44` lists, `0x0DFC94` counts | `s16*[1+18]`, `s16[1+18]` (blocks - 1) |
| Motion lengths | P `0x0DA598` | `s16[motion id]`, 60 Hz ticks |
| Typed skeletons | RAM `0x0CB59DFC` | `Node*[64]`, NAOMI's own type order |
| Node trees | the data block | `u32 model, f32 offset[3], u32 flags, s16 slot, s16 children, u32 child[]` (as the PC's) |
| Attachments | P `0x0E9DA0` | 81 pointers to `{s16 node, s16 0, s16 model, s16 0, ...}`, the PC's order |
| Damage stages | P `0x0CA564` | 88 pointers to `s16[16 nodes][6 stages]` model ids |
| Sound | ISO9660 volume at `0x7800000` | 33 `DTPK` packs: samples + sequences; `AICADRV.BIN` |

Model and motion **ids are numbered differently** from the PC port: the importer works in NAOMI ids (or file + index).

DTPK sample table: `u32` offset of it at header `+0x3C`; there `u32 last index`, then 16 bytes per sample:
`u32 offset (bits 0-22) | flags (bits 23-31)`, `u16 loop start`, `u16 loop end`, `u32 0`, `u32 size`. Flags: 1 = signed
8-bit PCM, 2 = AICA (Yamaha) ADPCM, 0 = 16-bit PCM, +4 = looped. The play rate is not in this table.

**Not on the cartridge** (PC port only): the HOTD1 Recap (its `*_hod1` / `curien` bodies and skeletons, `bg_adv*`
scenery, 19-node motions, events); the bodies `tutorial`, `deka_otoko`, `deka_musume`, `char_adv04_2`.

**Not possible yet from the cartridge:** music. The DTPK music packs hold short instrument samples and MIDI-like
sequences, not recordings; playing them needs a sequence player and AICA voice synthesis (not decoded).

## The setup UX

Where: the setup window's **Extras** page (`src/game/launcher.cpp`, the page that already takes the Spanish PC copy),
a box **"HOTD2 add-on (optional)"**:
- Drop target + **Browse...** button (file picker: zip files, or a folder). Several drops add up (a split set: drop
  `hotd2.zip`, then `hotd2o.zip`). A second box below takes the HOTD2 PC folder (optional).
- On drop: verification runs at once (seconds: CRC of ~170 MB). The box shows the set found (`hotd2 (USA), verified`) or
  what is wrong (`mpr-21394.ic9 missing`, `ic22 is hotd2p: not supported yet`).
- **Build** (or automatically after a verified drop, as the files check does): a progress bar with the step name
  (`Characters 12 / 82`, `Textures`, `Sounds`...), cancellable; the window stays responsive (a worker thread).
- The log: `settings\hotd2addon.log`, one line per step and per output file group, every refusal with its reason;
  the box's **Show log** opens it. A failed step leaves the previous pack in place (build into
  `mods\packs\hotd2-in-hotd1.new\`, swap when done).
- Headless: `hotd --import-hotd2 <zip|folder> [...] [--hotd2-pc <folder>] [--out <mods folder>]` for tests and scripts.
- The player's input paths are remembered in `launcher.ini` (`hotd2addon.input=`), so an update can rebuild without asking.

## The output

- `mods\packs\hotd2-in-hotd1\` (in the player's mods folder), the same layout as the prototype's pack: `pack.ini`, `models\`,
  `sounds\`, `music\`, `hud\`, `textures\`, `maps\` members, the `[choice.*]` groups and `[uses] hotd2-effects = on`.
- `pack.ini`: `name = HOTD2 in HOTD1`, `author = ReWrithe`, `version = <importer version>`, a description that says
  it was built from the player's own HOTD2.
- Version stamp: comment lines at the top of `pack.ini` (`; hotd2addon.importer`, `.dump` = set and chip CRCs,
  `.hotd1`); the engine takes no other file at a pack's top. At start, if the stamp's importer version is older than the
  running one (an update changed the converter) and the inputs are still there, the pack is rebuilt (the setup shows it);
  if the inputs are gone, the old pack stays and the log says so.
- Generated, never edited by hand: a rebuild replaces it whole (the player's On / Off choices live in `launcher.ini`,
  not in the pack, so they survive).
- Size: about 370 MB today (the prototype's pack); the characters member is 142 MB of it. The importer writes compressed
  PNGs inside the GLBs (our own deflate) and nothing it does not need (no scratch output left behind).

## Steps, mapped from the prototype

The prototype is ~7,100 lines of Python + numpy (`private\hotd2tohotd1\tools\`, never shipped). Each step becomes a C++
module under `src/addon/hotd2/`, one concern per file.

| # | Step | Replaces | Input | Needs PC? |
| --- | --- | --- | --- | --- |
| 1 | Cartridge reader: chips by CRC, the `rom_board` image, ISO9660 volumes, program tables (texture descriptors, palettes) | `naomi.py` | NAOMI | no |
| 2 | PRS decompression | `prs.py` | both | no |
| 3 | Formats: textures (twiddled, VQ, 4/8-bit palette, linear; ARGB1555 / RGB565 / ARGB4444), models (pol: chunks, strips, references), render state (`blend_mode`, `apply_render_alpha`), skeleton node trees, motions | `hod2data.py` (decoders) | both | no |
| 4 | Table reader: the cartridge tables above; `Hod2.exe` for the recap | `exe.py`, `find_tables.py` | PC | recap only |
| 5 | GLB writer (+ PNG with deflate) | `glb.py`, `png.py` | - | no |
| 6 | The HOTD2 "game": model id -> pol file / index, NAOMI-for-PC model matching by geometry, attachments (hair) | `hod2data.Game` | both | no (recap only) |
| 7 | Character GLBs: one rigged GLB per skeleton (nodes, one skin, materials, clips), waist band | `convert.py` | both | no (recap only) |
| 8 | Rig fix-ups: chest under hips, neck pivot, waist skinning, part turns, re-binding the recap bodies, clip labels | `reparent.py`, `neckpivot.py`, `waistskin.py`, `turnpart.py`, `rebind.py`, `clipnames.py` | - | no |
| 9 | Rig members (`[rig]`) and playable characters (`[character]` cards) | `rigpack.py`, `charpack.py` | GLBs | no |
| 10 | Per-part members onto HOTD1 bodies (zombies, hostages, creatures/frogs, bats, car, gun) | `buildpack.py`, `hotd1body.py`, `hotd1skel.py`, `fitpart.py`, `carpack.py`, `batpack.py`, `gunpart.py`, `glbpatch.py` | NAOMI + HOTD1 | no |
| 11 | Bosses (rig members node by node / by role) | `bosspack.py` | GLBs | recap bodies: yes |
| 12 | Sounds (music: see above) | `audiopack.py` | NAOMI DTPK | music only |
| 13 | HUD (+ HOTD2 crosshairs) | `hudpack.py` | NAOMI `scr_common` | no |
| 14 | Blood, blood pool | `bloodpack.py`, `poolpack.py` | NAOMI | no |
| 15 | Subtitle font | `subfont.py` | NAOMI `scr_jimaku_e.bin` (73 glyphs, same silhouettes as the PC's) | no |
| 16 | HOTD1 Recap scene + recap bodies | `recappack.py`, `evtdis.py` | PC | **yes (PC only)** |
| 17 | `pack.ini`, order, choices, stamp | `buildpack.py` (pack part) | - | no |
| 18 | Setup UI + `--import-hotd2` | (new) | - | - |

Not ported (developer tools only): `audit.py`, `raster.py`, `refsheet.py`, `rigsheet.py`, `clipsheet.py`,
`blender_*.py`, `validate.py`, `warpcheck.py`, `assemble_check.py`, `roster.py`, `tables.py`, `statics.py`, `h1_assemble.py`.
`warpcheck.py` / `validate.py` become unit-test style checks of the importer's own output where they guard a rule.

The HOTD1 side (step 10's HOTD1 skeletons and parts) comes from the player's HOTD1 files that ReWrithe already reads,
through the engine's own loaders (what `hotd --export-all` writes today), not from files on disk.

## The no-children rule

The importer never writes a child's body, part, card or texture: `hito_boyaa`, `hito_garl`, `hito_garl2`, `hitoc`.
- A single list (`no_children.h`, `isChildBody`) in the importer; every step that picks bodies filters through it, and the pack step
  asserts (fails the build, does not skip silently) that no member names one, as `rigpack.py` / `charpack.py` do.
- A unit test checks the list and the assertion.

## Verification against the prototype

Each ported step is checked on the real dump **locally only** (outputs under `private\` or the scratchpad, never
committed): the C++ output against the Python output, byte for byte where the format allows, else by content, and
every difference written down (STATUS). Known, accepted difference: PNGs inside GLBs are compressed by our deflate,
not zlib's, so PNG bytes differ; the decoded pixels must be identical.

## Other sets

`hotd2o` / `hotd2e` share every data chip with `hotd2`; only the program differs, so only the program-table addresses
(texture descriptor names / counts / pointers, palette records) move. They will be found by content (the names table is a
run of pointers to `*.bin` strings; the descriptor counts must match the tex files' decoded sizes), the way
`find_tables.py` finds a PC exe's tables, and recorded per CRC. `hotd2p` (prototype) has its own program and
an extra chip: not planned.

## Port order (from step 1)

1. Foundations (this job): cartridge reader + CRC verification, PRS, the format decoders, the PE view, the GLB writer
   with PNG/deflate.
2. Read the cartridge tables above (NAOMI ids), so characters need no PC port.
3. Rigs and characters (steps 6-9).
4. Sounds from the DTPK packs (step 12; music needs the sequence player).
5. HUD, bosses, frogs, bats, car, blood, font (steps 10, 11, 13-15).
6. Pack assembly, stamp, `--import-hotd2` (17), then the setup UI (18).
7. PC extras: the HOTD1 Recap (16).

## Characters (2026-12-24, USA set)

`character.cpp` builds one rigged GLB per body (`bodies.cpp`, `belts.cpp`, `waist.cpp`, `lining.cpp`). More of the
cartridge's tables than step 2a had:

| Data | Where | Format |
| --- | --- | --- |
| Body types | RAM `0x0CB59DD8` | `Node*[87]`; the typed skeletons above are its entries 9 and up |
| Belts per body type | RAM `0x0CBF3DCC` | `{u32 n, rows}*[87]`, records as the PC's (corner places and maps) |
| Belt joint tables | P `0x0EE308`, `0x0EE470`, `0x0EE5D8`, `0x0EE740` | `s32[5]` per belt; which one: by body type |
| Worn hair | the attachment table | by place in it |

The arcade mixes each PC motion family over its mot files; `motion_families.inc` lists the blocks per family (indices,
read by comparing the two byte for byte). 59 of the 67 bodies the prototype used are on the cartridge; its samson is a
16-node body with no family of its own, so it has no clips. Two of the people family's motions are not on the cartridge.

### The characters-hotd2 member

`characters_member.cpp` writes the member: one GLB and `[character]` section per body, `parts\gun.glb` (`gun_part.cpp`:
James's pistol, for the people whose hand holds none), `sounds\` (James's and Gary's hurt cries: samples 0-4 of
`HOD2DAT_COMMON_VO.bin`, 22050 Hz) and `items\` (`items.cpp`: nine pickups for the Gallery). Each GLB goes through
`rig_passes.cpp` (chest strip skinned to the hips instead of a band; the chest a child of the hips), `look_passes.cpp`
(green wounds red; the players' gun as mesh `gun`) and `clip_passes.cpp` (still / death / lying / getup labels, the
opening clip first). `hotd2_check character` still writes the GLBs before these passes.

Left out and said so (not on the arcade cartridge): the recap's Rogan, G, Curien and Magician, `deka_otoko`,
`deka_musume`, `tutorial`, `char_adv04_2`. The cards have no `chapter` lines (which stage loads which body is in the
program's event scripts, not read yet). Samson is the cartridge's ordinary 16-node body and has no clips of his own.

Chapter 1's boss (`judgment.cpp`) is two cards, **Judgment: Kuarl** (`boss1q`) and **Judgment: Zeal** (`boss1z`), with
`chapter = 1`. Both trees and their belts are in the program's body type table. Their motions are boss1's: places 6-23
are Kuarl's (his soles meet the floor in the idle), 24-38 Zeal's. Zeal's wings are a third tree (`boss1z_wing`) hung on
his chest, flapping with place 3; its rest is that flap's first frame (`rest_pose.cpp`), and he is lifted by his leg
length because HOTD2 places him in the air by code.


### The zombies-hotd2 and hostages-hotd2 members

`rigs_member.cpp` writes them: one whole rigged GLB and `[rig]` section per HOTD2 body (the table of which body stands in
for which HOTD1 types is at the top of that file), with the same `rig_passes.cpp` / red-blood passes as the characters.
Zombies also get HOTD2's wound looks (`rig_damage.cpp`: the damage stage table at program `0x0CA564`, the weapon hands,
a stump per part) and an upper-arm roll (`limb_roll.cpp`; the angles were measured against HOTD1's motions and are in
the table).

### HOTD1's side (the player's own arcade files)

`hotd1_data.h` is all the importer knows of HOTD1: models with their pictures, body trees and motion angles.
`hotd1_engine.cpp` fills it with the engine's arcade loaders (compiled into `hotd2_check`, not into `hotd2_import`).
The arcade tables start 6 entries before THOTD.EXE's: prototype body or motion `k` is `k + 6` here.

With it, `zombies-hotd2` also gets the per-part `[model]` sections (`zombie_parts.cpp`, `part_fit.cpp`,
`part_glb.cpp`): `dreik`, `lubin`, `moody*`, `semusimana` and the far-off zombies (types 41-43). Rubin's parts come from
the cartridge's `znonoo`, which the PC port changed.

What the zombies throw and hold (`prop_parts.cpp`): Cyril's axe (held, and HOTD1's 30 flying frames) and Drake's knife
and knife hands, on HOTD1's model ids, taken from the cartridge by pol file and index (the cartridge's model table does
not number them as the PC port does). 36 of the 37 are equal to the prototype's; the left hand with the knife thrown
(`181`) has the same 68 triangles and picture in the cartridge's strip order (the prototype took the PC port's file).
The drums are part of the map: HOTD1's.

### The corpses-hotd2 member

`corpses_member.cpp`: HOTD1's lying dead researchers (props `5E4..5E9`) as HOTD2 civilians posed at the last frame of one
of their death clips, settled on a flat floor and put onto HOTD1's corpse (long axis, head on its eyes, floor, length).
HOTD1's blood pool polygons stay under the export's material name (`tex_<id>-c85`), so the game draws them with its own
picture (`H1Material::name`). Each corpse is written twice: `models = arcade` with HOTD1's pool polygons, `models = pc` without
them (the PC version draws its pools itself); both lie on the arcade's corpse, as only HOTD1's arcade files are read.
The arcade ones against the prototype's `corpsepack.py` run on
the importer's own civilian rigs (`tools\cart\corpsecheck.py`): all 6 equal (9,446 triangles, pictures, sections).

### The gun-model-hotd2 member

`gun_model_member.cpp`: the gun chunks (picture 12) of James's right hand, turned square as HOTD1's gun-only model lies
and fitted into its box (`f1000719`). The hand's node space already points the muzzle the right way, so no body fit is
needed. Against the prototype's `buildpack.py --only gun-model-hotd2`: equal (81 triangles, picture).

### The creatures-hotd2 member

`frogs_member.cpp`: HOTD2's frogs (`frog`, `frog_gold`) on HOTD1's (`frog_*`, `gfrog_*`): HOTD1's skeleton with z
negated, so each part is only scaled and mirrored; the head goes with the body, the jaws and hind toes are empty.
`murrer_part.cpp`: HOTD2's Murrer on HOTD1's. `keith_part.cpp`: Keith (`zskamere`) on Saruzou (types 1 and 9): the two
skeletons match node for node, so every part goes on its own part; the waist (model 9243, which no node has) and the
tail go with the hips; a wounded part is the plain model's number + 1 or + 2. The Gallery's creatures without a HOTD1
counterpart are written by `gallery_creatures.cpp` into characters-hotd2.

Against the prototype's `buildpack.py --only creatures-hotd2` + `blendfix.py`: all 32 sections equal (1,158 triangles).

`bats_part.cpp` (the same member, user 2026-12-30): HOTD1 draws a bat as one still model a wing frame (`54`-`67`, shot
`68`, `69`; the hanging ones from `a72` are never drawn). Each gets HOTD2's bat as HOTD2's program puts it together
(class 0x46, `0x0C037E38`): the body `zabat` in motion 0x51F, the wings `zabat_wing` in Zeal's motion 0x1E at the same
tick, 1 over and 2 behind the body's node 1, tipped by 0xE800, with their belts. HOTD2's beat (22 ticks) runs once over
HOTD1's 19 frames. As wide as HOTD1's at its widest (x 0.795), the body's middle on HOTD1's. The shot ones keep HOTD1's
blood triangles. `batpack.py` left the wings out and is not used.

**Joints of the wings' belts:** the program switches to its third joint table for the types 38, 75 and 83 (`0x0C0A14F8`),
in the add-on's count 37 (the bat's wings), 74 (Zeal's) and 82 (the Emperor's Zeal's). Until 12-30 only 82 was known.

### The slugs-hotd2 member

`slugs_member.cpp`: HOTD2's Buyo (`buyo.bin`, taken by place in the file: the cartridge numbers its models apart from the
PC port) on every HOTD1 slug model (crawl `971`-`99d`, burst `99f`, spit `9a0`-`9bd`); no prototype. Crawl: the Buyo's
crawling model stretched by HOTD2's own 60-step table (read from the cartridge's program, found by its shape), 0.3 of the
way as HOTD2 draws it. Spit: the last five frames of its drop from the ceiling backwards (HOTD2's Buyo does not spit; the
head rears as HOTD1's). Burst: its split, flat body; its green blood are blood shapes, so they take the creature's blood
color. Length and height are HOTD1's slug's, the width between the two. The spit blob (`99e`, `9be`-`9db`) stays
HOTD1's. The HOTD1 side of the Gallery keeps HOTD1's slug, as every HOTD2 model.

### The samson-strength member

`samson_member.cpp` + `samson_shape.cpp`: HOTD2's Strength (`boss4`) with his chainsaw as HOTD1's chainsaw zombie
(`type30`), the first of Samson's choices. Saw turned 30 degrees about the wrist and 0.64 as large, upper body 1.25 as
large, chest raised 2.6 and head 1.5 more (where Samson's hit places are), eleven empty `stump_<role>` meshes. The
civilians of `hostages-hotd2` are fitted to HOTD1's civilians' height over the chest (`civ_fit.cpp`).

`tools/hotd2_packdiff.py <reference pack> <built pack> --allow tools/hotd2_packdiff_allowed.txt` compares the importer's
pack with another one member by member and exits 1 on a difference that is not on the list (`--selftest`).

### The magician-hotd2 and car-hotd2 members

`magician_member.cpp`: HOTD2's Magician on HOTD1's (his skeleton is HOTD1's number for number, so parts go on with z
negated alone): 15 parts, 4 stumps, the 40-frame picture loops, the eye scar marked as blood, the afterimage, fireball and
aura (`fx_glb.cpp`), the weak-point panel. Against the prototype's pack (`tools\cart\magcheck.py`): 782 GLBs equal; three
loops that are frozen there (aura, left upper arm, left thigh: only their pictures move) are animated as on the cartridge.
`car_member.cpp` (needs HOTD1's car): equal to the prototype's but for positions within 3.1e-5 units.
The other boss members need the PC port's recap bodies.

### The whole pack

`pack_build.cpp` (`hotd2_check pack <zip> <packs dir> <HOTD1 zip> <regions dir>`): every member into
`hotd2-in-hotd1.new`, `pack.ini` (`pack_ini.cpp`: only the built parts and choices) with the stamp in its comments, then
swapped in; cancel, a failed member or less than 1200 MB free keep the old pack. 34 members of today's 34 + 9 PC-only
left out with the reason. 980 MB (music 762), 248 s (music 234), peak 1.7 GB.

**Music (2026-12-24, later).** The songs are rendered beside each other (at most half the cores, at most 4, below normal
priority) and HOTD1's `music\` names are hard links to the `jukebox\` files (a copy where the drive has no links). The
files are byte-identical to the one-thread ones: on disk 762 -> 420 MB (the pack about 640 MB), the member alone 184 s ->
39-42 s (16 cores, other programs busy), peak 327 -> 505 MB. The songs stay 44.1 kHz 16-bit: less would change what is
heard. Explorer and `copy` count a hard link as a file of its own.

**The setup's page** (`game/addon_page.*`): the Mods page tells a pack made by an older importer (`kImporterVersion`,
`hotd2::packOlder`) and the setup then checks the remembered files (`hotd2_source.txt`) itself, so Rebuild is one
click. Pictures of every state: `HOTD_ADDON_SHOTS=<folder> hotd_unit setup_layout`.

### The members that need only the cartridge (2026-12-24)

One function a member (`small_members.h`, listed in `import.cpp`); shared parts: `around.cpp` (model parts, one picture a
model), `blood_geometry.cpp` (effect surfaces), `sound_member.cpp` (samples of the DTPK packs), `member_file.cpp`.

| Member | From the cartridge | Not on it (said so in the build's notes) |
| --- | --- | --- |
| `items-hotd2`, `ranking-hud-hotd2`, `gun-flash-hotd2`, `blood-spray-hotd2`, `blood-pool-hotd2` | all | - |
| `name-entry-hotd2` | all; the page is drawn by `nameentry_page.cpp` | - |
| `crosshairs-hotd2` | the two arcade sights | the home versions' Bullseye, Scope and Cross |
| `gun-hotd2`, `system-sounds-hotd2`, `creature-voices-hotd2` | samples of `STAGE_COM`, `STAGE_COM2`, `STAGE5_SE`, `START_COIN` | - |
| `civ-voices-hotd2` | adults' lines of `COMMON_VO`, `STAGE1_VO`, `STAGE2_VO`; captions from the program | the women's "Thank you for saving my life." |
| `hud-hotd2` | screen textures (`hud_member.cpp`: frames, lamps, bullets, RELOAD, shoot outside the screen, press start, hold your fire, continue, coins, digits, hit marks, ranking, boss card and bar, game over, sights) | the Magician's weak-point panel (goes with his member) |
| `cards-hotd2` | letters of `scr_chapter_st*`; the motion measured from footage (`card_motion.cpp`) | the Japanese cards carry HOTD1's own names (arcade card sprites `2e..31`, `Hotd1Data::sprite`) |
| `title-hotd2` | `scr_title` | - |
| `subtitle-font-hotd2` | `scr_jimaku_e` (our own TrueType writer, `ttf.cpp`); a few pixels differ from the PC port's letters | - |

`gun-model-hotd2` is not built: it fits the gun to HOTD1's gun model, so it waits for the HOTD1 data source.

## The PC version (optional, 2026-12-24)

The arcade dump is always needed; the player's HOTD2 PC version adds only what the arcade has not. Every model, sound and
picture it has in common with the arcade stays the arcade's.

- **Reader** (`pc_source.*`): a folder (Hod2.exe up to 3 folders down) or a zip. Only the files the build uses are checked,
  by content (`pcNeeds()`); anything else may be changed. Nothing is run, nothing is written there.
- **Built today:** the Bullseye, Scope and Cross crosshairs (`pc_crosshairs.cpp`: the last eight 32 x 32 pictures of
  `tex\scr_common.bin`, pixel for pixel; "HOTD2 Sight" stays made from the arcade's sight), the women's thanks line
  (`civ_voices_member.cpp`, `sound\voice\st2\91_Y_W.wav`), the recap's song in the jukebox and on HOTD1's track 02
  (`music_member.cpp`, `sound\bgm\HOD1_ADV.wav`), four songs of its own modes in the song list (`ITEM_SELECT`, `TRA_MOD`,
  `BOSS_MOD`, `RANK_MOD`; HOTD2's main menu itself starts no song) and the HOTD1 recap (below).
- **Releases** (checked 12-24: the Japanese and English installs, the English / European disc, its five-language
  rerelease, the Japanese disc, a changed program as a no-CD patch leaves it): all give the same six PNGs. The Japanese
  release keeps the pictures in 16-bit color; the English / European one as 4-bit indices with two 16-color palettes in
  Hod2.exe, found there by their content (nothing else of the program is looked at).
- **CD images** (`pc_disc.*`): `.iso`, `.img` or `.cue` of the player's disc, without installing; the files come out of
  the installer's cabinet (`ms_cab.cpp`: the English / European disc's `DATA.CAB`, MSZIP, as in Microsoft's [MS-CAB];
  `is_cab.cpp`: the Japanese disc's InstallShield `DATA1.HDR` + `DATA2.CAB`, format as read by unshield, MIT). No
  installer is run. A zip holding an image: the page asks to unpack it. Microsoft's cabinet does not store folders:
  a file name it holds twice with different content is not given (772 of 2,047 files; all of the Japanese disc's 1,687
  are). The recap will have to pick those by content.
- **Recap bodies** (`pc_game.*`, `pc_recap_files.*`, 12-24): the program's tables (`pc_tables.h`: the Japanese and the
  English / European build) and `pol\`, `tex\`, `mot\` go through the same character builder as the cartridge
  (`body_data.h`). logan_hod1, hou_hod1, curien, samson, boss2/3/4_hod1: the same bytes from the Japanese and the
  English release, installed or from CD; 0 off a fresh run of the prototype's `convert.py`. `hotd2_check pcbody`.
  `rebind.*`: the lying ones stood up (`pcstand`). `recap_rigs_member.*`: magician-rig, hangedman-rig (with wings),
  hermit-rig, curien-recap, 0 off today's pack (`pcrigs`). `recap_looks_member.*` + `shape_fit.*`: the four `*-recap`
  looks on HOTD1's parts, today's pack's parts and places (within 0.001; `pclooks`).
  `recap_cards.*`: the five cards in characters-hotd2. `evt_walk.*`, `recap_scene_member.*`: the hotd1-recap scene
  (`pcscene`; the lying Dr. Curien's root is on his record's place; the captions are HOTD2's eight narration lines). With a PC version the pack has all of these
  (`pack_build.cpp`, 35 members built; `pcNeeds()` checks every file used).
- **Stamp:** `; hotd2addon.pc = yes` in pack.ini only when the PC version was used; without it the pack is byte for byte
  the same as before. The page offers a rebuild when a PC version is chosen for a pack built without one.
- **Test tool:** `hotd2_check pack|member ... [<HOTD1 zip> <regions>] --pc <folder|zip>`; `pack` also prints the longest
  time between two cancel checks. **Cancel inside long steps:** `cancel.h` (`checkCancel()` in the heavy work).

### The Character Creator's tags

`creator_classes.cpp` (a class per texel: the pictures are told apart by the MD5 of their colors; no game data in the code),
`creator_pass.cpp` (each material's extras `creator`, the classes in the picture's alpha; docs/charmaker.md "A pack's characters").
Only the cards the Creator offers are tagged. A picture the tables do not know falls back to cloth (head: kept).

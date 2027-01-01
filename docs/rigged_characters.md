# Rigged characters (rig swaps and custom animations) — HIGHLY EXPERIMENTAL

Drop in **one rigged glTF / GLB** (a mesh skinned to an armature: joints and weights, made in Blender or any tool that
writes glTF) and it replaces a whole character or human-bodied creature, moved by the game's own animation. A rig can
also bring **its own animation clips** for the game's motions.

This is **Highly Experimental**: it works with the rigs we tested (see "What we tested") and the matching of your
bones is automatic but not magic. Wounds and shot-off parts need the rig's own meshes for them ("Wounds and shot-off
parts"); the Ragdoll and Big Head mods work on rigged bodies. It is drawing only: the hit areas, the damage, the scores and online co-op are the game's, with
or without a rig.

What a rig replaces today: **the people** (Rogan, G, Sophie, Dr. Curien, the researchers and hostages, the playable
zombie Sophie) and **the human-bodied creatures** (the zombies of the 18-joint family: Sam, Neil, Kageo, Bentley,
Samson ...). Not yet: the dogs, the small creatures and the bosses.

Contents: [Quick start](#quick-start) · [The game's skeletons](#the-games-skeletons) ·
[Game-ready bone names](#game-ready-bone-names) · [Automatic matching](#automatic-matching-and-fixing-it) ·
[Exporting from Blender](#exporting-from-blender) · [What a rig replaces](#what-a-rig-replaces-replaces-) ·
[Custom animations](#custom-animations) · [Limits and fallbacks](#limits-and-fallbacks) ·
[Troubleshooting](#troubleshooting) · [mod.ini reference](#modini-reference)

## Quick start

1. Make a folder for your mod in the game folder's `mods\models\`, e.g. `mods\models\my-cj\`, with a `rig\` folder in
   it (no `mod.ini` needed; any other place mods go works too: docs/modding.md "Where mods go").
2. Export your rigged character from Blender as glTF ("Exporting from Blender" below) and name the file after the
   character it replaces: `mods\models\my-cj\rig\rogan.glb` replaces Rogan, `rig\kageo.glb` the Kageo zombies. A name
   that is not a character ("cj.glb") replaces **Rogan**.
3. Start the game (a new mod is On; Options > Mods switches it) and start a chapter. `mods.log` (in the settings folder)
   lists, under your mod, which bone went where, in lines you can paste into `mod.ini` to fix anything, and every
   problem (a refused file, a fallback).

For more control use a `mod.ini` `[rig]` section instead (the file can then sit anywhere in the mod's folder):

```ini
[mod]
name = CJ for Rogan
author = you

[rig]
file = models/cj.glb
replaces = rogan, g            ; any names from "What a rig replaces"
scale = 1                      ; x the automatic size (leg length to the game's)
rotation = 0, 0, 0             ; degrees about x, y, z, after the automatic turn (see "Facing")
joint.Bone_07 = head           ; fix a bone the matching got wrong (any role below, or none)
anim.tomaruku = Walk           ; a clip of the file for a game motion ("Custom animations")
```

To see the matching without starting the game: `hotd --rig-template my-cj\rig\rogan.glb` prints a ready `[rig]` section.

## The game's skeletons

The game moves each body as a tree of rigid parts. Two families are human-bodied (the role names are ReWrithe's
**standard bone names**; "class" is the game's own part class, the role table at 0x1184E0 byte 3):

| Role (standard name) | Parent | Class | People (20 nodes) | Zombies (18 nodes) |
|---|---|---|---|---|
| `hips` | the root | 9 | yes | yes |
| `spine` | `hips` | (none) | (blended between hips and chest) | (blended) |
| `chest` | the root (zombies) / hips (people) | 8 | yes | yes |
| `neck` | `chest` | (none) | (blended between chest and head) | (blended) |
| `head` | `chest` | 1 | yes | yes |
| `shoulder_l`, `shoulder_r` | `chest` | (none) | (follow the chest) | (follow the chest) |
| `upperarm_l` / `_r` | `chest` | 2 / 3 | yes | yes |
| `forearm_l` / `_r` | `upperarm` | 4 / 5 | yes | yes |
| `hand_l` / `_r` | `forearm` | 6 / 7 | yes | yes (Samson's saw, Burner's torch: class 16) |
| `thigh_l` / `_r` | `hips` | 10 / 11 | yes | yes |
| `shin_l` / `_r` | `thigh` | 12 / 13 | yes | yes |
| `foot_l` / `_r` | `shin` | 14 / 15 | yes | yes |
| `toe_l` / `_r` | `foot` | 14 / 15 | yes (no toe models on Sophie and Dr. Curien) | yes |
| `coat_l` / `_r` | `hips` | 0 | the coat tails / skirt (where they sit side by side; the people's two tails sit front and back, so one gets a coat name and the other none: it follows the hips) | (none) |

`hotd --export-all` writes both skeletons as glTF files with these names (`rigs\people_skeleton.gltf`,
`rigs\zombies_skeleton.gltf`, "The game-ready template" below) and `hotd --rig-families <regions>` lists every
human-bodied type with its reference pose; `hotd --export-rigs <folder> <regions>` writes only the rigs\ files.

- **Space.** glTF's own: **+Y up, the character facing +Z, its left hand toward +X** (what Blender's glTF exporter
  writes for a character facing Blender's -Y with "+Y Up" on). The game converts it to its own (left-handed) space.
- **Rest pose.** The game's own rest (every joint angle 0) is not a body shape: every part lies along its own axis.
  So the game takes a **reference pose** from the family's own motions (its most upright standing frame) and the
  template files use it as their rest. **Your rig's rest pose does not have to match it**: T pose, A pose or anything
  in between all work. Each bone's rest direction (toward its next bone along the limb) is turned onto the game part's
  direction in the reference pose once, when the rig loads; from then on every bone points where its game part points
  (the reference only decides the bone's twist and the hips' and chest's turn).
- **L / R.** `_l` is the character's own left. The side is decided by where the bone sits (left of the middle or right
  of it), so a rig whose names say "Left" on the wrong side still moves correctly.
- **Units and size.** Any. The rig is sized so its legs (hip to ankle) are as long as the game character's; `scale =`
  multiplies that. A rig without legs is sized by hips-to-head.
- **Limits.** 256 joints at most, 4 weights per vertex (more are left out: normalise to 4 in Blender, "Limit Total"),
  1 048 576 triangles, 64 MB a file.
- **Skinning.** A vertex on one bone moves with it; the vertices weighted to several bones are skinned by **dual
  quaternions** (the bones' turns and places blended as one rigid motion) on every frame where that stretches the
  body's blend bands less than the linear blend, so a bent joint keeps its volume instead of pinching on the inside. The chest keeps its own place on the hips (turned with them), so the waist only bends. A
  bend still squeezes a band's inner side by about bend angle x half the body's thickness / the band's height: for
  HOTD1's deep bends (60-90 degrees at the waist) weight the waist blend over the whole torso, not a short strip.
- **Normals (smooth shading).** With `normals = file` (the default) the rig is shaded smoothly: the file's own `NORMAL`
  per vertex is skinned every frame with the same bones and weights as the vertex (the neck / waist blend and
  `attach.<bone>` models included). A file without normals gets smooth ones made when it loads: each vertex takes the
  mean of the faces around it that lie within 60 degrees of each other, so hard edges (a collar, a shoe's sole) stay
  hard. `normals = face` draws every triangle flat instead.

## Game-ready bone names

A rig whose bones carry the standard names above is matched **exactly, with no guessing**. Everything else (fingers,
twist bones, jaw, hair, props) may stay as it is: a bone without a role follows its parent.

Renaming in Blender (no script needed): select the armature, enter Pose Mode, open the Outliner, double-click a bone and
type the new name. Rename these bones (left and right):

```
hips  spine  chest  neck  head
shoulder_l  upperarm_l  forearm_l  hand_l      shoulder_r  upperarm_r  forearm_r  hand_r
thigh_l  shin_l  foot_l  toe_l                 thigh_r  shin_r  foot_r  toe_r
```

Several spine bones? Name the lowest `hips`, the one the arms hang from `chest`, and leave the ones between with any
name: they are found as spine bones and bend smoothly between the hips and the chest. The same for several neck bones.

## Automatic matching (and fixing it)

Without the standard names the game matches your bones itself, in this order, and logs every decision:

1. **By name.** The common schemes are known: Mixamo (`mixamorig:LeftForeArm`), Blender Rigify (`DEF-upper_arm.L`) and
   the metarig, Unity humanoid (`LeftLowerLeg`), 3ds Max Biped and GTA San Andreas skins (`Bip01 L Calf`), VRM
   (`J_Bip_L_UpperArm`), DAZ (`lShldrBend`). Side markers: `L`/`R`, `Left`/`Right`, `.L`, `_l`, `l_`. Twist, roll, IK,
   pole, end and finger bones are left to follow their parents.
2. **By the skeleton's shape** for what the names did not settle (a ripped rig with `Bone_01`, `joint12` ...): the
   **hips** is where two legs branch downward and the body goes up, the **chest** where the two arms branch sideways,
   the **head** the bone at the top holding the most of the mesh (the one below it the neck); along each arm and leg the
   two longest segments of about the same length are upper arm and forearm (thigh and shin), the **hand** is where the
   fingers branch, the **foot** where the leg turns forward, the toe after it.
3. **By your `mod.ini`**: `joint.<bone name> = <role>` (or `= none`) wins over both.

mods.log lists every bone as a `mod.ini` line with the reason, for example:

```
mods: my-cj: rig:   joint.Bone_03 = hips   ; shape
mods: my-cj: rig:   joint.Bone_17 = upperarm_l   ; shape
mods: my-cj: rig:   joint.Bone_22 = none   ; follows its parent
```

Copy the lines you want to change into the `[rig]` section and edit the role. `hotd --rig-template <file>` prints the
same lines (and a `[rig]` header) without starting the game.

## Exporting from Blender

`File > Export > glTF 2.0`, then:

- **Format:** glTF Binary (`.glb`, the textures inside) or glTF Separate (`.gltf` + `.bin` + the PNG pictures next to
  it, all inside the mod's folder). Pictures must be PNG (a JPEG one shows its material's plain color).
- **Include:** Selected Objects (the mesh and its armature). **Transform:** +Y Up on.
- **Data > Mesh:** Apply Modifiers on (but not the Armature modifier: the exporter keeps it as the skin).
- **Data > Armature:** Use Rest Position on; "Export Deformation Bones Only" is fine (Rigify: on).
- **Data > Skinning:** on; Bone Influences 4.
- **Animation:** off for a plain rig; on (Actions as clips) for "Custom animations".
- Before exporting, **apply** the object's location / rotation / scale (Object > Apply > All Transforms) on both the
  mesh and the armature, face the character to Blender's **-Y** (its front toward the viewer in Front view).

What breaks it: a mesh without an Armature modifier (no skin: refused, the character keeps its own parts), a rig with
no legs or no body going up from them (no hips found: refused unless you name one), scales left unapplied on the
armature (the bones' places come out wrong), more than 256 bones.

**Facing.** A rig whose toes point backward is turned half round by itself (the log says so). `rotation = 0, 180, 0`
does the same by hand; a rig lying down (Z up) needs `rotation = -90, 0, 0`.

## What a rig replaces (`replaces =`)

| Name | Characters |
|---|---|
| `rogan` | Thomas Rogan (both looks) |
| `g` | G (both looks) |
| `players` | Rogan and G |
| `sophie` | Sophie |
| `sophie_zombie` | Sophie as a creature (the bad ending) |
| `curien` | Dr. Curien (both models) |
| `researcher` | the men in lab coats (6 looks) |
| `researcher_woman` | the women (4 looks) |
| `hostages` | every researcher, men and women |
| `sam`, `neil`, `cyril`, `simon`, `kageo`, `bourbon`, `ebitan`, `harris`, `burner`, `taalu`, `bentley`, `gilmore`, `samson`, `robert` | the zombies of that name (every look) |
| `syndy`, `debu`, `neozom`, `disiprin` | the cut zombies (seen in the Gallery / Survival where the game shows them) |
| `zombies` | every human-bodied zombie |
| `type<N>` | one creature type by number (docs/formats.md §25; not the bosses: use their names) |
| `chariot`, `hangedman`, `hermit`, `magician` | the bosses (the Magician by role; the others node by node, below) |

A Character Creator character keeps its body's type, so a rig for that type replaces it too. When two rigs name the same
character, the one higher on the Mods page wins.

## Custom animations

A rig can bring its own clips and play them **instead of** the game's motion for chosen motions. The rest of the time
it follows the game's parts as above.

1. **Find the motions.** `hotd --export-all <folder>` writes `rigs_clips.tsv` (family, clip name, motion number,
   frames at 60 a second, seconds) and `rigs\people_motions.gltf` / `rigs\zombies_motions.gltf`: the game's skeleton
   with **every motion of the family as a clip**, named by the developers' own motion names without `MO_`
   (`z_walk_g`, `tomaruku` ...). Open the file in Blender and play the actions to see which is which. The names are the
   original developers'; we have not named them all by what they do (walk, hit, die ...): the Gallery's viewer
   (`U` cycles the motions) shows them too.
2. **Make your clip** in Blender on your own rig (or retarget one onto it), any length, any frame rate. Name the Action
   (it becomes the clip's name).
3. **Map it** in the `[rig]` section: `anim.<game motion> = <clip name>`. The game motion is its name from
   `rigs_clips.tsv` (with or without `MO_`) or its number.
4. **Timing.** Your clip is **stretched to the game motion's length**: its start on the motion's first frame, its end
   on the last. Put your attack's swing where the game's is (same share of the clip) and the hit lands on the same frame.
   Which frame an attack hits is decided by each creature's own code, not by the motion: the export does not know it yet
   (watch the motion in Blender and match the moment the arm is out).
5. **The catch: the hit areas stay the game's.** The shots hit the game's own (hidden) body, posed by the game's motion.
   A clip that moves a limb far from where the game's motion has it can be shot where it is not drawn. Keep the clip's
   limbs near the game motion's (`*_motions.gltf` shows them).

The clip's hips follow the game's hips (place and turn), so the body walks where the game walks it. Blending between
motions, a second motion on the arms (walking while aiming) and the mirrored walk cycles are the game's when the
rig follows the game's parts; a clip plays as it is (no blending in or out yet).

## The game-ready template

`hotd --export-all <folder>` writes `rigs\people_skeleton.gltf` and `rigs\zombies_skeleton.gltf`: the game's two
skeletons in their rest pose with the standard names (each bone marked by a tiny triangle so Blender makes an
armature). Import one in Blender, fit your character to it (scale it, pose your mesh to the rest pose or the other way
round), parent the mesh to that armature with automatic weights, delete the marker triangles' mesh and export. The
template is made from your own game files when you export (the motions are the game's): **do not share the
`*_motions.gltf` files**; a rig you skinned to the skeleton is yours to share.

## Playable characters (`[character]`)

A rig can be a **character of its own** instead of replacing one: it gets its own card in Character Select (Arcade,
PC Mode, the chapter select, Survival, Horde, The Typing of the Dead 0, 2P / 4P, online), shown while its mod is On
(no unlock), and is drawn over the seat's body in the cut-scenes, the endings and the other views of the player's body.

```ini
[character]
name = James                    ; the card's name (20 characters at most)
rig = rig/james.glb             ; the rigged file (inside the mod's folder; it then replaces no one by its name)
group = human                   ; human or creature (the card's body)
category = player               ; optional: player, human, creature or boss: its type in Character Select's tab and the
                                ; Gallery (Players, Human NPCs, Creatures, Bosses)
chapter = 1, 2, intro, ending   ; optional: the chapters it appears in (1-9, intro / recap / prologue, ending, training)
base = seat                     ; the rules it plays by: seat (Rogan / G, the seat's own), rogan, g, sophie, researcher
franchise = HOTD2               ; Character Select's tab: HOTD1, HOTD2 or none (the Mods tab; the default). series = works too
order = 3                       ; optional: 1-999: its place at the head of the HOTD2 tab: the numbered ones first, by number
gallery_gun = off               ; optional: the gun it holds in play (a `gun` node, or a model hung on its hand) is not shown in the Gallery
card_roll = 0                   ; optional: the head turned that many degrees more on its Character Select card (also card_pitch,
                                ; card_yaw; -90 to 90): for a rig whose head the card does not level by itself. Play is unchanged
hurt_sound = ow1.wav, ow2.ogg   ; its hurt cries, taken in turn (in the mod's sounds\ folder; .wav or .ogg)
death_sound = down.wav          ; its big cry (knocked down / thrown); default: the hurt ones
fall_sound = scream.wav         ; its scream when the Hangedman throws it down or knocks it flying; default: by voice, else a hurt one
voice = rogan                   ; optional: with no hurt_sound / death_sound, Rogan's (rogan) or G's (g) own cries, a civilian's (man, woman), the Magician's (magician), Dr. Curien's (curien), a zombie's (creature, large creature), none (silent); seat: the seat's
category = human                ; optional: its group in the HOTD1 format: player, human, creature or boss (default: by group)
chapter = 2, 3, intro           ; optional: where it appears in its own game: chapter numbers 1-9, intro, recap, ending,
                                ; training (first appearance first); the front end can list a franchise's characters by them
typewriter = 1.1, 1.6, 1.5, 0, 18   ; TotD0's typewriter on its back: scale, x (up the spine), y (out of the back), z, tilt
scale = 1                       ; any [rig] key works here too: scale, rotation, joint.<bone>, roll.<bone>, fold,
                                ; damage.<role>, stump.<role> (not replaces)
```

- **It plays as its base.** Hit points, damage, reload, hit size and the game's own body (hit areas, motions) are the
  base character's; only the drawing and the cries change. Scores and replays are the base character's.
- **Cries.** Without `hurt_sound` / `death_sound` (or when a file is missing) the seat's own cries play. The cut-scenes'
  spoken lines stay the original ones.
- **Online.** Nothing of the character is sent: the other players see and hear the seat's base character (Rogan / G or
  its `base`), with or without the mod. Your own screen shows your rig.
- **Its card** shows the rig itself (posed on its base body's portrait frame, as the Gallery makes the cards' pictures), its
  head (the points its head bone holds) at the same size and place on every card. **Not yet:** players 3 and 4 in the 4P
  cut-scenes are drawn as copies of players 1 / 2's bodies and show the base character.
- **Its tab.** Character Select shows its characters in tabs: **HOTD1** (the game's own roster and the mod
  characters with `franchise = HOTD1`), **HOTD2** (`franchise = HOTD2`), **Mods** (the other mod characters) and
  **Custom** (your Character Creator characters). A tab with no characters is not shown.
- **The HOTD2 tab's order.** The characters with an `order =` line first, by its number. Then, as the HOTD1 tab's grid,
  without headings, by type: Players, Human NPCs,
  Creatures, Bosses (`category = player / human / creature / boss`), then by its first numbered `chapter` (else the
  prologue, the ending, training; none last). A character that names no type takes its rig file's family: `player*` Players, `boss*` / `b6boss*`
  Bosses, else its group (creature: Creatures, human: Human NPCs).
- **Never** a child: rigs of children are not allowed as characters (or replacements) in mods made for ReWrithe.


## Bosses and creatures: node by node

A family whose skeleton is not a human body (the Hangedman, the Hermit, the Chariot, the creatures) is matched **node by
node**: each rig bone to one node of the game's own skeleton, by the **number its name starts with** (`07_node`,
`12_R_foot`: the game's node 7, 12), else by the bones' order when the rig has as many bones as the game's skeleton
has nodes; `node.<bone> = <n>` in `[rig]` fixes one. The rig's rest must be the game skeleton's own rest (every joint
angle 0, as the HOTD2 converter's `_hod1` files are); each frame every matched bone goes where its node is drawn,
turned as it is, and a bone without a node follows its parent. mods.log says `node by node, N of M bones on the game's
K nodes`. A family that has the human body's roles (hips, chest, head, arms, legs: the Magician) is matched by role as
before.

Tested: the HOTD2 Hangedman (`boss2_hod1`, 19 of 19 nodes), Hermit (`boss3_hod1`, 28 of 28) and Magician (`boss4_hod1`, by role) in Boss Mode follow
every motion. **Not yet:** the Chariot (no HOTD2 counterpart), the frogs, bats and rats (HOTD1 draws them as props / loose models, not
bodies), the dogs (no HOTD2 dog). Big Head works node by node too (the part drawn larger scales its bone); wounds / stumps are role-only (node-by-node bodies keep the whole rig).
## Wounds and shot-off parts

The game swaps a body part's model when it is hit (a wounded chest, a torn face) and removes a part it shoots off
(a head is thrown as a falling piece). A rig can bring its **own** versions:

- **Wounded:** a mesh node named `damage_<role>` (`damage_head`, `damage_chest`, `damage_upperarm_r` ...). While the
  game draws that part with a wound, the rig's own mesh of that part (the triangles its bone and the bones following
  it hold most) is hidden and the damage mesh is drawn instead.
- **Shot off:** a mesh node named `stump_<role>` (`stump_head`, `stump_forearm_l` ...). While the part is gone its
  mesh and everything below it (a shot-off forearm takes the hand) is hidden and the stump is drawn. A severed head
  the game throws is drawn as the rig's own head, where the game's piece flies; the body's corners next to the cut
  leave the cut bones, so nothing stretches between the body and the piece.
- Any other node name works with a `mod.ini` line: `damage.head = Head_Wounded`, `stump.forearm_l = ArmStump`.

Nothing of a wound may hang in the air: when the rig is loaded the game looks which pieces touch the body
(`src/assets/rig_loose.cpp`). A stump piece that touches nothing of its part as it is drawn, or a wound with nothing
under it, is left out; a blown-open chest waits until the arms it carried and the head are gone too.
`HOTD_RIG_LOOSE=1` switches this off, to compare.

Make each variant a separate mesh object in Blender, parented to its bone (Bone parenting: it follows that bone
rigidly) or skinned to the armature like the body. Weight a stump to the bone it stays on (the neck stump to the chest
or neck, not the head: a stump on the head bone flies away with the thrown head). Only the game's moments show them.

**Damage stages** (optional). The game damages a part in steps (a chest up to four times). Further meshes show them:

- `damage2_<role>`, `damage3_<role>`: the second and third step. A step without its own mesh shows the highest one below it.
- A chest's third mesh is what is left of it blown apart: it shows only once the head is off.
- `damageshort_<role>`: the part torn short (the game's model of the step is at most 0.815 of the part's length): a
  forearm cut off above the wrist. The stump of the part beyond it is then left out.
- `empty_<role>`: the game's other model of a part that is no damage step (a weapon hand after the weapon is thrown).

A falling piece the game throws shows the wound it had. A rig with only `damage_<role>` shows it for every step.

A rig **without** any variant draws its body whole while wounded and falls back to the character's own parts while a
part is shot off (as before), so a rig never shows half a body by accident.

## Held gun

A player character's rig may hold its own gun (HOTD2's players have it in the right hand model). Make the gun a
separate mesh object named `gun`, parented to the hand bone or skinned to it like the body. While the game draws its
empty hand there (HOTD1's `kenter00a`, model `36b`), the gun is hidden and the rest of the rig stays: Rogan and G
driving the opening's car, and the moment Rogan uses his empty hand. With the game's other hands (its gun hands) the
gun is drawn. The hand bone is the one most of the gun's triangles follow; mods.log names it (`gun: 81 triangles held
on hand_r`).

## Cloth between the parts (a `belt` node)

A body made of rigid parts (each part's corners on one bone) opens between them when it bends: at the waist, under a
jacket's hem, in a skirt. Put the cloth that joins them in a separate mesh object named `belt`, skinned like the body,
each of its corners wholly on the bone whose part it touches: its two edges then stay on the two parts in every pose.
The game keeps a `belt` drawn when it swaps a part for its wounded look or shoots it off.

## Heads, necks and the waist

- **The head's turn.** The game turns heads at run time (the zombies look at you, up to 45 degrees each way), on top of
  its motions. Your rig's rest head (looking straight ahead) stands for the game head's usual turn on the chest (the
  mean over every frame of every motion of the family), and the same for the chest on the hips and the hands and
  feet on their limbs; the other bones by the standing reference frame. Dr. Curien (`curien`) takes the mean over his
  own motions alone: his head model is built turned and his motions hold it 97 degrees from the family's usual turn.
  (`HOTD_RIG_STAND_REF=1`: the standing frame for all, for comparison.)
- **Rigid skins.** A rig whose corners each sit on one bone (game rips) may carry its neck in the head's mesh. That
  neck band is blended toward the chest (all the chest's at its lowest corner, all the head's at the band's top), so a
  turned head does not pull its neck out of the collar. Only a true neck is blended: the head mesh's lowest tenth must
  lie all round the line from the head bone toward the chest, be narrower than the head and go down into the chest's
  mesh (the collar); the band then runs up to the lowest corner wider than the neck (the jaw line, the chin), at most a
  fifth of the head's height, and never takes the face (the corners well in front of the neck). A head whose lowest
  part is its jaw, its chin or a helmet's rim (the HOTD2 heads: their neck is in the chest's mesh) stays rigid, so the
  face never moves against the head. The waist is never blended (your file's own weights there). mods.log says how
  many corners were blended (`... corners of the head's neck band blended`) or that the head was left rigid. Corners
  your file already spreads over several bones are left as they are. (`HOTD_RIG_NO_SMOOTH=1`: off.)
- **The chest beside the hips.** A chest hung from the root (a sibling of the hips, as in the game's own skeletons and
  many rips) moves with its own part, placed from the hips along the game's own hips-to-chest way.

## Materials: see-through and glowing parts

A rig's materials follow glTF's `alphaMode` like any model mod: `BLEND` (hair cards, eyelashes, glass: the solid texels
drawn with the body, the soft edge blended over what is behind) and `MASK` with its `alphaCutoff`. A material whose
`extras` say `"blend": "add"` (also the HOTD2 converter's `"hotd2_blend": "add"`) is drawn **added** onto what is
behind it, each texel by its alpha (visor glows, lights); in Blender: Material Properties > Custom Properties, a
property `blend` with the text `add`. Only textured materials (a picture) take these; a plain color draws solid.

## Checking a rig: `--rig-audit`

`hotd --rig-audit <rig.glb> <type> <regions folder>` poses the rig by every frame of every motion of the type's family
(no window, nothing drawn) and prints: per role the worst angle between the rig's bone and the game part (a limb
pointing elsewhere: twisted or matched wrong), per bone the worst skin stretch (an edge's length against the bind),
the share of triangle-frames stretched over 1.5 x, the reference frame against the family's mean, and how far each
bone is turned from its rest to meet its part. `HOTD_RIG_TRACE=1` in a game run logs per body and frame the drawn
parts' turns against their motion's (the run-time head turn shows there).

`hotd --rig-audit-mods <folder of mods> <regions folder> <out prefix>` does the same for every `[rig]` and
`[character]` rig of the mods in the folder (a pack's `models\`), each with its own mod.ini options, on every type it
replaces (characters: Rogan's body), adding the run-time look-at (the standing frame with the head turned 45 degrees
each way and nodded 25 degrees). It writes `<out prefix>bodies.tsv` (one row a rig and type) and `<out prefix>motions.tsv`
(one row a rig, type and motion) with the worst triangle stretch, the **jaw drift** (the face's corners away from where
the rigid head carries them, in head heights) and **HOTD1's own stretch** in the same frames (its parts are rigid
models: only a part's drawn scale stretches them), and how far the rig's head sits turned on its chest on average over
the type's own motions. A row fails when its stretch is over 1.5 x and over HOTD1's, its jaw drifts more than 5 % of the
head's height or its head sits turned more than 15 degrees; the exit code is 2 when any fails.

## Limits and fallbacks

Each of these draws that body with its **own parts** for as long as it lasts, and says so once in mods.log:

- **A part not drawn** (a severed head or arm, a part the game hides) on a rig without wound / stump meshes (above):
  the whole body falls back while the part is gone.
- **More than 16 bodies** of one rig on the screen: the 17th and later keep their own parts.

The **Ragdoll mod** works on rigged bodies (the rig follows the ragdoll's parts) and so does the **Big Head mod** (a
part drawn larger than the hips scales its bone and the ones below it, about the bone).

A file that cannot be used (no skin, more than 256 joints, no hips found, not glTF) is refused when the chapter loads:
the characters keep their own parts and mods.log says why.

Also not followed (the rig is drawn without them): the held
props drawn by a body's parts (Samson's saw, a researcher's gun), the parts' blood colors and Rainbow Blood, the
Character Creator's colors. The rig casts its own shadow: drawn once more in black, laid on the floor by the game's shadow projection, in
place of the body's per-part shadows, and only when the game draws those (user 2026-12-29). The head's run-time turn (looking at the
player) is part of the head's drawn turn, so the rig's head turns with it.

## Troubleshooting

| Log line | What it means | What to do |
|---|---|---|
| `no skin (joints and weights)` | the file has a mesh but no armature skin | export with the Armature modifier on the mesh, Skinning on |
| `no hips found` | neither a hips name nor the legs-down shape | name the hips bone `hips`, or `joint.<bone> = hips` |
| `N joints (256 at most)` | too many bones | remove control / helper bones (Rigify: "Deformation Bones Only") |
| `replaces <name>: not a character name` | a typo in `replaces =` | use a name from the table |
| `no character named: it replaces Rogan` | the file's name in `rig\` is not a character | rename the file, or `replaces =` |
| `a part of type N is not drawn (a severed limb?)` | the body lost a part | expected: the body falls back while it is gone |
| `its toes pointed backward: turned` | the rig was made facing away | nothing (or `rotation = 0, 180, 0`) |
| `anim.<m>: not a game motion` / `the file has no clip of that name` | a wrong motion or clip name | `rigs_clips.tsv` lists the motions; Blender's Action names are the clips |
| a limb bends the wrong way, the arms twist | a bone matched to the wrong role | read the matching lines, fix them with `joint.<bone> = <role>` |
| the character floats or sinks | the legs were not found or `scale =` is off | check `thigh` / `shin` / `foot` in the log; `scale = 1` |

## mod.ini reference

`[rig]` (one section a rig; also `[rig <anything>]`):

| Key | Value |
|---|---|
| `file` | the .glb / .gltf, inside the mod's folder |
| `replaces` | names from "What a rig replaces", commas between (default: the file's name, else Rogan) |
| `scale` | x the automatic size (default 1) |
| `rotation` | degrees about x, y, z (default 0, 0, 0; after the automatic facing) |
| `joint.<bone>` | a role (`hips` ... `coat_r`, or a scheme's name such as `LeftUpLeg`), or `none` |
| `anim.<game motion>` | a clip (animation) name of the file |
| `roll.<bone>` | degrees: the bone turned about its own rest way before it is laid on its part (an arm whose elbow folds the wrong way) |
| `fold` | `on`: a limb bent in the rig's rest (15 degrees or more, and the game's too) is rolled so it bends in the game limb's plane (default off) |
| `keep` | roles, commas between: the game's own models of these parts stay drawn with the rig (a weapon the game models into the creature's hand: `keep = hand_r`; of the Burner's hand only the blowtorch is drawn, without his fist) |
| `joint_blend` | `off`: the file's own weights at the neck and the waist (no blend toward the chest / hips; default on). For a rig whose head the game puts away from the chest's top, where the blended neck tears off (the recap Rogan / G) |
| `attach.<bone>` | an unskinned .glb / .gltf hung on that bone (by name, or the number its name starts with), in the bone's own space: moves with it rigidly (loose wings, props). Several on one bone are fine |
| `attach_frames.<bone>` | `2` to `240`: that bone's `attach.<bone>` file is a loop (a name with `%02d` or `%d`: `worms_%02d.glb` = `worms_00.glb`, `worms_01.glb` ...), one drawn per game frame: the game's frame counter mod the count, the same on every machine (online, replays). A missing frame is left out with a PROBLEM line in mods.log. For a model pack's parts the same is `frames` / `overlay` (modding/models.md "Animated parts") |
| `damage.<role>` | the mesh node shown while that part is wounded (default: a node named `damage_<role>`) |
| `stump.<role>` | the mesh node shown while that part is shot off (default: a node named `stump_<role>`) |

Files in the mod's `rig\` folder need no section: `rig\<name>.glb` replaces `<name>`.

## What we tested

The unit tests (`hotd_unit rig`) build a procedural mannequin (boxes, no art) with the bone names of each scheme above
and with numbered names (`Bone_00` ... in no order, as a ripped rig), in T pose and A pose, facing either way, and check
every role, the retarget (T pose and A pose rest the same way on the game's skeleton; a turned game part turns its bone),
a clip, the refusals and `mod.ini`. The game runs with the mannequin in place of Rogan and of the Chapter 1 zombies
(private proof notes). Rigs converted from another game (sixteen-bone characters and zombies, bones named `03_R_upperarm` ...) matched every role by name with no `mod.ini` lines. Rigs made by others in Blender (Mixamo, Rigify ...) have only been tried as the mannequin with their names: tell us what fails.

## The Gallery's HOTD2 section

The Gallery's HOTD1 side stays HOTD1's: the pictures and models of an On HOTD2 mod (or pack) are not used there (other mods'
are). The Character Creator's preview and the game itself draw them as before.

A mod that says `franchise = HOTD2` (in `[mod]` for the whole mod, or in a `[character]` for that character; `series =` works too)
adds a HOTD2 section to the Gallery: the page's column switches between HOTD1 and HOTD2 (the `HOTD2 >` row, key **Y**), and
the HOTD2 section has Players, Humans, Creatures, Bosses and Items ([item](modding/models.md)) like HOTD1's. Nothing shows when no On mod says HOTD2.

- A `[character]` is drawn on HOTD1's own skeleton with its motions (Rogan's for `group = human`, a zombie's for
  `group = creature`), so the Gallery's rotate, zoom, light, motion and background keys all work. It lists under the same type
  Character Select's HOTD2 tab gives it (Players, Humans, Creatures, Bosses; see "The HOTD2 tab's order"), by `chapter` inside
  each, and its `chapter` list is its "Appears" line ("Chapters 1, 2, 3, Prologue, Ending").
- The section's **Cut-scenes** page lists the On HOTD2 scene mods (a pack's scene, such as the HOTD1 Recap) instead of the
  game's own scenes; Play shows the chosen one full screen (any key, click or button: back).
- The **Jukebox** has a **HOTD2** list when an On HOTD2 mod (or another member of its pack) has songs in its `music\` folder.
- A `[rig]` of such a mod (the bosses, the zombies, the researchers) is listed on the HOTD1 body it replaces: a researcher under
  Humans, a zombie under Creatures, a boss under Bosses. A rig that is also a `[character]`'s file is listed once, as the rig, with the
  character's name.
- **Its own animations.** When the entry's rig file has animation clips (glTF animations, e.g. the HOTD2 pack's
  `<file>_<index>_m<id>` motions), the Gallery plays them on the rig's own skeleton, with nothing retargeted. The
  **Animations** row (key **8**; on the Classic page it is the `Animations:` text right of the motion line) switches between
  `HOTD2 (own)` and `HOTD1`. `HOTD2 (own)` is the default whenever there are clips.
  - **HOTD2 (own):** the Motion row lists the file's clips by name, in the file's order (an unnamed one shows as `Clip <n>`),
    and **M** / **Shift+M** step through them. Play loops the clip at its own rate. The clip plays in place: the hips' travel
    over the ground is taken out, their rise and fall kept. The rig is laid on the body as the HOTD1 fit lays its rest pose,
    at the same size, and skinned with the same smooth normals as the game's rig path. Each clip is turned to start facing
    the front (the HOTD2 clips start turned round). Panels held by the hips alone below the thighs' tops (a skirt, a coat's
    tails: rigid on the hips in the HOTD2 models) are blended toward the thighs, more the lower they hang, so a bent leg takes
    the panel with it instead of passing through it (`rig::legFollowCorners`; own clips only). The entry's text then reads
    "A HOTD2 model from a mod, with its own animations."
  - **HOTD1:** HOTD1's motions retargeted onto the rig, exactly as for a rig without clips (and as in play).

  A rig without clips has no Animations row. The Select cards' pictures always pose on HOTD1's motions. The setting lasts for
  the session. Clip sampling is shared by the scene player, the rig swaps' own clips and the Gallery (`src/assets/clip_pose.h`).
  Testing: `HOTD_GALLERY_ANIM=0|1` sets the mode and `HOTD_GALLERY_CLIPTIME=<seconds>` the clip's time, for a
  `HOTD_GALLERY_SHOT` picture.

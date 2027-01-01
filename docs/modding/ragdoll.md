# The Ragdoll mod (built in)

[Modding Guide](../modding.md) > Built-in mods > Ragdoll

**What it is.** A mod whose code is in the game (a "gameplay" mod): you switch it on and set it in Options > Mods; its folder `mods\gameplay\ragdoll\mod.ini` only supplies its texts and settings. The other built-in mods: [Rainbow Blood](rainbow-blood.md), [Big Head](big-head.md), [Hermit Fly Head](hermit-head.md).

Like the HOTD Remake: when a creature dies, its body falls as a **ragdoll** instead of playing its death motion, and you
can keep shooting the body to push it along the floor until it comes to rest. Off by default:
Options > Mods > **Ragdoll: On**.

### What it does, step by step

1. **A death.** When any creature starts dying, its drawn body becomes a ragdoll built from its own body parts:
   - the zombies (plain, axe, kit / drum, iron-ball, chainsaw, the ones that drop or jump down, `Zombie_Dead`'s
     second death style), the dogs (Kenfis, 20 parts), Ebitan (ceiling / sliding, 10 parts), the frogs (Bouere),
     the agile ones (kind 70: the monkeys, kage, Rubin, Drake, Moody, kageta), Taran, the small 11-part creatures
     (types 41-43), the axe zombie of the researcher scenes;
   - creatures the game draws without a body, from their own models: the **Murrers** (16-18 models, each one a
     part hanging off the nearest one drawn before it), the **bats** (also the Hangedman's swarm when it falls),
     rats, the slugs, the insects, the falling frogs (props) and the **severed heads** the game throws: small ones (up
     to 3 models) are one rigid body that tumbles.
   The bosses keep their own deaths; the players, Sophie and the researchers / hostages are never ragdolls.
   A creature that dies in the air, on a wall or a ceiling (bats, Moody, Ebitan, Taran) lands where the game's own
   falling body lands (the lowest the game draws it), or on the room's floor if the game removes it in mid-fall.
2. **The body.** Each body part (about 17: hips, chest, head, upper and lower arms and legs, hands, feet) becomes four
   small points: its joint and three points along its own axes. The four keep their distances (the part stays rigid).
   A part's joint keeps its place on its parent part (a ball joint), and a limb cannot fold back onto its parent
   further than a 50 degree bend (a simple angle limit).
3. **Moving.** Each frame every point keeps its speed (Verlet integration), falls by the arcade's own gravity, then
   the distances are put right 12 times over (position-based dynamics). It starts with the speed of the death motion
   at that moment, so a zombie shot while lunging falls forward.
4. **The floor.** The floor is the world's floor, step or slope under each point (with a window; else the
   creature's own height, where the game keeps it; never more than 8 units below that). A point on the floor stops
   falling and loses a little of its sliding speed each frame (the **Friction** setting); a slow one stops (no
   creeping), and while most of the body lies, its other points slow down with it.
   **Walls:** the scene's standing surfaces (walls, pillars, railings, kerbs: the world's triangles that are more
   upright than about 37 degrees, of the place the game draws now) stop the body's points a little off them; the
   speed into the wall stops, along it is kept, so a body pushed against a wall slides along it instead of into it
   (with a window: the view keeps them; the headless runs have none). `HOTD_RAGDOLL_NO_WALLS=1`: as before (testing).
   **Moving props:** the door-sized models the game draws outside any creature (doors, gates, the opening's car ...)
   are walls and ground too, where they are drawn each frame (an opening door pushes a body along). The walls are
   built at every chapter's load whether the mod is on or not, so switching it on mid-game works at once.
   **Other bodies:** each bone (a part's joint to its parent's) is a capsule as thick as the body's size gives; two
   dead bodies that meet are pushed apart (half each, at most 0.4 units a frame; a resting body stays put and the
   other one lies on it), so bodies pile up instead of sinking into each other.
5. **Shots.** Each shot is a line from your eye through the crosshair. The nearest dead body's bone on that line is
   pushed along the shot: the whole body a little, the bone hit more, and a little upward so it slides instead of
   digging in. Keep shooting and it keeps sliding.
6. **Resting.** A body that has (nearly) stopped moving for half a second rests (no creeping, no jitter) until a
   shot wakes it.
7. **Going.** The game removes a dead body after its death motion and 40 frames of blinking. The ragdoll draws the
   body all the time (no blinking) and stays for **Bodies Stay** after that, then fades out over half a second.
8. **Drawing.** Each part's place is rebuilt from its four points, and every model the game drew for that part (and its
   shadow, and the arcade's generated belly skins) is drawn there instead.

**Visual only.** The ragdoll runs after the game's frame and changes only what is drawn. The dead creature's own logic
goes on exactly as before (its death motion, blood, score, the hit test), so the scores, the high scores, the game's
checks and online co-op are the same with the mod on or off. A body you push is not "really" there for the game: a
shot at it does to the game exactly what it did without the mod.

### Its settings

| Setting | Choices | What it does |
|---|---|---|
| Friction | Rough, Normal, Smooth | How quickly a pushed body stops sliding (Rough: soon, Smooth: further) |
| Bodies Stay | Arcade, 4 s, 8 s, 15 s, 30 s | How long a body stays after the game would remove it (Arcade: gone with the game's own) |
| Gravity | Low, Normal, Heavy | How fast bodies fall (Normal: the arcade's own) |
| Dismemberment | On, Off | On: as the arcade (heads / limbs come off). Off: the pieces the game throws are not drawn and the severed parts stay on the body (dead or alive), so the whole ragdoll shows. A mod setting: only what is drawn changes (the game still counts the hit as before) |

Since 10-28 (ragrevert, the user's choice) the mod is v2 again (the 10-27 night's version): the v3 tuning, the round /
soft shadows, the cut-scene freeze / fade, the researcher ragdolls, the joint limits / self-collision and the
ragdolls' own per-pixel depth are gone. Only the Dismemberment setting stayed. A mod folder from an older version
(its mod.ini without Dismemberment) gets the built-in's newer settings.

The mod's texts and settings come from `mods\gameplay\ragdoll\mod.ini` (an update puts the shipped file back: to keep changes, copy the mod folder under another name in `mods\gameplay\`); you may reword them, change the defaults or leave
choices out. Without that folder the game uses the same built-in values.
## Tutorial: switch it on and set it up

1. **Switch it on**: Options > Mods > **Ragdoll: On**. (It is off by default; a new copy of the game lists it with the other
   built-in mods.) Command line: `--mod ragdoll` (only this mod for this run).
2. **Set it**: open its page (**Open**): Friction, Bodies Stay, Gravity, Dismemberment. From the command line:
   `--mod-set ragdoll.friction=Rough` (the setting keys are `friction`, `stay`, `gravity`, `gore`; the values are the
   choices above, written as on the page).
3. **Play Chapter 1**: shoot a zombie; it falls as a ragdoll instead of its death motion, and further shots push the body along
   the floor.
4. **Read `mods.log`**: `[Ragdoll]  ON`, `kind: ragdoll  (category: gameplay)`, `changes:  the game's own code mod "ragdoll"
   (its settings are on its page)`.
5. **Change its texts or defaults**: copy `mods\gameplay\ragdoll\` to `mods\gameplay\my-ragdoll\` (an update puts the shipped
   folder back) and edit that `mod.ini`: reword the labels, change a default (`gravity = Gravity | Heavy | Low, Normal, Heavy | ...`)
   or drop a choice.

## Limits

- The Ragdoll mod: every creature that dies except the bosses (the Chariot, the Hangedman, the Hermit, the Magician)
  and the gold frog (it leaps away, it does not die); the loose creatures (bats, Murrers ...) have no joints from the
  game, so their parts are joined to the nearest model (a Murrer can look a little stiff); bodies do not push living creatures (or the players' partners); a prop
  counts when it is door-sized (10+ units high, 6+ wide); the floor is
  the drawn world's (a body sliding off a ledge drops at most 8 units; without a window: flat at the creature's
  height).

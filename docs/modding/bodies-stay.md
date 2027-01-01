# Bodies Stay

Options > Video > Effects > **Bodies Stay** (off by default; `--mod bodies-stay`): dead creatures stay where they fell
instead of blinking out. Visual only: hits, scores, replays and online games are the same with or without it.

| Setting | Choices | What it does |
|---|---|---|
| How Long (`time`) | 30 s, 1 min, **Until You Leave** | How long a body stays |

The bodies go when:

- their place is unloaded (another texture area or chapter): at once;
- a cut-scene begins or a Survival round is done: they fade out over half a second;
- more than 30 lie there: the oldest fade out first;
- their time is up (30 s, 1 min).

A body still falling, or sinking into water, when the game takes it away goes with the game's own. Bosses and people are
left alone. Small creatures without a body of their own (bats, rats, slugs) stay only with Ragdoll.

With **Ragdoll** on, the ragdolls stay by this rule and Ragdoll's own Bodies Stay setting waits. With **HOTD2 Effects** on,
the bodies lie in their blood pools and begin to sink and dissolve only when this rule lets them go.

Code: `src/game/bodies_stay.h` (`StayRule` is the rule the three share). Testing: `HOTD_BODIES_TRACE=1` prints how many are
kept every 60 frames.

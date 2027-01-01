# Playing in VR (Experimental)

PC VR headsets and the standalone Quest build. Back to the [front page](../../README.md).

## How to play in VR

**Experimental.** The game can be played in a **VR headset connected to your PC**: you stand inside the game's world (look around,
behind you too), the right controller is your gun, with the game's own gun hand and crosshair. The game still moves
you along its track as in the arcade; you only look and shoot. It has not been tried with every headset;
if it does not start, `settings\hotd.log` says why, and the game plays on the monitor as usual. Details: docs/vr.md.
**VR is single player only**: no Online Co-op and no 2 / 4 players (Co-op is greyed, "Not available in VR").

**What you need**: a PC VR headset (or a Meta Quest connected to the PC), and the headset's PC app, which is also
the "OpenXR runtime" the game talks to. Only one of these needs to be set up:

- **Meta Quest 3 / 3S / 2 / Pro** (Link or Air Link):
  1. Install the **Meta Horizon Link** app on the PC (from meta.com; it was called Meta Quest Link and the Oculus app
     before) and sign in.
  2. In the app: **Settings > General > OpenXR Runtime: "Set Meta Horizon Link as active"** (one time).
  3. Connect the headset: a **USB-C cable** that carries data (Link), or **Air Link** over Wi-Fi (the PC on a
     cable to the router, the headset on 5 GHz Wi-Fi). In the headset: **Quick Settings > Link > Launch**. You
     now see the Link home (a grey room with a menu bar).
- **Meta Quest through SteamVR** (Meta's free **Steam Link** app on the headset): install Steam and SteamVR on the
  PC, Steam Link from the headset's Store, start it in the headset and pick your PC; then SteamVR is the runtime
  (below). Step by step, and switching between Meta and SteamVR: docs/vr.md "SteamVR".
- **Valve Index, HTC Vive, Pico, Windows Mixed Reality and other SteamVR headsets**:
  1. Install **Steam** and **SteamVR** (Steam's Library > Tools), connect the headset, start SteamVR (its small window
     shows the headset and the controllers green).
  2. In SteamVR: **Settings > OpenXR: "Set SteamVR as OpenXR runtime"** (one time; shown when another app is the active one).
  (A Quest can use SteamVR too, through Steam Link, Quest Link or Virtual Desktop.)

**Is it set up right?** Run **VR Check.bat** in the portable folder (or `bin\hotd.exe --vr-check`): it lists the active
runtime, the headset it sees, its picture formats and controller profiles, and ends with `RESULT: OK` or what is
missing. The same lines go to `settings\hotd.log`: send that file with a VR problem report.

**Start the game in VR**:

1. Start **"The House of the Dead ReWrithe VR.exe"** (the setup makes it beside "The House of the Dead ReWrithe.exe",
   with the same icon), or the **"(VR)" shortcut** (tick **Create a VR shortcut** in the setup's Options), or
   **Play in VR.bat** in the portable folder, or from a terminal: `hotd --vr openxr`. VR always uses the OpenGL
   renderer, whatever Options > Video > Renderer says.
2. Put the headset on: the attract plays, pull the trigger (or press A / X) for the **main menu**, shown on a big
   screen in the headset. Point with the right controller (a red ray) and pull the trigger to choose (A = Enter,
   B = back); pick Arcade to play. The window shows what the left eye sees. (`menu_panel = off` in
   `data\vr\vr.ini` keeps the menus on the monitor instead, for the mouse.)

**Standalone on a Meta Quest (no PC while you play)**: an Android build (an APK) that you install on the headset
yourself (sideloading; Developer Mode, free). First-timer steps, copying your game files to the headset and where its
log is: docs/quest.md. It is still very buggy: a headset connected to a PC works better.

**Controls** (Meta Quest Touch; other controllers: docs/vr.md "Controls"):

| | |
|---|---|
| shoot | right trigger |
| reload | grip, A or B; or point the gun at the floor; or shoot off the screen, as with a light gun |
| Start / join / continue | X |
| pause | Y or the left menu button (shown for a few seconds as you start; in the pause point the gun at an item and pull the trigger) |
| recentre (after you move your chair) | hold a thumbstick down for 1 second |

**Comfort**: play seated. The settings are in `data\vr\vr.ini` (read at each start): `cutscenes = cinema` shows the
cut-scenes on a big screen in front of you (the camera's fast cuts do not move you; the default `world` plays them
around you), `follow = level` keeps the horizon level when the game's camera looks up or down, `vignette = on` darkens the
edges on fast turns (off by default), `dual_pistols = on` gives you a gun in each hand; a shake of the gun or a sharp flick of its nose upward (the
Wii light-gun reload) reloads too (`shake_reload` / `flick_reload`, both on by default). In VR, Options > Gameplay
also has **Dual Pistols (VR)**, **Laser (VR)** and **Crosshair (VR)** (off: no laser / no crosshair, the aim still
works), saved for the next time.
If the gun sits wrong in your hand: `gun_offset` / `gun_rotate`. Taking the headset off and on again is fine (the
picture comes back; the game does not pause by itself: press Y or the menu button); quitting
from the headset's menu goes back to the flat game on the monitor.

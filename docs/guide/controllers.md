# Mouse, keyboard, controllers and light guns

Default keys, rebinding, gamepads, gyro, light guns and Wii Remotes. Back to the [front page](../../README.md).

## Keys

Controls: mouse = light gun (left trigger, right reload; a shot off screen also reloads); player 2 = a second mouse or the
keyboard (arrows, Space, Enter); keys 1 / 2 = start / join; Esc / P pause (as the PC game:
Continue / Exit, Exit = back to the menu); **Pause / Break freezes the game and lets it go on again with no menu** (Options -> Gameplay -> Freeze Key: Off / Pause / Break / Scroll Lock / F2 / F6, `freezekey=` in launcher.ini; offline; Esc / P let it go too); F11 / Alt+Enter fullscreen (the game starts in borderless fullscreen; Options -> Video "Display Mode": Windowed / Borderless (the desktop's resolution) / Fullscreen (exclusive), applied at once, `displaymode=` in launcher.ini, `--windowed`; it opens the way you left it; Options -> Video "Resolution": the window's size, or in Fullscreen the display mode (Auto = the desktop's; a 10-second "Keep this resolution?"); `resolution_fullscreen=` / `resolution_window=` in launcher.ini); F12 screenshot; F8 Photo Mode (below). Gamepads and light guns: below.

**Rebinding keys and buttons:** Options -> Controls -> **Keys & Buttons**. Pick the player (1-4) on the top row. Page 1
is the keyboard (Aim Up / Down / Left / Right, Fire, Reload, Start, Pause; two keys each), page 2 the gamepad (Fire,
Reload, Start, Pause, Recentre, Gyro Hold, Precise Aim; any number of buttons, back paddles and the d-pad too). Click a
row (or move the hand there with the keys / pad and press Enter / Cross / A), then press the key or button: a new one is
added, one the row already has is taken off. Esc, a click or 5 seconds cancels. A key or button used for two things
shows "!" and the Status row names the other use. **Reset Keys** / **Reset Pad** / **Reset Everyone** go back to the
defaults (a pad's default is "Auto": the buttons of its control style). Esc always pauses and F1 / F3 / F8 / F9 / F11 / F12
cannot be bound. The default keys are the ones listed above (player 1: 1 start, P pause; player 2: arrows, Space /
Right Ctrl fire, Right Shift / Enter reload, 2 start; players 3 / 4: see 4 players). Kept in launcher.ini (`key1.fire=`,
`padbind1.fire=`, only the ones you changed); online co-op uses the same keys and buttons.

## Controllers and light guns

Options -> Controls -> **Player 1 Input** (Mouse / Gamepad / Light Gun) and **Player 2 Input** (Mouse 2 / Keyboard /
Gamepad / Light Gun); launcher.ini `p1input=` / `p2input=` (0 mouse, 1 keyboard, 2 gamepad, 3 light gun); command line
`--p1-input mouse|pad|gun`, `--p2-input mouse|keyboard|pad|gun`. Mixed is fine (player 1 on the mouse, player 2 on a pad;
two pads; a pad and a gun). Player 2's keyboard keys keep working in every case. Every button below can be changed per
player on Options -> Controls -> **Keys & Buttons** (see Controls above).

**Gamepads** (anything SDL3 knows: DualSense, DualShock 4, DualShock 3 with its driver, Xbox One / Series, Switch Pro,
Joy-Con pairs and singles, most others). Each player gets the first pad connected that nobody else has; unplug a pad in
play and the game pauses with a message for that player until a pad is connected again. **Controller: Player 1 / 2**
(Options -> Controls -> Controller: Player N) picks the player's **control style**; every style keeps its own settings (sensitivity, vertical
sensitivity, invert, sticks, dead zone, curve, gyro smoothing / space, shoot button, touchpad). For a gun-like grip,
a Switch controller (a Joy-Con) works better than a big pad held sideways:

| Style | Held | Aim | Notes |
|---|---|---|---|
| Classic Pad | normally | a stick (left, or right: "Sticks: Swapped"); the other stick fine-adjusts | Stick Curve Medium (precise centre, fast edge), 8 % dead zone, full speed from 92 %, Edge Turbo (held at full tilt: up to 1.5x), no smoothing |
| Motion Only | normally | the gyro, like a pointer (turn = left / right, raise = up) | the sticks do not aim |
| Motion + Stick | normally | the gyro; the right stick (or left) fine-adjusts | the default for DualSense / DualShock 4 / Switch pads |
| Touchpad | normally | the touchpad: Pointer (the touch's point is the crosshair's, like a light gun) or Trackpad (relative) | DualSense / DualShock 4 |

Style **Auto**: DualSense / DualShock 4 / Switch pads with a gyro = Motion + Stick, the others = Classic. The touchpad
also adds to the other styles (its own setting there: Off / Pointer / Trackpad; Auto = trackpad on a DualSense /
DualShock 4); its click and a tap = reload or shoot (Touchpad Click). Gyro Space **World** uses the accelerometer's
gravity so that up stays up when the pad is tilted or rolled; **Local** uses the pad's own axes as held when you last
recentred; **Player** (the default) is Gyro Wiki's player space: turning or rolling the wrist turns the crosshair,
raising the front aims up. Each way of aiming has its own speed, nothing shared on top (GitHub #36): **Stick
Sensitivity** (Classic), **Fine Stick Sensitivity** (the fine-aim stick), **Gyro Sensitivity** and **Trackpad
Sensitivity**, 10-500 %, 100 % = the default feel. Gyro Sensitivity is physical: at 100 % a 36 degree turn of the pad
crosses the screen's width. Gyro Smoothing (default Low) smooths only motion slower than 3 / 6 / 10 degrees/s (faster motion
is 1:1, nothing is lost); Gyro Tightening and Gyro Acceleration are off by default. Gyro drift is learnt while the pad
lies still; **Aim Test** (on the Controller page) shows the live gyro rate, stick deflection and crosshair speed and has
**Calibrate Gyro** (hold the pad still 2 s). **Feel Preset**: Precise / Balanced (the defaults) / Fast. **Shake to
Reload** (gyro styles, default Medium): a quick flick of the wrist (a roll or a tilt) or a quick jerk of the pad (up /
down, side to side, forward / back; also with the pad on your lap) reloads, then 0.4 s until the next one; the
crosshair does not move meanwhile; slow aim sweeps, a shaky hand and rumble never count. Low needs a hard shake, High
the lightest flick.

Buttons: R2 (fires at a light press: Trigger Point, default 15 %) / R1 / South (A, Cross) = trigger; L2 / L1 / East /
West = reload; a trigger pulled with the crosshair pushed off the window (gyro) = the off-screen reload, and the
crosshair comes back to the middle. North (Y, Triangle): **hold** = ratchet (the crosshair stays while you turn the pad
back), **tap** = recentre (and calibrate: point at the screen's centre as you hold the pad, tap); right stick click =
recentre; left stick click held = precise aim (35 %). Start = start / join / continue, in play = pause; Back / Share /
Minus = pause. In the pause: d-pad up / down, South or the trigger chooses, Start / East closes. In the menus: d-pad /
stick = arrows, South / Start = Enter, East / Back = Esc, L1 / R1 = the tabs, Left / Right change a value (the volume
and color bars step and stop at their ends); the prompts at the bottom show the buttons of the pad used last (Xbox
A / B / LB, PlayStation's shapes and L1 / R1, Nintendo B / A / L). The Firing Range (Video -> Crosshairs): each pad
player aims and shoots with their pad, d-pad / A / B still work the page; **Tab** lets the keyboard players aim there
with their keys (Tab or Esc gives the keys back to the menu). The cut-scene viewer: South pause, West replay, North
slow, L1 Actors, R1 Clean View, d-pad down subtitles, East back.

Feedback (per player): vibration when hit, when your shot hits an enemy and on a reload (each Off / Light / Medium /
Strong); the light bar in the player's color (P1 red, P2 blue); the DualSense's adaptive right trigger with a gun's
resistance that gives way with a click (Adaptive Trigger Off / Light / Medium / Strong). Command line:
`--p1-style / --p2-style auto|classic|motion|mix|touch`; launcher.ini `pad1.style=`, `pad1.<style>.<setting>=`.

**Light guns.** Guns that show up in Windows as a mouse with absolute positions should work: Sinden (with its own
software running), Ultimarc AimTrak, GunCon 3 through a mouse driver / feeder, a Wii Remote through a Mayflash
DolphinBar in mouse mode, and similar. Wii Remotes also work natively over Bluetooth (their own IR camera, up to four,
rumble; experimental): Options > Controls > **Wii Remotes**, [docs/wiimotes.md](../wiimotes.md); contributed by
zedhqx4 (GitHub PR #85, MIT; protocol / calibration adapted from GitFist/hotd2-re, MIT). The game needs
no vendor software of its own. In the menus a DualSense / DualShock 4 touchpad, or tilting a pad with a gyro while
ZL / L2 / LT is held, moves the bone hand too (Controls > Touchpad Cursor / Gyro Cursor, each with its own Cursor Sensitivity); the prompts
show your pad's own buttons (Controls > Button Icons / Button Style). Set the player's input to
**Light Gun**: the game then reads every mouse through Windows' raw input itself, so two guns (or a gun and a mouse)
each get their own crosshair. Which gun is whose: Options -> Controls -> **Light Guns** (Assign): pick a seat (P1-P4)
and pull the trigger of its gun; the names are shown and saved (`gun1dev=` / `gun1name=`), Clear per seat or Clear All;
guns not assigned go in the order first used. Trigger = shoot, the gun's right button / pump = reload,
middle = start; pointing off the screen and pulling the trigger reloads. **F9** in the game calibrates (Shift+F9 while shooting): each gun shoots
the two targets (top left, bottom right); Esc cancels; kept in launcher.ini (`gun1cal=` / `gun2cal=`; reset on the
Controller page). Options -> Controls -> **Calibrate Light Guns** = the calibration at the start of the next game (no
keyboard needed); every player (1-4) has a Light Gun reset row. **Light Gun Type** sets what the screen does for the gun:
IR / Mouse Mode (Gun4IR, AimTrak, a Wii Remote: nothing), **Sinden** (a white **Gun Border** round the screen, menus
too; Auto / Off / Thin / Medium / Thick), **CRT Gun** (the arcade's **Shot Flash**: the whole screen white for 4 frames
on every pull, as the arcade's gun cycle times it; Auto / Off / On, `--shot-flash`). **Light Gun Feedback: RS3 Reaper** (Windows;
off by default) gives a Retro Shooter RS3 Reaper its recoil on every shot, the slide lock when empty, the ammo LEDs and a rumble
when you are hit, one or two guns, found by themselves (launcher.ini `gunfeedback=` `guncom1=` `guncom2=`); contributed by vdlex0
(GitHub #115, MIT). Close MameHooker / Hook of the Reaper first: a COM port has one owner. Warning: the shot flash flashes
the screen on every shot (photosensitivity). launcher.ini `guntype=` `gunflash=` `gunborder=`. One gun alone also works
as player 1's plain Mouse (the desktop cursor), without the calibration. A
gun that reports relative motion (like an ordinary mouse) is a Mouse / Mouse 2 input instead. (tools\calibrate_gun.ps1
is the old MAME-era tool, disabled; it is not used.) On **Linux** the guns and mice are read through evdev
(`/dev/input`) instead of Windows' raw input: once, `sudo usermod -aG input $USER`, then log out and in
([Light guns and several mice on Linux](install.md#linux-steam-deck-and-macos)). Light guns there: any that the kernel lists
as a mouse with a left button (relative or absolute X / Y); touchpads are left out.

The author has tried a DualSense; players have reported on others. What the automated tests cover and what needs a real
device: [docs/teaser_status/pads.md](../teaser_status/pads.md).

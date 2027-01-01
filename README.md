# Super Mario World 2: Yoshi's Island Recomp

A native recompilation of **Super Mario World 2: Yoshi's Island** (USA), built on
[snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp).

<a href="https://recomplauncher.com/game/smw2recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

Yoshi's Island is Nintendo's 1995 platformer for the Super NES: Yoshi carries
baby Mario across the island to rescue his brother Luigi from Kamek and Baby
Bowser. Its hand-drawn look, with sprites stretched, rotated and morphed on the
cartridge's Super FX 2 chip, made it one of the most distinctive games of the
console.

> **You must legally own a copy of the game.** No ROM data is distributed with
> this project, in the repository or in any release. The recompiled C is
> generated locally from your own copy and is never committed.

## ☕ Keep the ports coming

<p align="center">
  <a href="https://buymeacoffee.com/mpolizel"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-support%20more%20ports-FFDD00?style=for-the-badge&logo=buymeacoffee&logoColor=black" alt="Buy me a coffee"></a>
</p>

**This project is free and always will be.** Every port in this series,
Yoshi's Island included, is built with many hours of AI-assisted reverse engineering,
and that AI time is paid. If you enjoy playing it, a coffee at
**[buymeacoffee.com/mpolizel](https://buymeacoffee.com/mpolizel)** keeps the AI running so **more SNES
games can be ported to native Recomp**. Any amount helps, and thank you!

## Download (ready-to-run Windows build)

Get the latest `yoshisisland-<version>-windows-x64.zip` from the
[Releases page](https://github.com/mpolizel/SMW2Recomp/releases/latest).

The zip is a **setup pack**: it contains the launcher, the recompiler and this
source tree (with the framework patches already applied), but no game data.
On first run:

1. Unzip anywhere and start `SuperMarioWorld2YoshisIslandSNESRecomp.exe`: the
   menu opens.
2. **CHOOSE ROM FILE**: pick your own `Super Mario World 2 - Yoshi's Island (USA).sfc`
   (CRC32 `d138f224`; the file name does not matter, the contents are checked).
3. **BUILD THE GAME**. It downloads the portable build tools (one time per
   machine) and builds the game into `build/`, which takes a few minutes.
4. **START GAME**. Start the same program to play again.

### The menu

START GAME plays; OPTIONS has the controls (with a controller plugged in,
START GAME asks who plays), video, sound, hotkeys, system, saves, assist,
extras and updates. Keyboard, controller and mouse all work. During play
**Ctrl+L** (or **Select+L3**) pauses the game and goes back to the menu, and
START GAME continues from the same moment. With SYSTEM > START GAME DIRECTLY
on, the menu is skipped; hold **Shift** while starting the game to see it.

OPTIONS also has a **MODS** page: ADD A MOD takes a `.snesmod` file, each mod
turns on or off with left/right, and A opens its options or removes it. A
change applies the next time the game starts. If the first build cannot fetch
the build tools, BUILD THE GAME opens the classic setup, which can take them
from a `cmake-clang-v1` zip you already have. The classic launcher described
in the rest of this page is for developers now (it has **Generate &
rebuild**): set `SNESRECOMP_CLASSIC=1` and start the program with
`--launcher`. Both keep their settings in the same files. The menu's
source is in `menu/`; it is built with the setup program and shipped in
`snesmenu\`. Delete that folder and the classic launcher opens instead.

[RecompLauncher](https://recomplauncher.com) can install it too: the release
carries a `recomplauncher.json`, so the launcher asks for your ROM, builds the
game on its own setup screen (no window of ours), and Play opens this menu
with that ROM. The window, renderer, shader, picture and sound settings are on the
game's page, and Big Picture mode opens it full screen. RecompLauncher keeps
the game up to date itself, so the game's own update check steps aside when
the launcher starts it; started any other way, it checks as before.

Started from RecompLauncher, the game also works with
[Recomp Achievements](https://recomplauncher.com/achievements): it tells the
launcher that it was opened and lets it read the console's memory, so the
launcher can see a finished level or the end of the game. The list of
achievements is kept by RecompLauncher. Loading a save state makes the rest of
that session count as Casual. The code is `src/smw2_achievements.c`; started any
other way, it does nothing.

In the launcher, **Settings → Shader** lists the scanline, CRT and upscaler
presets; choosing one switches the renderer to OpenGL automatically. A fresh
install starts with no shader (the plain picture), the lightest option for
any graphics card; pick a CRT or upscaler preset there if yours has room.
Your choice is saved in `config.ini` and kept. The upscalers include
**xBRZ**, **Super-xBR**, **HQ2x**, **HQ3x**, **HQ4x**, **OmniScale**,
**ScaleFX** and the neural **NNEDI3** presets.

When the game was started from the classic launcher (see above), **Ctrl+L** (or
**Select+L3** on a controller) reopens it: shader, window scale, volume and controls apply when you press
**Resume**, without restarting the game. **I** cycles the audio interpolation
between **Gaussian** (the console's own, the default), **Cubic** (crisper
highs) and **Sinc**; it only changes what you hear, never the game, and the
choice is saved in `audio_interpolation.txt`.

On laptops with two graphics cards (NVIDIA Optimus, AMD switchable graphics)
the game asks the driver for the dedicated one. If it still runs slowly,
set the game's executable to **High performance** in Windows Settings →
System → Display → Graphics.

### Widescreen (temporarily unavailable)

> **Switched off for now.** In 16:9 some stages are not drawn correctly (the
> end of stage 1-1, for one), so widescreen is unavailable until that is
> fixed. **Settings → Display → Widescreen** is still listed but greyed out
> (marked **UNAVAILABLE**), and the game always runs in the original 4:3 view,
> even if `config.ini` still says `Widescreen = 1` from an earlier version.

### Fan hacks and MSU-1 music

The launcher's **Settings** page has an **EXTRAS** card with two options.
None of the files is included here: you bring your own, as with the ROM.

- **Fan hacks** takes a folder where you unzipped these romhacking.net
  hacks, in their USA 1.0 versions (Header or Headerless); each one found
  there becomes a checkbox:
  - [No Crying, Improved SFX and Red Coins](https://www.romhacking.net/hacks/3945)
    (Trisma), as the three patches in its `Individual Patches` folder (the
    combined file overwrites part of Yoshi Color Fix, so it is not used);
  - [Life Saver](https://www.romhacking.net/hacks/6981) (racknae): lives
    are kept between resets;
  - [Yoshi Color Fix](https://www.romhacking.net/hacks/9980) 3.4: X cycles
    Yoshi's colors;
  - [Japan/PAL Button Colors](https://www.romhacking.net/hacks/7740).
- **MSU-1 music** plays an MSU-1 pack: fan-made soundtracks in CD quality
  instead of the cartridge's music. Choose the folder holding Conn's MSU-1
  patch for USA 1.0 (`smw2_msu_us_1.0.ips`, from his `smw2_msu1_patch.zip`;
  the current v29 and the older version both work) and the pack's
  `smw2_msu1-1.pcm`, `smw2_msu1-2.pcm`, ... tracks. Packs are shared on the
  [Zeldix forum](https://www.zeldix.net/t1611-super-mario-world-2-yoshi-s-island).
  Sound effects still come from the console's sound chip.

Each file is checked by its SHA-256, and the card says at once what it
recognized. Your ROM file is never changed: when the game starts, after the
ROM passes its own check, the chosen hacks and the pack are applied to the
copy in memory. With both off the game is exactly as before. The choices are
kept in `build\extras.ini`; a change made from the in-game launcher applies
the next time the game starts. After a save state or rewind is loaded, the
MSU-1 track starts over from its beginning.

### Assist tools / cheats

The launcher's **Assist Tools** page (top right of the main screen) lists
cheats for the USA 1.0 game, all off by default: **Infinite lives**,
**Stars never go down**, **Items are not used up**, **Always 30 stars**,
**Yoshi's color** (the game's eight colors) and **Stage select** (any stage
you enter from the world map starts the chosen one). Each takes effect at once,
also from **Ctrl+L** during play, and is kept in `build\cheats.ini`. They are
off in netplay. A save made while one is on keeps its effect, for example the
number of lives, or a stage finished through Stage select.

### Saves and updates

The game's own save (the three save files on the cartridge's battery) is kept
in `build\saves\save.srm`.

With OPTIONS > UPDATES > **CHECK ON START** on (the default; on the classic launcher's main
screen, next to **Skip launcher on boot**), the game asks GitHub for the latest
release when it starts and offers to install a newer one. Accepting closes the
game, downloads the new setup pack, copies it over the install folder and
opens the menu again: press **BUILD THE GAME**. Nothing is deleted;
`build\` (the rebuilt game, `saves\`, save states, `config.ini`,
`keybinds.ini`) and `rom.cfg` are kept. Untick the box to turn the check off
(saved in `update.ini`).

The prompt shows what changed in the new version (its release notes) and
offers **Update now**, **Skip this version** and **Later**. A skipped
version is not offered again (it is saved in `update.ini`); the next one is.

**Your saves are never lost or broken by an update.** In-game saves and save
states made by any release keep working in every later one. Before installing,
the updater copies `build\saves\` to `save-backups\<date>_before_<version>\`
and never deletes those copies; save files are left out of the copy, and if
they changed anyway the backup is put back. Every release after the first is
checked against the one before it with `tools/check_update_compat.ps1`, which
builds the previous release, makes an in-game save and a save state with it,
installs the new pack with the previous release's own updater and rebuilds; it
fails unless every save file is byte-identical and the new build continues the
old save state.

See [CHANGELOG.md](CHANGELOG.md) for what changed in each release.

## Status

Boots through the Nintendo logo, the opening story and the title screen into
the file select, the intro on Yoshi's Island and the first level, at full speed
with the Super FX graphics drawn. The in-game save is written to
`save.srm`. Most code still runs through the snesrecomp interpreter; every
world and boss is not yet verified. See [Porting from here](#porting-from-here).

### Framework patches

`patches/` holds changes to the `snesrecomp` and `recomp-ui` submodules.
Reapply them after updating the submodules:

```sh
git -C snesrecomp apply ../patches/snesrecomp-apu-first-read-timeline.patch
git -C snesrecomp apply ../patches/snesrecomp-audio-interpolation.patch
git -C snesrecomp apply ../patches/snesrecomp-glsl-passprev-and-vao.patch
git -C snesrecomp apply ../patches/snesrecomp-joypad-manual-strobe.patch
git -C snesrecomp apply ../patches/snesrecomp-mosaic-frame-model.patch
git -C snesrecomp apply ../patches/snesrecomp-nmi-idle-loop-wai.patch
git -C snesrecomp apply ../patches/snesrecomp-nmi-wai-in-handler.patch
git -C snesrecomp apply ../patches/snesrecomp-raster-oam-and-hdma.patch
git -C snesrecomp apply ../patches/snesrecomp-raster-vram-journal.patch
git -C snesrecomp apply ../patches/snesrecomp-raster-vram-live-regs.patch
git -C snesrecomp apply ../patches/snesrecomp-recomplauncher.patch
git -C snesrecomp apply ../patches/snesrecomp-resume-state-restart.patch
git -C snesrecomp apply ../patches/snesrecomp-setup-env-crlf.patch
git -C snesrecomp apply ../patches/snesrecomp-setup-moved-folder.patch
git -C snesrecomp apply ../patches/snesrecomp-shader-forces-opengl.patch
git -C snesrecomp apply ../patches/snesrecomp-state-load-raster-reset.patch
git -C snesrecomp apply ../patches/snesrecomp-v10-savestates.patch
git -C snesrecomp apply ../patches/snesrecomp-ws-opt-margin.patch
git -C snesrecomp apply ../patches/snesrecomp-x-rewind-hotkey.patch
git -C snesrecomp apply ../patches/snesrecomp-x-rom-gate.patch
git -C snesrecomp apply ../patches/snesrecomp-x-rom-replace.patch
git -C snesrecomp apply ../patches/snesrecomp-z-path-brackets.patch
git -C snesrecomp apply ../patches/snesrecomp-zz-seat-guid.patch
git -C snesrecomp apply ../patches/snesrecomp-zzz-menu-exit.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzz-fast-renderer-default.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzz-pad-labels.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzz-performance-log.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzz-raster-journal-rollback.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzz-runahead-between-frames.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzz-runahead-wai-latch.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzz-wine-rebuild-log.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzzz-gpu-warm-up.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzzz-wine-toolchain-fetch.patch
git -C snesrecomp apply ../patches/snesrecomp-zzzzzz-save-during-play.patch
git -C recomp-ui apply ../patches/recomp-ui-host-toggle.patch
git -C recomp-ui apply ../patches/recomp-ui-host-widescreen.patch
git -C recomp-ui apply ../patches/recomp-ui-host-x-assist-options.patch
git -C recomp-ui apply ../patches/recomp-ui-x-host-extras.patch
git -C recomp-ui apply ../patches/recomp-ui-x-widescreen-lock.patch
```

`snesrecomp-zz-seat-guid.patch` lets a menu outside the game say which
controller is which player. `config.ini` `[Controller] GuidP1` / `GuidP2`
(an SDL joystick GUID) gives that seat to a controller of that model, and
while one is plugged in no other controller takes the seat. The launcher
inside the game still names the exact device and wins over the GUID. Without
a GUID the seats fill in plug order, as before.

`snesrecomp-zzz-menu-exit.patch` lets that menu own Ctrl+L. When the menu
starts the game it sets `SNESRECOMP_MENU=1`; then Ctrl+L (or the pad's
Select+L3) keeps the exact moment in `saves/menu_resume.sav`, the game exits
with code 42, and the menu passes `--resume-state` back on the next start, so
the player continues from where they were. Started any other way, Ctrl+L
opens the launcher inside the game, as before.

`snesrecomp-zzzz-fast-renderer-default.patch` makes the optimized picture
renderer the default when `config.ini` does not name one. Only the file the
game writes itself had `NewRenderer = 1`; one made by RecompLauncher or by the
menu had no such line, and the game used the reference renderer, which takes
over twice the time per picture. `NewRenderer = 0` still selects it.

`snesrecomp-zzzz-pad-labels.patch` names the buttons of the save-state
browser and of rewind as the player's controller names them. They showed the
SNES names while the default mapping follows position, so "A LOAD" was the B
button of an Xbox pad and pressing its A closed the menu. The hints now follow
the controller (Xbox, PlayStation shapes, Nintendo) and any remapping; without
a controller they keep the SNES names. What each button does is unchanged.

`snesrecomp-zzzz-performance-log.patch` makes a "the game is slow" report
answerable. The session log names the graphics card and the settings a frame's
cost depends on (filter, Run-Ahead, vsync, HD Mode 7, display rate), again when
one changes, and once a minute gives the fps, the milliseconds per frame spent
on the game, the picture and the graphics driver, and whether the machine runs
on battery.

`snesrecomp-zzzz-runahead-wai-latch.patch`, `snesrecomp-zzzz-raster-journal-rollback.patch`
and `snesrecomp-zzzz-runahead-between-frames.patch` complete what Run-Ahead
puts back. Run-Ahead plays one to three frames ahead, shows the last one and
goes back. Going back left out that the CPU was waiting for the next picture
(`WAI`; some of the other ports stopped at a black screen) and the renderer's
per-line journals, and the hidden frames drew a picture nobody sees. Now the
picture is the same with Run-Ahead on or off. Save states keep their size and
format: the wait flag uses a byte that was always zero, and older states load
as before.

`snesrecomp-zzzz-wine-rebuild-log.patch` makes the first-start build work
under Wine and Proton. The rebuild script sent the build output through
PowerShell to write the log; Wine's `powershell.exe` never reads its input, so
the build stopped once the pipe was full. The output now goes straight to
`build\snesrecomp_rebuild.log`, which also keeps cmake's own exit code; on a
failure the window lists the error lines from the log.

`snesrecomp-zzzzz-gpu-warm-up.patch` prepares the graphics card before the
first picture. HD Mode 7 built its programs on the first Mode 7 picture, so the
game could stop for about a tenth of a second in the middle of play. They, and
the screen filter in use, are now built and drawn once at start. Adapted from
the framework's own later change (snesrecomp f4e40283).

`snesrecomp-zzzzzz-save-during-play.patch` writes saves to disk while the game
runs. The battery save and Autosave's state were written only on a normal exit,
so a game that was killed, crashed or lost power lost every in-game save of the
session. `saves/save.srm` is now written within a few seconds of saving in the
game, off the main thread; `save.srm.bak` is still the save from before the
session. With Autosave on, a state goes to `saves/autosave.sav` along with it
and once a minute, and the next start resumes it after such a session. When
`save.srm` is newer than both, the game starts normally, so an old state no
longer undoes it.

`snesrecomp-zzzzz-wine-toolchain-fetch.patch` lets the setup get the build
tools without `curl.exe` and `tar.exe`, which Windows 10 and 11 include and a
plain Wine prefix does not. When they are missing or fail, the toolchain is
downloaded with WinHTTP and unpacked by a small zip reader inside the setup
(stored and deflated entries, every CRC checked, no path outside the folder).
`SNESRECOMP_BUILTIN_FETCH=1` uses these directly.

`snesrecomp-raster-oam-and-hdma.patch` is the renderer fix shared with the
other ports: per-line sprite tables, HDMA set up in vblank, and vblank writes
kept in their own field. It also counts HDMA's first transfer, made in V=0's
H-blank, as a table line, as the hardware does. Yoshi's Island uploads
Yoshi's tiles and his sprite table together at line 221; in 0.1.0 the
renderer drew every line with the newest tiles, so the per-line sprite table
was limited to screen splits (with the older table under the new tiles, Yoshi
showed extra heads). Since 0.1.1 the tiles are journaled too (below), and the
table and tiles of each line come from the same moment.

`snesrecomp-raster-vram-journal.patch` makes the renderer draw each line with
the video memory, palettes and sprite table it had on hardware. The renderer
runs after the CPU half of a frame, so a write made while the picture is
drawn (in forced blank at the bottom of the screen) used to reach every line
of that frame; it is now journaled and replayed from its own line, and writes
made by the next frame's NMI before the render are kept out. It also reads
BG mode 2's offset-per-tile rows at BG3VOFS and BG3VOFS+8 (the code read
BG3VOFS-1 and +7, a row off when BG3VOFS is a multiple of 8) and drops a +1
on the vertical offset, as bsnes does. Both showed in World 1-7: the stage
was assembled from the wrong rows, then shook 8 pixels back and forth while
Yoshi walked, because the next frame's offset table, uploaded at line 217,
was drawn under this frame's fine scroll. With video memory journaled, the
per-line sprite table of `snesrecomp-raster-oam-and-hdma.patch` applies to
every frame that rewrites it again.

`snesrecomp-raster-vram-live-regs.patch` gives the game back its own register
file after each render. The renderer draws a frame from that frame's starting
registers and, until now, rebuilt the game's registers afterwards from the
next frame's writes alone, so a register the game had set once and left
alone took the drawn frame's starting value. The renderer keeps two frames,
and once their starting values disagreed they stayed that way: after the
Scratch and Match bonus game, the world map was drawn on every other frame
with the bonus game's BG mode and tile bases (the map flickered between the
island and a field of stray tiles). What the render writes (the frame's own
writes and its HDMA) still stands, as on hardware; a byte the render did not
write is the game's. The log notes, a few times a session, when that put a
byte back (`[raster] kept N register byte(s)`).

`snesrecomp-resume-state-restart.patch` makes a setting that needs a restart
come back to the same moment. The in-game launcher saves `saves\resume.sav`,
restarts and loads it before the first frame, when no session exists yet. A
save state holds the machine but not the CPU half's registers or resume
point (a load during play keeps the session's own, the game's idle loop), so
the frame driver booted from the reset vector over it. The restart file is
now written in the rollback format (machine plus execution residue), and the
frame driver takes the interpreter's resume point at the start of a frame.
Save-state slots keep their format.

`snesrecomp-mosaic-frame-model.patch` builds the mosaic table on every visible
line. The optimized renderer built it only on line 0, which frame-model hosts
never render, so every line of a mosaic-enabled layer sampled the layer's
first row.

`snesrecomp-nmi-idle-loop-wai.patch` and `snesrecomp-nmi-wai-in-handler.patch`
make a `WAI` halt until the next interrupt, as on hardware, in the main loop
and inside an interrupt handler; without them the interpreter could spin to
its step cap and freeze the screen.

`snesrecomp-audio-interpolation.patch` adds the Cubic and Sinc audio
interpolation (I key). They resample the dry output only; the echo buffer,
OUTX, pitch modulation and save states stay those of the console's Gaussian
filter, so the game runs identically in every mode.

`snesrecomp-glsl-passprev-and-vao.patch` fixes two shader bugs: a pass that
reads `PassPrev<n>` back to the game frame got nothing (ScaleFX drew black),
and switching to no shader mid-game drew a black screen because the shader
path left the plain path's vertex attributes disabled.

`snesrecomp-shader-forces-opengl.patch` switches the renderer to OpenGL when a
shader is picked, since the presets only run there.

`snesrecomp-apu-first-read-timeline.patch` lets the sound chip run from power
on when the game reads its ports before writing them. Kirby Super Star read
the sound port once, right after the SA-1 finishes its start-up, and uploads
its sound driver only if the chip's boot ROM answers; the framework started
the sound chip's clock at the first port write, so the read found nothing and
the game waited forever on a black screen.

`snesrecomp-joypad-manual-strobe.patch` passes the manual-read strobe
($4016 write) to the controller. The reads already reached it, the strobe did
not, so a game that reads the pad by hand got its sixteen buttons once and then
every button held, for good. Bart's Nightmare reads the pad that way in the
doors and the nightmares: it chose a door by itself and, inside a nightmare,
fell into its pause screen and waited for a Start press that could never come
(the picture frozen, the music still playing).

`snesrecomp-state-load-raster-reset.patch` re-arms the raster journal when a
save state loads. The journal keeps the register file as the last field
started and puts it back before drawing, so after a load the previous scene's
BG mode, tilemaps and windows replaced the state's; a scene that sets them only
once (Bart's Nightmare's title, its doors) stayed garbled until it changed.

This project also saves the CPU's place in each save state
(`src/game_rtl.c`): the memory alone does not say where the CPU was, and a
load resumed at the running session's place, so a state loaded during
another scene (a cutscene, a menu) ran that scene's code over the state's
memory and went off the rails. A state from an earlier release still loads
as before.

`snesrecomp-v10-savestates.patch` keeps every save state players already
have. The framework's current access-exact SPC/DSP timing writes v11 states
and refused the v10 ones every earlier release wrote. With this patch a v10
state loads again: the APU's timer/DSP advance debt and the SPC's access
cursor start at zero (a v10 state always stands at an opcode boundary), the
per-clock S-DSP is rebuilt from the old model's voices (BRR block, position
and interpolation window, envelope, echo history), and an older execution
chunk converts to the current one. A save state made in 0.1.2 resumes where
it was made, with the music playing on.

`snesrecomp-recomplauncher.patch` follows RecompLauncher's recommendations:
`--prepare` builds the game from the ROM with no window, printing progress
lines (the launcher's setup step); started by RecompLauncher
(`RECOMPLAUNCHER=1`) the setup opens the built game straight on the ROM
instead of its own window, and in Big Picture mode
(`RECOMPLAUNCHER_MODE=bigpicture`) full screen; controllers are no longer
read while the window is in the background (`[General] BackgroundInput = 1`
turns that back on). Without those arguments and variables nothing changes.

`recomp-ui-host-toggle.patch` lets a title add one checkbox of its own beside
"Skip launcher on boot"; this project uses it for the update check.

`recomp-ui-x-host-extras.patch` adds an EXTRAS card to the launcher's
Settings for title-owned options that need a file or a folder (checkbox,
Browse, the chosen path, a status line and sub-options);
`snesrecomp-x-rom-replace.patch` lets a title hand the host a different ROM
image after the verified ROM was read (`SnesDesktopHostGame.replace_rom`).
This project uses both for fan hacks and MSU-1 packs (`src/smw2_extras.c`).

## ROM identity

| | |
|---|---|
| File | `Super Mario World 2 - Yoshi's Island (USA).sfc` |
| Publisher | Nintendo |
| Developer | Nintendo EAD |
| Year | 1995 |
| Mapping | lorom |
| Region | USA (North America) |
| Coprocessor | Super FX 2 (GSU-2) |
| CRC32 | `d138f224` |
| SHA-256 | `9b4957466798bbdb5b43a450bbb60b2591ae81d95b891430f62d53ca62e8bc7b` |

`tools/regen.sh` refuses to run against anything else, so a mismatched
revision fails immediately instead of producing subtly wrong output.

## Build

```sh
git submodule update --init --recursive
bash tools/regen.sh --rom "/path/to/Super Mario World 2 - Yoshi's Island (USA).sfc"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The ROM does not have to live in the repository — keeping it on your own
drive is the better habit, and `SNESRECOMP_ROM` sets the path once for a
shell. Without either, `tools/regen.sh` finds
`Super Mario World 2 - Yoshis Island (USA).sfc` at the repo root, then the path
the setup wizard recorded in `rom.cfg`; `.gitignore` blocks both from ever
being committed.

`tools/regen.sh` verifies the ROM, generates `src/gen/*.c`, and re-syncs
`recomp/funcs.h`. Re-run it whenever you change anything under `recomp/`.

The Windows build is a window app: diagnostics go to
`SuperMarioWorld2YoshisIslandSNESRecomp.log` beside the executable.
`-DSMW2_CONSOLE=ON` brings the console back for debugging.

## Run

```sh
./build/SuperMarioWorld2YoshisIslandSNESRecomp                    # launcher picks the ROM
./build/SuperMarioWorld2YoshisIslandSNESRecomp "/path/to/Super Mario World 2 - Yoshi's Island (USA).sfc"
```

With no ROM on the command line the build opens the recomp-ui launcher: a ROM
picker with a verification badge, plus display / audio / input settings. Your
choice is cached in `rom.cfg` beside the executable, so the next launch opens
on it and "Skip launcher on boot" makes it immediate.

Either way the ROM is checked against the digests above before anything boots
— a dump that could not have produced this build is refused at the door rather
than mis-executing ten frames in.

## Layout

| Path | What lives there |
|---|---|
| `recomp/` | Analysis input: `bank*.cfg`, `symbols.toml`, generated `funcs.h` |
| `rom_identity.txt` | ROM digests — read by the build, `tools/regen.sh` and CI |
| `src/` | Host code you own: `main.c`, `game_rtl.c`, `smw2_update.c`, `smw2_achievements.c` |
| `ext/rl-achievements/` | Recomp Achievements library (its own license) |
| `src/gen/` | Generated C. Never committed — regenerate locally |
| `assets/shaders/` | Scanline, CRT and upscaler presets for the launcher |
| `patches/` | Changes to the framework submodules (see above) |
| `snesrecomp/` | Framework submodule (owns `lib/recomp-net`, `lib/retcomm-rbengine`) |
| `tools/` | `regen.sh` — the ROM → C pipeline; `check_update_compat.ps1`; `import_libretro_shaders.py` |
| `scripts/` | `package_release.sh` — player-facing zip |
| `framework_pins.txt` | Exact framework commits this project was scaffolded against |

## Porting from here

The scaffold stops where the game-specific work starts. In rough order:

1. **Make it boot.** `src/game_rtl.c` holds the frame driver. It starts on
   the framework's beam-aligned driver (`snesrecomp/runner/src/beam_frame_driver.h`):
   one frame per PPU field, interrupts taken where the beam latches them,
   the field rasterized from the raster journal.
2. **Name things.** Add entries to `recomp/symbols.toml` as you identify
   routines, then re-run `tools/regen.sh`. Set `emit = true` to promote one
   into ahead-of-time analysis; leave it false to keep it interpreted.
   See `recomp/README.md`.
3. **Resolve dispatch misses.** After every run, deal with unresolved
   indirect targets before anything else — they are the reason a port
   diverges, and they are cheap to fix early.
4. **Never synthesise a result** to get past uncovered code, and never edit
   `src/gen/` by hand. Fix the config or the framework and regenerate.

## Multiplayer

Single player.

## License

This project's own source is under the MIT license in `LICENSE`. The
framework carries its own terms (PolyForm Noncommercial 1.0.0) — see
`snesrecomp/LICENSE` and `snesrecomp/THIRD_PARTY_ATTRIBUTION.md`, with the
additional permission in `snesrecomp/PERMISSIONS.md`
(<https://github.com/mstan/snesrecomp/blob/main/PERMISSIONS.md>) for voluntary
donations such as the Buy Me a Coffee link above: the game stays free; the changes
in `patches/` apply to that framework and fall under its terms. The shaders
under `assets/shaders/_libretro/` come from libretro/glsl-shaders and keep each
author's license in their file headers. The library in
`ext/rl-achievements/` keeps its own license there. None of these cover the game data,
which is not distributed here.

---

<p align="center">
  Enjoying Yoshi's Island Recomp? <a href="https://buymeacoffee.com/mpolizel"><b>☕ Buy me a coffee</b></a> to help
  bring the next SNES game to native Recomp.
</p>

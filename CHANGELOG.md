# Changelog

## 0.2.13 — 2027-01-01

In-game saves are now written to disk a few seconds after you save. They were
written only when the game was closed normally, so a game that was ended from
the Task Manager, crashed or lost power lost every save of that session.

With AUTOSAVE on, the place where you are is now also kept once a minute while
you play. It was kept only when the game was closed normally. If the game is
cut off, the next start goes on from there.
An old AUTOSAVE no longer brings back an older in-game save.

Your settings, saves and save states are kept.

## 0.2.12 — 2026-12-31

The game could stop for about a tenth of a second the first time a Mode 7
picture (a rotating or scaling background) came up with HD Mode 7 on: the
programs for the graphics card were built at that moment. They, and the screen
filter in use, are now prepared before the first picture. The picture itself
does not change.

Your settings, saves and save states are kept.

## 0.2.11 — 2026-12-31

Reset (Ctrl+R) starts the game again. It used to leave a black screen, and the
only way out was to close the game: the console's memory was cleared, but the
game carried on from where it was instead of starting over. In-game saves and
save states are not touched by a reset.

The game and its menu have a new icon: four coloured buttons in the style of
the SNES controller, in place of the RecompLauncher "R".

Your settings, saves and save states are kept.

## 0.2.10 — 2026-12-31

Works with Recomp Achievements when RecompLauncher starts the game. Until now
the game never told the launcher what happened in it, so nobody could unlock
anything. The game now reports that it was opened and lets the launcher read
the console's memory, which is how it sees a finished level or the end of the
game. The achievements themselves are a list kept by RecompLauncher.

Loading a save state never unlocks anything by itself, and what comes after it
in that session counts as Casual. Started any other way, the game does none of
this.

Your settings, saves and save states are kept.

## 0.2.9 — 2026-12-23

Under Wine or Proton on Linux, the first start no longer stalls on
"Building...". The build output went through PowerShell, which Wine does not
really have; it now goes straight to `build\snesrecomp_rebuild.log`. If the
build fails, the window shows the error lines from that log.

When `curl.exe` or `tar.exe` is missing (a plain Wine setup has neither), the
setup downloads the build tools itself and unpacks them with its own zip
reader, so "Download latest portable toolchain" and "Browse zip..." work there
too. Windows 10 and 11 still use curl and tar first.

Reported and tested under Wine by MetalSJ13 (BTTSNESRecomp issue 3).

Your settings, saves and save states are kept.

## 0.2.8 — 2026-12-19

The menu has a MODS page. ADD A MOD takes a `.snesmod` file made for this
port, each mod turns on or off with left/right, and A opens its options or
removes it. A change applies the next time the game starts. Mods used to be
only in the classic launcher.

Started from RecompLauncher, the game now opens this menu too, with the ROM
RecompLauncher keeps for it, so the options, extras and mods are all there.
UPDATES is hidden in that case, since RecompLauncher updates the game itself.
Ctrl+L during play comes back to the menu.

The classic launcher no longer shows. It is left for developers (start the
program with `--launcher` and `SNESRECOMP_CLASSIC=1`), and the setup still
falls back on it when the build tools cannot be downloaded.

Your settings, saves and save states are kept.

## 0.2.7 — 2026-12-15

The game runs lighter on many PCs. It has a fast and a slow way to draw the
picture, and when RecompLauncher or the new menu had made the settings file,
the slow one was used. It now uses the fast one, in less than half the time per
picture. On a weak laptop this can be what was missing to hold full speed.

Run-Ahead: going back after the hidden frames now restores everything the
renderer keeps, so the picture is the same with Run-Ahead on or off.

Your settings, in-game saves and save states are kept.

## 0.2.6 — 2026-12-14

The Select+R menu (save states) and the rewind screen name the buttons of your
own controller. They showed the Super Nintendo's names, so on an Xbox
controller "A LOAD" was really B, and pressing A closed the menu. Now they show
what is printed on an Xbox, PlayStation or Nintendo controller, also after you
change the mapping. What each button does has not changed.

A new menu, drawn like a Super Nintendo cartridge's own, opens when you start
the game. It replaces the setup window and the launcher: the first start asks
for your ROM and builds the game with its progress on screen, and from then on
START GAME plays and OPTIONS has controls, video, sound, hotkeys, system,
saves, assist, extras and updates. It works with a keyboard, a controller or
the mouse, and with a controller plugged in it asks who plays. Ctrl+L (or
Select+L3) pauses the game and goes back to the menu; START GAME continues from
the same moment. The classic launcher is still there: OPTIONS, SYSTEM, CLASSIC
LAUNCHER. Starting the game from RecompLauncher is unchanged.

Reports of the game running slow can now be answered: the log says which
graphics card, filter, Run-Ahead, VSync and display are in use, and once a
minute how long each part of a frame takes.

Updates install faster from this version on. The program has an icon.
Your settings, saves and save states are kept.

## 0.2.5 — 2026-12-08

MSU-1 works with the current version of Conn's patch. His
`smw2_msu1_patch.zip` was updated in February 2023 (v29: the "dizzy" music
also starts when Yoshi eats a fuzz), and EXTRAS only recognized the older
`smw2_msu_us_1.0.ips`, so it said the patch was missing. Both versions are
accepted now. Your in-game saves and save states keep loading.

## 0.2.4 — 2026-12-04

The update prompt is narrower: its text is wrapped instead of being one very
long line, which made the window as wide as the screen. This applies from the
next update on; the prompt that offers this version still uses the old one.
Nothing else changed in the game. Your in-game saves and save states keep
loading.

## 0.2.3 — 2026-12-03

Generate & rebuild works again. In the previous version it stopped right after
"Building..." with a Tee-Object error (AmbiguousParameterSet), so the game
could not be rebuilt from the launcher, also after an update. A build that
fails now stops with "Build failed" and its log, instead of starting the old
game as if it had worked. Your in-game saves and save states keep loading.

## 0.2.2 — 2026-12-02

The game now installs and builds in a folder whose path has square brackets,
such as "Recomps [SNES]". Before, the first-launch setup stopped with a CMake
error saying src/gen is empty, because the build read the brackets as a search
pattern and could not find the code it had just generated from your ROM. Your
in-game saves and save states keep loading.

Widescreen is switched off for now: in 16:9 some stages are not drawn
correctly (the end of stage 1-1, for one). Settings -> Display -> Widescreen
stays listed but greyed out, marked UNAVAILABLE, and the game runs in the
original 4:3 view even if config.ini still asks for widescreen. It will come
back once it is fixed.

The update prompt now shows what changed in the new version and offers three
choices: Update now, Skip this version (that version is not offered again; the
next one is) and Later. The updater also works in a folder whose path has
square brackets: before, it skipped the save backup there and stopped before
reopening the setup. This prompt appears from the next update on; the update
to this version still uses the previous one.

## 0.2.1 — 2026-11-27

Fan hacks and MSU-1 music, both chosen in the launcher's Settings (new EXTRAS
card). Fan hacks takes the folder where the romhacking.net hacks were unzipped
and offers each one it recognizes: No Crying, Improved SFX and Red Coins (as
its three individual patches), Life Saver, Yoshi Color Fix 3.4 and the
Japan/PAL button colors. MSU-1 music plays a pack made for Conn's MSU-1 patch
for USA 1.0 instead of the cartridge's music. You bring the files; each is
checked by its SHA-256 and the card says what it recognized. The ROM file is
never changed: everything is applied to the ROM in memory after it passed its
check. With both off nothing changes. The shader list gains the HQ2x and HQ4x
upscalers. Your saves and save states keep loading.

## 0.1.10 — 2026-11-24

A ROM that is not the dump this game needs is now refused with a clear message
instead of the game quitting silently after Play. The message names the needed
dump, shows the SHA-256 of your file and of the needed dump, and explains that
the ROM is checked by that hash (a copier header is ignored, so headered .smc
and headerless .sfc copies of the right dump both work, and renaming a file
does not change it). This covers a ROM chosen in RecompLauncher, which the
game used to accept with only a warning in the log. Your in-game saves and
save states keep loading.

## 0.1.9 — 2026-11-24

Rewind no longer gets stuck in a loop: after a filmstrip opened with the
keyboard key (F8) closed, it opened again at once, and the button that had
just committed or closed it closed it again, so the game never came back. Now
the key is released when the filmstrip opens, and only a new press inside it
counts. Your in-game saves and save states keep loading.

## 0.1.8 — 2026-11-23

A game folder that was moved or renamed rebuilds again instead of failing on
the old build configuration (only the build configuration is redone; saves are
never touched), and PowerShell is called by its full path. Your in-game saves
and save states keep loading.

## 0.1.7 — 2026-11-23

Generate & rebuild works again with the build tools the setup downloads
(reported in #5). The tools' `env.bat` comes with Unix line endings, which
the Windows command prompt misreads, so the rebuild window closed before
building; the setup now runs a Windows-format copy of it. 0.1.6 also failed
to link with those tools (duplicate `NtCurrentTeb`): the new cheats file
included the Windows headers in the wrong order. The setup's second step is
no longer numbered twice. The game itself is the same as 0.1.6, and your
in-game saves and save states keep loading.

## 0.1.6 — 2026-11-20

Assist tools / cheats on the launcher's **Assist Tools** page, all off by
default: infinite lives, stars never go down, items are not used up, always
30 stars, Yoshi's color (the game's eight colors) and stage select. Each one
takes effect at once, also from Ctrl+L during play, and is kept in
`build/cheats.ini`; they are off in netplay. With every cheat off the game is
the same as 0.1.5, and your in-game saves and save states from 0.1.5 keep
loading.

## 0.1.5 — 2026-11-20

Widescreen, as an **experimental** option that is off by default: Settings →
Display → Widescreen (marked EXPERIMENTAL), also from Ctrl+L during play.
Stages show more on the left and right (16:9), drawn from the stage's own map,
with enemies and items appearing further out to fill the sides. Where a stage
ends the sides stay black, and the world map and menus keep the original view.
The floor of stage 6-4, which rises and falls column by column, is drawn in
the sides too, and its enemies stand on it as in the original. Some stages or
bosses may still show glitches at the sides. With the option off the game is
the same as 0.1.4, and your in-game saves and save states from 0.1.4 keep
loading.

## 0.1.4 — 2026-11-19

The world map no longer flickers after a bonus game. Once a stage had ended
in the Scratch and Match bonus game, the map below the stage list showed the
island on one frame and a field of stray tiles on the next, which a
screenshot or a recording catches as a scrambled island. The renderer
rebuilt the game's video registers after each frame from the latest writes
alone, so a register set once (here, the map's BG mode and tile bases) could
keep a value from before the map, on every other frame. It now keeps the
game's own value. Your in-game saves and save states from 0.1.3 keep
loading.

## 0.1.3 — 2026-11-11

Current snesrecomp and recomp-ui, and RecompLauncher's recommendations. The
framework brings its access-exact sound timing (a per-clock S-DSP), sprite
priority, brightness-rounding, HDMA and mosaic fixes. A game that reads the
controller by hand gets fresh buttons on every read ($4016 strobe); a save
state loaded in another scene is no longer drawn with the previous scene's
registers; the sound chip runs from power on for a game that reads it first.
Save states now keep the CPU's place, so one loaded on the title or during
the story no longer resumes in the wrong loop. Your in-game saves and the
save states from 0.1.2 keep loading, with the music playing on (the old
sound state is converted). With [RecompLauncher](https://recomplauncher.com)
the game builds on the launcher's setup screen, Play goes straight into the
game, Big Picture opens full screen, and the renderer and shader are on the
game's page. Controllers are no longer read while the window is in the
background ([General] BackgroundInput = 1 restores that); the log keeps the
last runs. The update check on start stays; when RecompLauncher starts the
game it leaves updates to the launcher.

## 0.1.2 — 2026-11-05

Changing a setting during play no longer sends the game back to the start.
A few settings (renderer, audio output and rate, mods) need the game to
restart; it saves the moment it leaves to `saves\resume.sav` and comes back
to it, but it came back without the CPU's registers and resume point, so it
booted from power-on (or, with only half the state back, showed a black
picture over the stage's music). That one-shot file now holds the whole
machine and is deleted once loaded; your save states and in-game saves are
not touched, and every one made by 0.1.0 or 0.1.1 keeps loading.

## 0.1.1 — 2026-11-05

World 1-7 (Touch Fuzzy, Get Dizzy) is drawn right. Its stage uses BG mode 2,
where a table in BG3 sets the scroll of each column of the stage layer, and
the renderer read that table one row off: the stage was put together from the
wrong rows of its map. Once that was fixed, the stage shook while Yoshi walked,
one frame forward and one back: the game uploads the next frame's table at the
bottom of the screen, and the renderer drew the whole frame with it. Video
memory, palettes and sprites written while the picture is drawn now reach only
the lines below the write, as on the console. Saves and save states from 0.1.0
keep working.

## 0.1.0 — 2026-11-03

First release: a setup pack that recompiles the game from your own ROM. Boots
through the Nintendo logo, the opening story and the title screen into the file
select and the levels, at full speed with the Super FX graphics drawn; the
in-game save is kept in `build\saves\save.srm`. A fresh install starts with no
shader (the plain picture); scanline, CRT and upscaler presets (ScaleFX,
NNEDI3) are in Settings → Shader. Settings during play (Ctrl+L or Select+L3);
audio interpolation (I key: Gaussian, Cubic, Sinc); update check on start that
backs up your saves before installing; asks for the dedicated graphics card on
laptops with two; console-free Windows build.

Renderer fixes: Yoshi's sprite is drawn whole while he moves (the renderer had
mixed two of his animation frames, showing extra heads and stray body parts),
and mosaic effects are drawn.

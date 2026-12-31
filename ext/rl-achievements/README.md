# Recomp Achievements library

From <https://github.com/elripalda/RecompAchievements>, commit c7bea54,
without its tests, bridges, samples and documentation. One change: the
sources in `sdk/CMakeLists.txt` are listed one by one, so that it also builds
in a folder with `[ ]` in its path.
License: `LICENSE` (rcheevos and cJSON: MIT, in their own folders). The game
uses it from `src/smw2_achievements.c`. It talks only to RecompLauncher on
the same computer, and does nothing when the game was started another way.

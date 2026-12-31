/* Recomp Achievements (RecompLauncher). See smw2_achievements.c. */
#ifndef SMW2_ACHIEVEMENTS_H
#define SMW2_ACHIEVEMENTS_H
void Smw2AchStart(void);        /* the game itself starts (not the menu, not the setup) */
void Smw2AchFrame(void);        /* after every game frame */
void Smw2AchStateLoaded(void);  /* a save state or rewind changed the game's memory */
void Smw2AchStop(void);
#endif

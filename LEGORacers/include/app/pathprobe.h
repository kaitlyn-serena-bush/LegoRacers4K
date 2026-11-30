#ifndef PATHPROBE_H
#define PATHPROBE_H

// [library:config] LegoRacers4K: hooks for the menu path tests (tests/paths). The game reports
// which menu screen is open, how many dialogs are up and whether a race is running; with
// RACERS_PATH_LOG=1 (or a RACERS_PATHSCRIPT) each change is logged as a "[path]" line.
// RACERS_PATHSCRIPT drives the game by those states instead of by the clock (see pathprobe.cpp).

void PathProbe_Screen(int p_menuId);
void PathProbe_Dialogs(int p_openCount);
void PathProbe_Race(int p_running);
void PathProbe_RacePause(int p_paused);

// Called from the app's main loop (main thread): runs the next RACERS_PATHSCRIPT steps.
void PathProbe_Pump();

#endif // PATHPROBE_H

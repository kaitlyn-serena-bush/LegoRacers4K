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

// One racer as the race update sees it (RaceState::UpdateRacers).
struct PathProbeRacer {
	int m_slot;          // grid slot it started on
	int m_controlMode;   // Racer::c_control* (0 human, 1 player, 2 CPU)
	int m_hasRoute;      // a CPU route recording is attached
	float m_position[3]; // car position
	float m_progress;    // Racer::GetRaceProgress
};

// Called every race update with the time it covered. Some seconds into each race it logs how far
// every racer moved from where it started ("[path] racer N ..."), then "[path] racers checked".
void PathProbe_Racers(const PathProbeRacer* p_racers, int p_count, unsigned p_elapsedMs);

// Called from the app's main loop (main thread): runs the next RACERS_PATHSCRIPT steps.
void PathProbe_Pump();

#endif // PATHPROBE_H

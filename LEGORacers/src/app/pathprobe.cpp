// [library:config] LegoRacers4K: state hooks and a state-driven input script for the menu path
// tests (tests/paths/README.md).
//
// RACERS_PATHSCRIPT="step,step,..." runs one step after another; a wait step holds the script
// until the game reaches that state, so a path does not depend on how fast a machine loads.
//   s:HEX    wait until menu screen HEX (menuscreenid.h) is open, then let it settle
//   r        wait until a race is running, then let it settle
//   p:0|1    wait until the race pause menu is closed / open
//   d:N      wait until N menu dialogs are open
//   w:MS     wait MS milliseconds
//   k:SC     press and release SDL scancode SC (k:SC:N presses it N times)
//   b:P:B    press and release SDL gamepad button B on virtual pad P (RACERS_VIRTUAL_PADS)
//   t:TEXT   type TEXT (text input, as a keyboard's characters arrive)
//   m        wait until the running race has logged how far every racer moved (PathProbe_Racers)
// Every finished step logs "[path] step N <step>", the end "[path] script done".

#include "app/pathprobe.h"

#include <SDL3/SDL.h>
#include <miniwin/miniwinapp.h>
#include <stdlib.h>
#include <string.h>

namespace
{
SDL_AtomicInt g_screen;
SDL_AtomicInt g_dialogs;
SDL_AtomicInt g_race;
SDL_AtomicInt g_pause;
SDL_AtomicInt g_screenSerial;
SDL_AtomicInt g_racersChecked;

// Race time before the racers are checked: the countdown plus long enough for every CPU to be
// well away from its grid slot.
const unsigned c_racersCheckMs = 15000;
unsigned g_raceMs;
bool g_racersStartKnown;
float g_racersStart[8][3];

bool LogOn()
{
	static int on = -1;
	if (on < 0) {
		const char* log = SDL_getenv("RACERS_PATH_LOG");
		const char* script = SDL_getenv("RACERS_PATHSCRIPT");
		on = (log && log[0] && log[0] != '0') || (script && script[0]);
	}
	return on != 0;
}

void Log(const char* p_format, int p_value)
{
	if (LogOn()) {
		SDL_Log(p_format, p_value);
	}
}
} // namespace

void PathProbe_Screen(int p_menuId)
{
	SDL_SetAtomicInt(&g_screen, p_menuId);
	SDL_AddAtomicInt(&g_screenSerial, 1);
	Log("[path] screen 0x%02x", p_menuId);
}

void PathProbe_Dialogs(int p_openCount)
{
	if (SDL_SetAtomicInt(&g_dialogs, p_openCount) != p_openCount) {
		Log("[path] dialogs %d", p_openCount);
	}
}

void PathProbe_Race(int p_running)
{
	SDL_SetAtomicInt(&g_race, p_running);
	if (p_running) {
		SDL_SetAtomicInt(&g_screen, 0);
	}
	g_raceMs = 0;
	g_racersStartKnown = false;
	SDL_SetAtomicInt(&g_racersChecked, 0);
	if (LogOn()) {
		SDL_Log("%s", p_running ? "[path] race start" : "[path] race end");
	}
}

void PathProbe_RacePause(int p_paused)
{
	if (SDL_SetAtomicInt(&g_pause, p_paused) != p_paused) {
		Log("[path] pause %d", p_paused);
	}
}

void PathProbe_Racers(const PathProbeRacer* p_racers, int p_count, unsigned p_elapsedMs)
{
	if (!LogOn() || SDL_GetAtomicInt(&g_racersChecked)) {
		return;
	}
	if (p_count > 8) {
		p_count = 8;
	}
	if (!g_racersStartKnown) {
		for (int i = 0; i < p_count; i++) {
			SDL_memcpy(g_racersStart[i], p_racers[i].m_position, sizeof(g_racersStart[i]));
		}
		g_racersStartKnown = true;
	}
	g_raceMs += p_elapsedMs;
	if (g_raceMs < c_racersCheckMs) {
		return;
	}
	for (int i = 0; i < p_count; i++) {
		const PathProbeRacer& racer = p_racers[i];
		float dx = racer.m_position[0] - g_racersStart[i][0];
		float dy = racer.m_position[1] - g_racersStart[i][1];
		float dz = racer.m_position[2] - g_racersStart[i][2];
		SDL_Log(
			"[path] racer %d slot %d control %d route %d moved %.1f progress %.2f",
			i,
			racer.m_slot,
			racer.m_controlMode,
			racer.m_hasRoute,
			SDL_sqrt(dx * dx + dy * dy + dz * dz),
			racer.m_progress
		);
	}
	SDL_Log("[path] racers checked after %u ms", g_raceMs);
	SDL_SetAtomicInt(&g_racersChecked, 1);
}

void PathProbe_Pump()
{
	static const char* spec = SDL_getenv("RACERS_PATHSCRIPT");
	if (!spec || !spec[0]) {
		return;
	}

	enum {
		c_settleMs = 700,
		c_keyHoldMs = 80,
		c_padHoldMs = 200,
		c_keyGapMs = 250,
		c_maxSteps = 128,
	};
	static char buffer[2048];
	static char* steps[c_maxSteps];
	static int stepCount = -1;
	static int cursor = 0;
	static Uint64 waitUntil = 0;
	static int pressesLeft = 0;
	static bool keyDown = false;

	if (stepCount < 0) {
		stepCount = 0;
		SDL_strlcpy(buffer, spec, sizeof(buffer));
		char* save = NULL;
		for (char* step = SDL_strtok_r(buffer, ",", &save); step && stepCount < c_maxSteps;
			 step = SDL_strtok_r(NULL, ",", &save)) {
			steps[stepCount++] = step;
		}
	}

	Uint64 now = SDL_GetTicks();
	if (now < waitUntil || cursor >= stepCount) {
		return;
	}

	const char* step = steps[cursor];
	const char* arg = SDL_strchr(step, ':') ? SDL_strchr(step, ':') + 1 : "";
	bool done = false;

	switch (step[0]) {
	case 's':
		if (!SDL_GetAtomicInt(&g_race) && SDL_GetAtomicInt(&g_screen) == (int) SDL_strtol(arg, NULL, 16)) {
			done = true;
			waitUntil = now + c_settleMs;
		}
		break;
	case 'r':
		if (SDL_GetAtomicInt(&g_race)) {
			done = true;
			waitUntil = now + 3000;
		}
		break;
	case 'p':
		if (SDL_GetAtomicInt(&g_pause) == SDL_atoi(arg)) {
			done = true;
			waitUntil = now + c_settleMs;
		}
		break;
	case 'd':
		if (SDL_GetAtomicInt(&g_dialogs) == SDL_atoi(arg)) {
			done = true;
			waitUntil = now + c_settleMs;
		}
		break;
	case 'm':
		if (SDL_GetAtomicInt(&g_racersChecked)) {
			done = true;
		}
		break;
	case 'w':
		done = true;
		waitUntil = now + (Uint64) SDL_atoi(arg);
		break;
	case 'k': {
		SDL_Scancode scancode = (SDL_Scancode) SDL_atoi(arg);
		if (!keyDown && pressesLeft == 0) {
			const char* count = SDL_strchr(arg, ':');
			pressesLeft = count ? SDL_atoi(count + 1) : 1;
		}
		SDL_Event event;
		SDL_zero(event);
		event.type = keyDown ? SDL_EVENT_KEY_UP : SDL_EVENT_KEY_DOWN;
		event.key.scancode = scancode;
		event.key.key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
		event.key.down = !keyDown;
		MiniwinApp_PushEvent(event);
		if (!keyDown) {
			keyDown = true;
			waitUntil = now + c_keyHoldMs;
		}
		else {
			keyDown = false;
			waitUntil = now + c_keyGapMs;
			if (--pressesLeft <= 0) {
				pressesLeft = 0;
				done = true;
			}
		}
		break;
	}
	case 'b': {
		int pad = SDL_atoi(arg);
		const char* button = SDL_strchr(arg, ':');
		MiniwinGamepad_SetVirtualButton(pad, button ? SDL_atoi(button + 1) : 0, !keyDown);
		if (!keyDown) {
			keyDown = true;
			waitUntil = now + c_padHoldMs; // pads are polled, not evented: hold for a few frames
		}
		else {
			keyDown = false;
			waitUntil = now + c_keyGapMs;
			done = true;
		}
		break;
	}
	case 't': {
		SDL_Event event;
		SDL_zero(event);
		event.type = SDL_EVENT_TEXT_INPUT;
		event.text.text = arg;
		MiniwinApp_PushEvent(event);
		done = true;
		waitUntil = now + c_keyGapMs;
		break;
	}
	default:
		done = true;
		break;
	}

	if (done) {
		SDL_Log("[path] step %d %s", cursor, step);
		cursor++;
		if (cursor == stepCount) {
			SDL_Log("[path] script done%s", "");
		}
	}
}

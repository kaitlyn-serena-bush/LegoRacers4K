// [library:window] WinMain and the Win32 message-pump entry point are replaced by the
// SDL3 callback entry points. The game's own flow (GameMain -> LegoRacers::Run) is a
// blocking nested loop and runs unchanged on a dedicated game thread; SDL events are
// forwarded to it through the miniwin event queue.

#define SDL_MAIN_USE_CALLBACKS
#include "app/coopcontrols.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>

// clang-format off
#include <windows.h>
#include <mmsystem.h>
// clang-format on

#include "app/legoracers.h"
#include "app/main.h"
#include "app/pathprobe.h"
#include "decomp.h"
#include "golerror.h"
#include "types.h"

#include <miniwin/miniwinapp.h>
#include <miniwin/touch.h>
#include <objbase.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <unistd.h>
#else
#include <direct.h>
#endif

#ifdef __EMSCRIPTEN__
#include "emscripten/filesystem.h"

#include <emscripten.h>
#endif

// GLOBAL: LEGORACERS 0x004c47e4
HINSTANCE g_hInstance;

// GLOBAL: LEGORACERS 0x004c47e8
HINSTANCE g_hPrevInstance;

// GLOBAL: LEGORACERS 0x004c4a38
LegoRacers g_racers;

// GLOBAL: LEGORACERS 0x004c6ee8
LegoChar g_commandLine[256];

// GLOBAL: LEGORACERS 0x004c6fe8
LegoS32 g_argc;

// GLOBAL: LEGORACERS 0x004c6fec
LegoChar* g_argv[32];

// FUNCTION: LEGORACERS 0x00449ce0
void SplitCommand()
{
	LegoS32 offset = 0;
	g_argc = 0;

	if (!g_commandLine[0]) {
		return;
	}

	LegoS32 i;
	for (; g_argc < (LegoS32) sizeOfArray(g_argv); offset += i, g_argc++) {
		LegoChar* arg = &g_commandLine[offset];

		for (i = 0; arg[i] && arg[i] != ' '; i++) {
		}

		g_argv[g_argc] = arg;

		if (!g_commandLine[offset + i]) {
			g_argc++;
			break;
		}

		g_argv[g_argc][i++] = '\0';
	}
}

#ifdef __APPLE__
// [library:filesystem] macbundle.cpp (kept apart: the macOS headers clash with the game's Rect).
bool MacBundleDataDir(char* p_out, size_t p_size);
#endif

#if !defined(__APPLE__) && !defined(__EMSCRIPTEN__)
static bool HasGameData(const char* p_folder)
{
	char jam[1200];
	SDL_snprintf(jam, sizeof(jam), "%soriginal/LEGO.JAM", p_folder);
	SDL_PathInfo info;
	return SDL_GetPathInfo(jam, &info) && info.type == SDL_PATHTYPE_FILE;
}

// [library:filesystem] LegoRacers4K: the folder (ending in '/') holding original/ (the game
// data), approved/ (the HD textures), fonts/, stills/ and hdpreload.txt, when the working folder
// has no game data of its own: "LEGO Racers 4K Data" or ../LegoRacersArt next to the exe, else
// the folder remembered in data-folder.txt in the user data folder (written whenever the data is
// found next to the exe, and by the install step), so the exe can live anywhere, e.g. the Desktop.
static bool FindDesktopDataDir(char* p_out, size_t p_size)
{
	SDL_PathInfo info;
	if (SDL_GetPathInfo("LEGO.JAM", &info)) {
		return false;
	}
	char remembered[1024];
	MiniwinUserFilePath("data-folder.txt", remembered, sizeof(remembered));
	const char* base = SDL_GetBasePath();
	const char* const candidates[] = {"LEGO Racers 4K Data/", "../LegoRacersArt/"};
	for (const char* candidate : candidates) {
		SDL_snprintf(p_out, p_size, "%s%s", base ? base : "", candidate);
		if (base && HasGameData(p_out)) {
			SDL_SaveFile(remembered, p_out, SDL_strlen(p_out));
			return true;
		}
	}
	size_t size = 0;
	if (char* text = (char*) SDL_LoadFile(remembered, &size)) {
		SDL_strlcpy(p_out, text, p_size);
		SDL_free(text);
		size_t length = 0;
		while (p_out[length] && p_out[length] != '\r' && p_out[length] != '\n') {
			length++;
		}
		p_out[length] = '\0';
		if (length > 0 && p_out[length - 1] != '/' && p_out[length - 1] != '\\' && length + 1 < p_size) {
			p_out[length] = '/';
			p_out[length + 1] = '\0';
		}
		if (HasGameData(p_out)) {
			return true;
		}
	}
	SDL_ShowSimpleMessageBox(
		SDL_MESSAGEBOX_ERROR,
		"LEGO Racers 4K",
		"The game data wasn't found. Keep the \"LEGO Racers 4K Data\" folder in the same folder as "
		"LEGORacers.exe, or start the game once from there; after that the exe can be moved anywhere.",
		NULL
	);
	exit(1);
}
#endif

static SDL_Thread* g_gameThread;
static SDL_AtomicInt g_gameThreadDone;
static SDL_AtomicInt g_gameResult;

static int SDLCALL GameThread(void*)
{
	// Quirk preserved from the original WinMain: the seed is the timeGetTime function
	// POINTER, not its return value.
	srand((unsigned int) (uintptr_t) timeGetTime);

	int result = GameMain(g_argc, g_argv);

	SDL_Log("Game loop finished (result %d)", result);
	SDL_SetAtomicInt(&g_gameResult, result);
	SDL_SetAtomicInt(&g_gameThreadDone, 1);
	return result;
}

static void DisplayArgumentHelp()
{
	SDL_Log("racers-portable options:");
	SDL_Log("  --path <directory>   game data directory (LEGO.JAM, *.TUN, *.AVI; default: the");
	SDL_Log("                       working folder, else original/ in \"LEGO Racers 4K Data\"");
	SDL_Log("                       or ../LegoRacersArt next to the exe, with HD from approved/)");
	SDL_Log("  --hd <directory>     HD texture folder (default: HD next to the game data)");
	SDL_Log("  --nohd               use the original textures (for comparisons)");
	SDL_Log("  --log                write LEGORacers.log in the user data folder (Windows)");
	SDL_Log("  --language <index>   language index (seeds the emulated registry LangID)");
	SDL_Log("  --scale <mode>       fullscreen scaling: letterbox (default) or stretch");
	SDL_Log("  --widescreen on|off  races fill wide screens with a wider view (default on)");
	SDL_Log("  --resolution <mode>  render at native (default) or original (640x480) resolution");
	SDL_Log("  --renderer <name>    render backend: sdlgpu (default), opengl3, or opengles3");
	SDL_Log("  --help               show this help");
	SDL_Log("Original game options (passed through):");
	SDL_Log("  -novideo -window -horzres <n> -vertres <n>");
}

#ifdef __EMSCRIPTEN__
// Stub emscripten's JSEvents.fullscreenEnabled to false so the game can never exit the user's
// browser fullscreen (it guards every emscripten fullscreen op). Kept in its own function so the
// EM_ASM's JS braces cannot confuse clang-format's indentation of the caller.
static void DisableBrowserFullscreenExit()
{
	// clang-format off
	MAIN_THREAD_EM_ASM({JSEvents.fullscreenEnabled = function() { return false; }});
// clang-format on
}
#endif

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
// [library:hd-port] A Windows GUI app has no console, so SDL's log output is invisible.
// For troubleshooting, --log (or RACERS_LOG=1, or RACERS_LOG=<file>) mirrors it into
// LEGORacers.log in the user data folder. A normal launch writes no log.
static FILE* g_logFile;
static SDL_LogOutputFunction g_defaultLogOutput;
static void* g_defaultLogUserdata;

static void SDLCALL LogToFile(void* p_userdata, int p_category, SDL_LogPriority p_priority, const char* p_message)
{
	if (g_logFile) {
		fprintf(g_logFile, "[%llu] %s\n", (unsigned long long) SDL_GetTicks(), p_message);
		fflush(g_logFile);
	}
	if (g_defaultLogOutput) {
		g_defaultLogOutput(g_defaultLogUserdata, p_category, p_priority, p_message);
	}
}

static void OpenLogFile(int p_argc, char** p_argv)
{
	const char* env = SDL_getenv("RACERS_LOG");
	bool wanted = env && *env && SDL_strcmp(env, "0") != 0;
	for (int i = 1; i < p_argc; i++) {
		wanted = wanted || SDL_strcmp(p_argv[i], "--log") == 0;
	}
	if (!wanted) {
		return;
	}
	char path[1024];
	if (env && *env && SDL_strcmp(env, "1") != 0 && SDL_strcmp(env, "0") != 0) {
		SDL_strlcpy(path, env, sizeof(path));
	}
	else {
		MiniwinUserFilePath("LEGORacers.log", path, sizeof(path));
	}
	g_logFile = fopen(path, "w");
	if (g_logFile) {
		SDL_GetLogOutputFunction(&g_defaultLogOutput, &g_defaultLogUserdata);
		SDL_SetLogOutputFunction(LogToFile, nullptr);
	}
}
#endif

SDL_AppResult SDL_AppInit(void** appstate, int argc, char** argv)
{
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
	OpenLogFile(argc, argv);
#endif
	// The game thread owns the GL context; without async dispatch, macOS CGL context
	// updates block the swapping thread until the main thread runs, which shows up as
	// random multi-hundred-ms frame stalls.
	SDL_SetHint(SDL_HINT_MAC_OPENGL_ASYNC_DISPATCH, "1");

	// Touch is handled explicitly by the miniwin touch layer: SDL must not synthesize
	// mouse events from fingers (menus get deliberate tap-to-click instead) nor
	// fingers from the mouse — except under RACERS_TOUCH=1, which turns the desktop
	// mouse into a test finger so the touch path can be exercised without a
	// touchscreen.
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	const char* touchDebug = SDL_getenv("RACERS_TOUCH");
	SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, touchDebug && SDL_atoi(touchDebug) ? "1" : "0");

	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD | SDL_INIT_HAPTIC | SDL_INIT_EVENTS)) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init failed: %s", SDL_GetError());
		return SDL_APP_FAILURE;
	}

	// [library:input] Gamepad slots 1-4 (hot-plug, local multiplayer).
	MiniwinGamepad_Init();

	// Saved so the in-game renderer switch can relaunch with a different --renderer.
	MiniwinApp_SetCommandLine(argc, argv);

	// Portable arguments are consumed here; everything else is passed through to
	// LegoRacers::ParseArguments untouched.
	bool rendererFromCli = false;
	g_commandLine[0] = '\0';

#ifdef __APPLE__
	// [library:filesystem] LegoRacers4K macOS .app: a double-click (no --path) plays the HD
	// version from the "LEGO Racers 4K Data" folder next to the app (the app itself is
	// sealed by its code signature, so the data can't live inside it).
	{
		bool hasPath = false;
		for (int i = 1; i < argc; i++) {
			hasPath = hasPath || SDL_strcmp(argv[i], "--path") == 0;
		}
		char data[1024];
		if (!hasPath && MacBundleDataDir(data, sizeof(data))) {
			char dir[1200];
			SDL_snprintf(dir, sizeof(dir), "%sapproved", data);
			if (!SDL_getenv("RACERS_HD_DIR")) {
				SDL_setenv_unsafe("RACERS_HD_DIR", dir, 1);
			}
			SDL_setenv_unsafe("RACERS_SEED_DIR", data, 1);
			SDL_snprintf(dir, sizeof(dir), "%soriginal", data);
			if (chdir(dir) != 0) {
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "app bundle: cannot enter '%s'", dir);
			}
			SDL_strlcpy(g_commandLine, "-novideo", sizeof(g_commandLine));
		}
	}
#elif !defined(__EMSCRIPTEN__)
	// [library:filesystem] LegoRacers4K: a double-click (no --path) plays the HD version, so
	// the install needs no launcher scripts. With no LEGO.JAM in the working folder, the game
	// data is looked for next to the exe: "LEGO Racers 4K Data" (original/ + approved/, the
	// release layout, as on macOS) or ../LegoRacersArt (the art checkout beside the install).
	{
		bool hasPath = false;
		for (int i = 1; i < argc; i++) {
			hasPath = hasPath || SDL_strcmp(argv[i], "--path") == 0;
		}
		char data[1024];
		if (!hasPath && FindDesktopDataDir(data, sizeof(data))) {
			char dir[1200];
			SDL_snprintf(dir, sizeof(dir), "%sapproved", data);
			if (!SDL_getenv("RACERS_HD_DIR")) {
				SDL_setenv_unsafe("RACERS_HD_DIR", dir, 1);
			}
			SDL_snprintf(dir, sizeof(dir), "%soriginal", data);
#ifdef _WIN32
			if (_chdir(dir) != 0) {
#else
			if (chdir(dir) != 0) {
#endif
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "game data: cannot enter '%s'", dir);
			}
			else {
				SDL_Log("Game data: %s (HD: %s)", dir, SDL_getenv("RACERS_HD_DIR"));
			}
			SDL_strlcpy(g_commandLine, "-novideo", sizeof(g_commandLine));
		}
	}
#endif
	for (int i = 1; i < argc; i++) {
		if (SDL_strcmp(argv[i], "--help") == 0) {
			DisplayArgumentHelp();
			return SDL_APP_SUCCESS;
		}
		if (SDL_strcmp(argv[i], "--language") == 0 && i + 1 < argc) {
			MiniwinSetRegistryLangId((DWORD) SDL_atoi(argv[i + 1]));
			i++;
			continue;
		}
		if (SDL_strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
			if (SDL_strcmp(argv[i + 1], "original") == 0) {
				MiniwinSetRenderResolution(MINIWIN_RESOLUTION_ORIGINAL);
			}
			else {
				MiniwinSetRenderResolution(MINIWIN_RESOLUTION_NATIVE);
			}
			i++;
			continue;
		}
		if (SDL_strcmp(argv[i], "--widescreen") == 0 && i + 1 < argc) {
			MiniwinSetWidescreen(SDL_strcmp(argv[i + 1], "off") != 0);
			i++;
			continue;
		}
		if (SDL_strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
			if (SDL_strcmp(argv[i + 1], "stretch") == 0) {
				MiniwinSetScaleMode(MINIWIN_SCALE_STRETCH);
			}
			else {
				MiniwinSetScaleMode(MINIWIN_SCALE_LETTERBOX);
			}
			i++;
			continue;
		}
		if (SDL_strcmp(argv[i], "--renderer") == 0 && i + 1 < argc) {
#ifdef __EMSCRIPTEN__
			// Single renderer on web (WebGL2), nothing to switch to; ignore it (persisting a
			// desktop backend would just warn on every later launch).
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "--renderer ignored on web (single WebGL2 renderer)");
			i++;
			continue;
#else
			MiniwinBackendId backend;
			if (!MiniwinBackendFromName(argv[i + 1], &backend)) {
				SDL_LogError(
					SDL_LOG_CATEGORY_APPLICATION,
					"--renderer: unknown renderer '%s' (use sdlgpu, opengl3, or opengles3)",
					argv[i + 1]
				);
				return SDL_APP_FAILURE;
			}
			// An explicit --renderer is authoritative and sticks: persist it as the saved
			// preference so a later plain launch (and the in-game menu) follow this choice.
			MiniwinSetBackend(backend);
			MiniwinBackendSavePref(backend);
			rendererFromCli = true;
			i++;
			continue;
#endif
		}
		if (SDL_strcmp(argv[i], "--log") == 0) {
			continue; // handled by OpenLogFile
		}
		if (SDL_strcmp(argv[i], "--nohd") == 0) {
			// [library:hd] Use the original textures even when an HD folder is present.
			SDL_setenv_unsafe("RACERS_NO_HD", "1", 1);
			continue;
		}
		if (SDL_strcmp(argv[i], "--hd") == 0 && i + 1 < argc) {
			// [library:hd] Folder of HD replacement PNGs (default: HD next to the game data).
			SDL_setenv_unsafe("RACERS_HD_DIR", argv[i + 1], 1);
			i++;
			continue;
		}
		if (SDL_strcmp(argv[i], "--path") == 0 && i + 1 < argc) {
#if defined(__EMSCRIPTEN__)
			// Web data lives at a fixed mount (/racers), resolved by basename regardless of cwd;
			// nothing to chdir into, so ignore it.
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "--path ignored on web (data streamed from a fixed mount)");
#elif defined(_WIN32)
			_chdir(argv[i + 1]);
#else
			if (chdir(argv[i + 1]) != 0) {
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "--path: cannot enter '%s'", argv[i + 1]);
			}
#endif
			i++;
			continue;
		}

		if (g_commandLine[0]) {
			SDL_strlcat(g_commandLine, " ", sizeof(g_commandLine));
		}
		SDL_strlcat(g_commandLine, argv[i], sizeof(g_commandLine));
	}

#ifdef __EMSCRIPTEN__
	// The browser cannot be forced into true fullscreen without a user gesture, and the game
	// defaults to fullscreen (the intro movies and the display both request it). Always run
	// windowed on the web so nothing goes fullscreen unprompted; a later Alt+Enter (a user
	// gesture) can still opt in. -window also makes VideoPlayer's WantsFullscreen() false.
	if (!SDL_strstr(g_commandLine, "-window")) {
		if (g_commandLine[0]) {
			SDL_strlcat(g_commandLine, " ", sizeof(g_commandLine));
		}
		SDL_strlcat(g_commandLine, "-window", sizeof(g_commandLine));
	}
#endif

	// With no explicit --renderer, honor the renderer chosen in a previous session's
	// in-game menu (persisted on switch), read before the window is created.
	if (!rendererFromCli) {
		MiniwinBackendId saved;
		if (MiniwinBackendLoadPref(&saved)) {
			MiniwinSetBackend(saved);
		}
	}

#ifdef __EMSCRIPTEN__
	// Mount streamed game data (WASMFS fetch) + persistent user data (OPFS) before the game
	// starts opening files.
	Racers_SetupWebFilesystem();

	// Keep the game from ever exiting the user's browser fullscreen.
	DisableBrowserFullscreenExit();
#endif

	// [library:hd] LegoRacers4K: the saved Options > Font choice.
	GameSettings_Load();

	CoInitialize(0);

	g_hInstance = reinterpret_cast<HINSTANCE>(1);
	g_hPrevInstance = NULL;
	SplitCommand();

	SDL_SetAtomicInt(&g_gameThreadDone, 0);
	SDL_SetAtomicInt(&g_gameResult, 0);

#ifdef __EMSCRIPTEN__
	// On the web the game runs on THIS thread — the proxied main thread, which owns the
	// OffscreenCanvas under PROXY_TO_PTHREAD, so WebGL works. Run() is a blocking loop;
	// asyncify lets its SDL_GL_SwapWindow/SDL_Delay yield to the browser each frame (present +
	// event processing), keeping it responsive without a separate game thread.
	//
	// The loop returns only when the user quits. Returning into SDL's cooperative EXIT_RUNTIME
	// teardown does not actually terminate here: PROXY_TO_PTHREAD and the still-running audio
	// device keep keepRuntimeAlive() true, so the module is left alive but idle (a frozen canvas),
	// and a browser tab cannot close itself anyway. Force the runtime down instead — this stops
	// the worker threads and unblocks the exit. Quit is a normal exit, so status 0.
	GameThread(nullptr);
	emscripten_force_exit(0);
	return SDL_APP_SUCCESS; // unreachable: emscripten_force_exit does not return
#else
	g_gameThread = SDL_CreateThread(GameThread, "GameThread", nullptr);
	if (!g_gameThread) {
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Unable to start game thread: %s", SDL_GetError());
		return SDL_APP_FAILURE;
	}

	return SDL_APP_CONTINUE;
#endif
}

// Synthetic input for automated testing: RACERS_AUTOKEY="ms:scancode[:holdMs],..."
// injects a key press of the given SDL scancode at each timestamp; the release
// follows holdMs later (default 80).
static void PumpAutoKeys()
{
	static const char* spec = getenv("RACERS_AUTOKEY");
	if (!spec || !spec[0]) {
		return;
	}

	struct AutoKey {
		Uint64 m_atMs;
		SDL_Scancode m_scancode;
		bool m_up;
	};
	static AutoKey keys[64];
	static int keyCount = 0;
	static int cursor = 0;
	static Uint64 startMs = 0;

	if (!startMs) {
		startMs = SDL_GetTicks();
		char buffer[512];
		SDL_strlcpy(buffer, spec, sizeof(buffer));

		char* savePtr = nullptr;
		for (char* entry = SDL_strtok_r(buffer, ",", &savePtr); entry && keyCount + 2 <= (int) SDL_arraysize(keys);
			 entry = SDL_strtok_r(nullptr, ",", &savePtr)) {
			char* colon = SDL_strchr(entry, ':');
			if (!colon) {
				continue;
			}
			*colon = '\0';

			Uint64 at = (Uint64) SDL_atoi(entry);
			Uint64 hold = 80;
			char* holdSep = SDL_strchr(colon + 1, ':');
			if (holdSep) {
				*holdSep = '\0';
				hold = (Uint64) SDL_atoi(holdSep + 1);
			}

			SDL_Scancode scancode = (SDL_Scancode) SDL_atoi(colon + 1);
			keys[keyCount].m_atMs = at;
			keys[keyCount].m_scancode = scancode;
			keys[keyCount].m_up = false;
			keyCount++;
			keys[keyCount].m_atMs = at + hold;
			keys[keyCount].m_scancode = scancode;
			keys[keyCount].m_up = true;
			keyCount++;
		}

		// Overlapping holds queue their releases out of order; the drain below needs
		// ascending timestamps.
		for (int i = 1; i < keyCount; i++) {
			AutoKey pending = keys[i];
			int j = i - 1;
			for (; j >= 0 && keys[j].m_atMs > pending.m_atMs; j--) {
				keys[j + 1] = keys[j];
			}
			keys[j + 1] = pending;
		}
	}

	static SDL_Keymod heldMods = SDL_KMOD_NONE;

	Uint64 elapsed = SDL_GetTicks() - startMs;
	while (cursor < keyCount && keys[cursor].m_atMs <= elapsed) {
		SDL_Keymod mod = SDL_KMOD_NONE;
		switch (keys[cursor].m_scancode) {
		case SDL_SCANCODE_LALT:
			mod = SDL_KMOD_LALT;
			break;
		case SDL_SCANCODE_LCTRL:
			mod = SDL_KMOD_LCTRL;
			break;
		case SDL_SCANCODE_LSHIFT:
			mod = SDL_KMOD_LSHIFT;
			break;
		default:
			break;
		}
		if (keys[cursor].m_up) {
			heldMods = (SDL_Keymod) (heldMods & ~mod);
		}
		else {
			heldMods = (SDL_Keymod) (heldMods | mod);
		}

		SDL_Event event;
		SDL_zero(event);
		event.type = keys[cursor].m_up ? SDL_EVENT_KEY_UP : SDL_EVENT_KEY_DOWN;
		event.key.scancode = keys[cursor].m_scancode;
		event.key.key = SDL_GetKeyFromScancode(keys[cursor].m_scancode, 0, false);
		event.key.down = !keys[cursor].m_up;
		event.key.repeat = false;
		event.key.mod = heldMods;
		MiniwinApp_PushEvent(event);
		cursor++;
	}
}

// Scripted touch injection: RACERS_AUTOTOUCH="ms:verb:nx:ny[:finger],..." with verb
// d(own)/m(ove)/u(p) and window coordinates normalized to 0..1 — drives the miniwin
// touch layer end-to-end without a touchscreen (the companion of RACERS_AUTOKEY).
// Taps must be held across at least one game frame (~50 ms) to register: the race
// hooks poll edges once per frame.
static void PumpAutoTouch()
{
	static const char* spec = getenv("RACERS_AUTOTOUCH");
	if (!spec || !spec[0]) {
		return;
	}

	struct AutoTouch {
		Uint64 m_atMs;
		Uint32 m_type;
		float m_nx;
		float m_ny;
		SDL_FingerID m_fingerId;
	};
	static AutoTouch touches[128];
	static int touchCount = 0;
	static int cursor = 0;
	static Uint64 startMs = 0;

	if (!startMs) {
		startMs = SDL_GetTicks();
		char buffer[1024];
		SDL_strlcpy(buffer, spec, sizeof(buffer));

		char* savePtr = nullptr;
		for (char* entry = SDL_strtok_r(buffer, ",", &savePtr); entry && touchCount < (int) SDL_arraysize(touches);
			 entry = SDL_strtok_r(nullptr, ",", &savePtr)) {
			char* fields[5] = {};
			int fieldCount = 0;
			char* fieldSave = nullptr;
			for (char* field = SDL_strtok_r(entry, ":", &fieldSave); field && fieldCount < 5;
				 field = SDL_strtok_r(nullptr, ":", &fieldSave)) {
				fields[fieldCount++] = field;
			}
			if (fieldCount < 4) {
				continue;
			}
			Uint32 type;
			switch (fields[1][0]) {
			case 'd':
				type = SDL_EVENT_FINGER_DOWN;
				break;
			case 'm':
				type = SDL_EVENT_FINGER_MOTION;
				break;
			case 'u':
				type = SDL_EVENT_FINGER_UP;
				break;
			default:
				continue;
			}
			touches[touchCount].m_atMs = (Uint64) SDL_atoi(fields[0]);
			touches[touchCount].m_type = type;
			touches[touchCount].m_nx = (float) SDL_atof(fields[2]);
			touches[touchCount].m_ny = (float) SDL_atof(fields[3]);
			touches[touchCount].m_fingerId = fieldCount >= 5 ? (SDL_FingerID) SDL_atoi(fields[4]) : 1;
			touchCount++;
		}
	}

	Uint64 elapsed = SDL_GetTicks() - startMs;
	while (cursor < touchCount && touches[cursor].m_atMs <= elapsed) {
		SDL_WindowID windowId = 0;
		int windowCount = 0;
		SDL_Window** windows = SDL_GetWindows(&windowCount);
		if (windows && windowCount > 0) {
			windowId = SDL_GetWindowID(windows[0]);
		}
		SDL_free(windows);
		if (!windowId) {
			break; // window not up yet; retry next iterate without consuming
		}

		SDL_Event event;
		SDL_zero(event);
		event.type = touches[cursor].m_type;
		event.tfinger.touchID = MINIWIN_TOUCH_TEST_DEVICE;
		event.tfinger.fingerID = touches[cursor].m_fingerId;
		event.tfinger.x = touches[cursor].m_nx;
		event.tfinger.y = touches[cursor].m_ny;
		event.tfinger.pressure = 1.0f;
		event.tfinger.windowID = windowId;
		MiniwinApp_PushEvent(event);
		cursor++;
	}
}

SDL_AppResult SDL_AppIterate(void* appstate)
{
	if (SDL_GetAtomicInt(&g_gameThreadDone)) {
		return SDL_APP_SUCCESS;
	}

	PumpAutoKeys();
	PumpAutoTouch();
	PathProbe_Pump();
	SDL_Delay(1);
	return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event)
{
	// Stall correlation aid: window-server state changes, on when the watchdog is.
	static const char* watchdog = getenv("RACERS_WATCHDOG");
	if (watchdog && watchdog[0]) {
		switch (event->type) {
		case SDL_EVENT_WINDOW_OCCLUDED:
		case SDL_EVENT_WINDOW_EXPOSED:
		case SDL_EVENT_WINDOW_FOCUS_LOST:
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
		case SDL_EVENT_WINDOW_MOVED:
		case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
			SDL_Log("[window] event 0x%x at t=%llu", event->type, (unsigned long long) SDL_GetTicks());
			break;
		default:
			break;
		}
	}

	// [library:input] Gamepad hot-plug: slots are opened/closed on the main thread.
	MiniwinGamepad_HandleMainThreadEvent(*event);

	MiniwinApp_PushEvent(*event);
	return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void* appstate, SDL_AppResult result)
{
	if (g_gameThread) {
		// Ask the game to shut down and wait for the thread to finish. The game
		// thread's teardown marshals window operations back to this thread
		// (MiniwinApp_RunOnMainThread), so keep pumping while it winds down —
		// blocking outright deadlocks both sides.
		SDL_Event quitEvent;
		SDL_zero(quitEvent);
		quitEvent.type = SDL_EVENT_QUIT;
		MiniwinApp_PushEvent(quitEvent);

		while (!SDL_GetAtomicInt(&g_gameThreadDone)) {
			SDL_PumpEvents();
			SDL_Delay(5);
		}

		int status = 0;
		SDL_WaitThread(g_gameThread, &status);
		g_gameThread = nullptr;
	}

	MiniwinBackend_Shutdown();
	CoUninitialize();
}

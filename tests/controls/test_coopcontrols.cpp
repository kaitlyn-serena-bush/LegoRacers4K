// Unit tests for the controls.ini layer (LEGORacers/src/app/coopcontrols.cpp): key and pad
// names, saving bindings, giving pads to players (never one pad to two players) and which
// device each player races with. Run: ctest --test-dir build -R controls (or the
// racers_controls_tests binary directly). Each test starts from a fresh controls.ini.

#include "app/coopcontrols.h"
#include "input/inputdevice.h"
#include "input/inputmanager.h"
#include "input/joystickdevice.h"

#include <SDL3/SDL.h>
#include <miniwin/miniwinapp.h>
#include <stdio.h>
#include <string.h>

// The race binding asks the input manager for the pad's device object; only its (inline)
// sub type is read, so zeroed storage stands in for the real one.
alignas(16) static unsigned char g_fakeJoystick[sizeof(JoystickDevice)];
alignas(16) static unsigned char g_fakeManager[sizeof(InputManager)];

JoystickDevice* InputManager::FindJoystickByDeviceId(LegoS32 p_deviceId) const
{
	return p_deviceId >= 0 && p_deviceId < 4 ? reinterpret_cast<JoystickDevice*>(g_fakeJoystick) : NULL;
}

static int g_failures = 0;
static int g_checks = 0;
static const char* g_test = "";
static char g_iniPath[1024];

#define CHECK(cond)                                                                                                    \
	do {                                                                                                               \
		g_checks++;                                                                                                    \
		if (!(cond)) {                                                                                                 \
			g_failures++;                                                                                              \
			fprintf(stderr, "FAIL [%s] %s:%d: %s\n", g_test, __FILE__, __LINE__, #cond);                               \
		}                                                                                                              \
	} while (0)

#define CHECK_EQ(a, b)                                                                                                 \
	do {                                                                                                               \
		g_checks++;                                                                                                    \
		long long va = (long long) (a), vb = (long long) (b);                                                          \
		if (va != vb) {                                                                                                \
			g_failures++;                                                                                              \
			fprintf(stderr, "FAIL [%s] %s:%d: %s == %s (%lld vs %lld)\n", g_test, __FILE__, __LINE__, #a, #b, va, vb); \
		}                                                                                                              \
	} while (0)

#define CHECK_STR(a, b)                                                                                                \
	do {                                                                                                               \
		g_checks++;                                                                                                    \
		if (strcmp((a), (b)) != 0) {                                                                                   \
			g_failures++;                                                                                              \
			fprintf(stderr, "FAIL [%s] %s:%d: \"%s\" == \"%s\"\n", g_test, __FILE__, __LINE__, (a), (b));              \
		}                                                                                                              \
	} while (0)

static const LegoU32 c_button = InputDevice::c_sourceJoystickButton;
static const LegoU32 c_axis = InputDevice::c_sourceJoystickAxisButton;

static void ResetIni(const char* p_text = NULL)
{
	SDL_RemovePath(g_iniPath);
	if (p_text) {
		SDL_SaveFile(g_iniPath, p_text, SDL_strlen(p_text));
	}
	for (LegoU32 i = 0; i < c_coopMaxPlayers; i++) {
		CoopControls_SetSessionPreset(i, c_coopPresetNone);
	}
}

static char* ReadIni()
{
	size_t size = 0;
	char* text = static_cast<char*>(SDL_LoadFile(g_iniPath, &size));
	return text ? text : SDL_strdup("");
}

static int CountOccurrences(const char* p_text, const char* p_needle)
{
	int count = 0;
	for (const char* at = SDL_strstr(p_text, p_needle); at; at = SDL_strstr(at + 1, p_needle)) {
		count++;
	}
	return count;
}

// Lines of one ini section, "key = value\n" each, without comments.
static void SectionLines(const char* p_text, const char* p_section, char* p_out, size_t p_size)
{
	p_out[0] = '\0';
	char header[32];
	SDL_snprintf(header, sizeof(header), "[%s]", p_section);
	const char* at = SDL_strstr(p_text, header);
	if (!at) {
		return;
	}
	at = SDL_strchr(at, '\n');
	while (at && *at) {
		at++;
		const char* end = SDL_strchr(at, '\n');
		size_t length = end ? (size_t) (end - at) : SDL_strlen(at);
		if (length && at[0] == '[') {
			break;
		}
		if (length && at[0] != ';') {
			SDL_strlcat(p_out, "", p_size);
			size_t used = SDL_strlen(p_out);
			if (used + length + 2 < p_size) {
				SDL_memcpy(p_out + used, at, length);
				p_out[used + length] = '\n';
				p_out[used + length + 1] = '\0';
			}
		}
		at = end;
	}
}

static LegoU32 KeyEvent(const char* p_name)
{
	return InputDevice::c_sourceKeyboard | (LegoU32) MiniwinInput_DikFromKeyName(p_name);
}

// --- tests ------------------------------------------------------------------------------------

static void TestDefaultsWritten()
{
	g_test = "defaults";
	ResetIni();
	LegoU32 events[c_coopActionCount];
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1, events);
	char* text = ReadIni();
	CHECK(SDL_strstr(text, "[players]") != NULL);
	CHECK(SDL_strstr(text, "[keyboard4]") != NULL);
	SDL_free(text);

	CHECK_EQ(events[c_coopActionLeft], KeyEvent("Left"));
	CHECK_EQ(events[c_coopActionAccelerate], KeyEvent("Up"));
	CHECK_EQ(events[c_coopActionBrake], KeyEvent("Down"));
	CHECK_EQ(events[c_coopActionPowerup], KeyEvent("Space"));
	CHECK_EQ(events[c_coopActionCamera], KeyEvent("Tab"));
	CHECK_EQ(events[c_coopActionHud], KeyEvent("Left Alt"));
	CHECK_EQ(events[c_coopActionSlide], KeyEvent("Left Shift"));
	CHECK_EQ(events[c_coopActionLookback], KeyEvent("Left Ctrl"));

	CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + 1, events);
	CHECK_EQ(events[c_coopActionLeft], KeyEvent("Keypad 4"));
	CHECK_EQ(events[c_coopActionRight], KeyEvent("Keypad 6"));
	CHECK_EQ(events[c_coopActionAccelerate], KeyEvent("Keypad 8"));
	CHECK_EQ(events[c_coopActionBrake], KeyEvent("Keypad 5"));
	CHECK_EQ(events[c_coopActionPowerup], KeyEvent("Keypad Enter"));
	CHECK_EQ(events[c_coopActionCamera], KeyEvent("Keypad 7"));
	CHECK_EQ(events[c_coopActionHud], KeyEvent("Keypad 9"));
	CHECK_EQ(events[c_coopActionSlide], KeyEvent("Keypad 0"));
	CHECK_EQ(events[c_coopActionLookback], KeyEvent("Keypad +"));

	// Players 3 and 4 have no keys by default (they use gamepads).
	for (LegoS32 set = 2; set < 4; set++) {
		CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + set, events);
		for (LegoS32 i = 0; i < c_coopActionCount; i++) {
			CHECK_EQ(events[i], 0);
		}
	}

	// Default pad: RT accelerates, LT power slides, A uses the power-up, B brakes;
	// steering falls back to the left stick as buttons.
	CoopControls_GetPresetEvents(c_coopPresetGamepad1, events);
	CHECK_EQ(events[c_coopActionAccelerate], c_axis | 4);
	CHECK_EQ(events[c_coopActionSlide], c_axis | 10);
	CHECK_EQ(events[c_coopActionPowerup], c_button | 0);
	CHECK_EQ(events[c_coopActionBrake], c_button | 1);
	CHECK_EQ(events[c_coopActionLeft], c_axis | 1);
	CHECK_EQ(events[c_coopActionRight], c_axis | 0);
	CHECK_EQ(events[c_coopActionCamera], c_button | 3);
	CHECK_EQ(events[c_coopActionLookback], c_button | 9);
}

static void TestPadNames()
{
	g_test = "pad names";
	ResetIni();
	struct {
		const char* m_name;
		LegoU32 m_event;
	} c_cases[] = {
		{"A", c_button | 0},         {"B", c_button | 1},         {"X", c_button | 2},
		{"Y", c_button | 3},         {"Back", c_button | 4},      {"Guide", c_button | 5},
		{"Start", c_button | 6},     {"LS", c_button | 7},        {"RS", c_button | 8},
		{"LB", c_button | 9},        {"RB", c_button | 10},       {"StickRight", c_axis | 0},
		{"StickLeft", c_axis | 1},   {"StickDown", c_axis | 2},   {"StickUp", c_axis | 3},
		{"RT", c_axis | 4},          {"RStickRight", c_axis | 6}, {"RStickLeft", c_axis | 7},
		{"RStickDown", c_axis | 8},  {"RStickUp", c_axis | 9},    {"LT", c_axis | 10},
		{"Button15", c_button | 15}, {"Axis11", c_axis | 11},
	};
	for (size_t i = 0; i < SDL_arraysize(c_cases); i++) {
		char name[24];
		CoopControls_GetPadEventName(c_cases[i].m_event, name, sizeof(name));
		CHECK_STR(name, c_cases[i].m_name);

		// Saved and read back through controls.ini.
		CoopControls_SetPadEvent(0, c_coopActionPowerup, c_cases[i].m_event);
		LegoU32 events[c_coopActionCount];
		CoopControls_GetPresetEvents(c_coopPresetGamepad1, events);
		CHECK_EQ(events[c_coopActionPowerup], c_cases[i].m_event);
	}

	char name[24];
	CoopControls_GetPadEventName(InputDevice::c_sourceKeyboard | 0x1e, name, sizeof(name));
	CHECK_STR(name, "none");
}

static void TestPadNameAliasesAndJunk()
{
	g_test = "pad aliases";
	ResetIni("[gamepad1]\npowerup = select\ncamera = rt\nhud = bogus\nslide = none\nlookback =   lb  ; comment\n");
	LegoU32 events[c_coopActionCount];
	CoopControls_GetPresetEvents(c_coopPresetGamepad1, events);
	CHECK_EQ(events[c_coopActionPowerup], c_button | 4); // Select = Back, any case
	CHECK_EQ(events[c_coopActionCamera], c_axis | 4);
	CHECK_EQ(events[c_coopActionHud], 0); // unknown name: unbound, not a crash
	CHECK_EQ(events[c_coopActionSlide], 0);
	CHECK_EQ(events[c_coopActionLookback], c_button | 9);
	// Unset actions in [gamepad1] come from [gamepad].
	CHECK_EQ(events[c_coopActionAccelerate], c_axis | 4);
}

static void TestPadEventPerPad()
{
	g_test = "per-pad bindings";
	ResetIni();
	CoopControls_SetPadEvent(1, c_coopActionAccelerate, c_axis | 4); // pad 2: RT accelerates
	CoopControls_SetPadEvent(1, c_coopActionBrake, c_axis | 10);     // pad 2: LT brakes

	LegoU32 pad1[c_coopActionCount];
	LegoU32 pad2[c_coopActionCount];
	CoopControls_GetPresetEvents(c_coopPresetGamepad1, pad1);
	CoopControls_GetPresetEvents(c_coopPresetGamepad1 + 1, pad2);
	CHECK_EQ(pad1[c_coopActionAccelerate], c_axis | 4);
	CHECK_EQ(pad1[c_coopActionBrake], c_button | 1);
	CHECK_EQ(pad2[c_coopActionAccelerate], c_axis | 4);
	CHECK_EQ(pad2[c_coopActionBrake], c_axis | 10);

	char* text = ReadIni();
	char lines[512];
	SectionLines(text, "gamepad2", lines, sizeof(lines));
	CHECK_STR(lines, "brake = LT\naccelerate = RT\n");
	CHECK_EQ(CountOccurrences(text, "[gamepad2]"), 1);
	CHECK(SDL_strstr(text, "\n[gamepad1]") == NULL);
	// The rest of the file, comments included, is kept.
	CHECK(SDL_strstr(text, "; Keyboard sets use SDL key names") != NULL);
	SDL_free(text);

	// Rebinding replaces the line instead of adding another.
	CoopControls_SetPadEvent(1, c_coopActionAccelerate, c_button | 2);
	text = ReadIni();
	SectionLines(text, "gamepad2", lines, sizeof(lines));
	CHECK_STR(lines, "brake = LT\naccelerate = X\n");
	SDL_free(text);

	// Out of range: nothing written.
	CoopControls_SetPadEvent(4, c_coopActionAccelerate, c_button | 3);
	CoopControls_SetPadEvent(0, c_coopActionCount, c_button | 3);
	text = ReadIni();
	CHECK(SDL_strstr(text, "\n[gamepad5]") == NULL);
	CHECK(SDL_strstr(text, "\n[gamepad1]") == NULL);
	SDL_free(text);
}

static void TestKeyboardEvents()
{
	g_test = "keyboard bindings";
	ResetIni();
	for (LegoS32 set = 0; set < 4; set++) {
		CoopControls_SetKeyboardEvent(set, c_coopActionCamera, KeyEvent("Right Shift"));
	}
	CoopControls_SetKeyboardEvent(2, c_coopActionLeft, KeyEvent("Keypad 1"));
	CoopControls_SetKeyboardEvent(2, c_coopActionLeft, KeyEvent("F")); // rebind same row

	for (LegoS32 set = 0; set < 4; set++) {
		LegoU32 events[c_coopActionCount];
		CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + set, events);
		CHECK_EQ(events[c_coopActionCamera], KeyEvent("Right Shift"));
	}
	LegoU32 events[c_coopActionCount];
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + 2, events);
	CHECK_EQ(events[c_coopActionLeft], KeyEvent("F"));
	CHECK_EQ(events[c_coopActionRight], 0); // untouched rows keep their (no) keys

	char* text = ReadIni();
	char lines[512];
	SectionLines(text, "keyboard3", lines, sizeof(lines));
	CHECK_EQ(CountOccurrences(lines, "left ="), 1);
	CHECK_EQ(CountOccurrences(lines, "\n"), 9);
	SDL_free(text);

	// Only keyboard events are saved as keys.
	CoopControls_SetKeyboardEvent(0, c_coopActionHud, c_button | 3);
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1, events);
	CHECK_EQ(events[c_coopActionHud], 0);
}

static void TestMissingSectionAppended()
{
	g_test = "missing sections";
	ResetIni("; my own file\n[players]\nplayer1 = keyboard1\n");
	CoopControls_SetKeyboardEvent(3, c_coopActionSlide, KeyEvent("B"));
	CoopControls_AssignPad(1, 0);
	char* text = ReadIni();
	CHECK(SDL_strstr(text, "; my own file\n[players]\n") != NULL);
	char lines[256];
	SectionLines(text, "keyboard4", lines, sizeof(lines));
	CHECK_STR(lines, "slide = B\n");
	SectionLines(text, "players", lines, sizeof(lines));
	CHECK_STR(lines, "player2 = gamepad1\nplayer1 = keyboard1\n");
	SDL_free(text);
}

static void Resolve(LegoU32 p_player, int p_mask, LegoS32* p_pad, LegoS32* p_set)
{
	CoopControls_ResolveDevice(p_player, p_mask, p_pad, p_set);
}

static void TestAutoDevices()
{
	g_test = "auto devices";
	ResetIni();
	LegoS32 pad, set;
	for (int mask = 0; mask < 16; mask++) {
		for (LegoU32 player = 0; player < 4; player++) {
			Resolve(player, mask, &pad, &set);
			if (mask & (1 << player)) {
				CHECK_EQ(pad, player);
				CHECK_EQ(set, -1);
			}
			else {
				CHECK_EQ(pad, -1);
				CHECK_EQ(set, player);
			}
		}
	}
	Resolve(4, 15, &pad, &set);
	CHECK_EQ(pad, -1);
	CHECK_EQ(set, -1);
}

// Whatever [players] says and whichever pads are plugged in: no pad drives two players, no
// keyboard set drives two players, and every player gets exactly one device.
static void CheckNoOverlap(const char* p_label)
{
	for (int mask = 0; mask < 16; mask++) {
		int padOwner[4] = {-1, -1, -1, -1};
		int setOwner[4] = {-1, -1, -1, -1};
		for (LegoU32 player = 0; player < 4; player++) {
			LegoS32 pad, set;
			Resolve(player, mask, &pad, &set);
			CHECK((pad >= 0) != (set >= 0));
			if (pad >= 0) {
				CHECK(mask & (1 << pad)); // only plugged-in pads
				if (padOwner[pad] >= 0) {
					fprintf(
						stderr,
						"  %s: pad %d shared by players %d and %u (mask %d)\n",
						p_label,
						pad + 1,
						padOwner[pad] + 1,
						player + 1,
						mask
					);
				}
				CHECK(padOwner[pad] < 0);
				padOwner[pad] = (int) player;
			}
			if (set >= 0) {
				CHECK(setOwner[set] < 0);
				setOwner[set] = (int) player;
			}
		}
	}
}

static void TestAssignPadMovesOthers()
{
	g_test = "assign pad";
	ResetIni();
	// Player 1 binds a button on pad 2: pad 2 is player 1's, player 2 (who had it on auto)
	// goes to keyboard set 2.
	CoopControls_AssignPad(0, 1);
	CHECK_EQ(CoopControls_GetPlayerPad(0), 1);
	CHECK_EQ(CoopControls_GetPlayerPad(0, TRUE), 1);
	CHECK_EQ(CoopControls_GetPlayerPad(1), -1);
	LegoS32 pad, set;
	Resolve(0, 0x3, &pad, &set);
	CHECK_EQ(pad, 1);
	Resolve(1, 0x3, &pad, &set);
	CHECK_EQ(pad, -1);
	CHECK_EQ(set, 1);
	CheckNoOverlap("after player1 -> pad2");

	// Player 2 now binds on pad 1 (player 1's auto pad, unused): pad 1 is player 2's.
	CoopControls_AssignPad(1, 0);
	Resolve(1, 0x3, &pad, &set);
	CHECK_EQ(pad, 0);
	Resolve(0, 0x3, &pad, &set);
	CHECK_EQ(pad, 1);
	CheckNoOverlap("after player2 -> pad1");

	// Player 3 takes pad 1 from player 2: player 2 back to keyboard set 2.
	CoopControls_AssignPad(2, 0);
	Resolve(2, 0xf, &pad, &set);
	CHECK_EQ(pad, 0);
	Resolve(1, 0xf, &pad, &set);
	CHECK_EQ(set, 1);
	CheckNoOverlap("after player3 -> pad1");

	// Re-assigning the same pad to the same player changes nothing.
	char* before = ReadIni();
	CoopControls_AssignPad(2, 0);
	char* after = ReadIni();
	CHECK_STR(before, after);
	SDL_free(before);
	SDL_free(after);

	// Out of range is ignored.
	CoopControls_AssignPad(4, 0);
	CoopControls_AssignPad(0, 4);
	CoopControls_AssignPad(0, -1);
	Resolve(0, 0xf, &pad, &set);
	CHECK_EQ(pad, 1);
}

static void TestHandEditedPlayers()
{
	g_test = "hand-edited [players]";
	const char* c_cases[] = {
		"[players]\nplayer1 = gamepad1\nplayer2 = gamepad1\nplayer3 = gamepad1\nplayer4 = gamepad1\n",
		"[players]\nplayer1 = gamepad2\nplayer2 = auto\nplayer3 = gamepad2\nplayer4 = auto\n",
		"[players]\nplayer1 = keyboard1\nplayer2 = gamepad1\nplayer3 = auto\nplayer4 = gamepad3\n",
		"[players]\nplayer1 = GAMEPAD4\nplayer2 = Gamepad4\nplayer3 = nonsense\nplayer4 = gamepad44\n",
		"[players]\nplayer1 = gamepad3\nplayer2 = gamepad4\nplayer3 = gamepad1\nplayer4 = gamepad2\n",
	};
	for (size_t i = 0; i < SDL_arraysize(c_cases); i++) {
		ResetIni(c_cases[i]);
		CheckNoOverlap(c_cases[i]);
	}

	// The lower-numbered player keeps a pad named twice.
	ResetIni(c_cases[0]);
	LegoS32 pad, set;
	Resolve(0, 0x1, &pad, &set);
	CHECK_EQ(pad, 0);
	Resolve(3, 0x1, &pad, &set);
	CHECK_EQ(set, 3);

	// "gamepad44" is not gamepad 4 (unknown device: auto).
	ResetIni(c_cases[3]);
	Resolve(3, 0x8, &pad, &set);
	CHECK_EQ(pad, -1); // pad 4 is player 1's
	CHECK_EQ(set, 3);
	Resolve(0, 0x8, &pad, &set);
	CHECK_EQ(pad, 3);
}

static void TestUnpluggedNamedPad()
{
	g_test = "unplugged pad";
	ResetIni("[players]\nplayer1 = gamepad3\n");
	LegoS32 pad, set;
	Resolve(0, 0x3, &pad, &set); // pad 3 not plugged in: keyboard set 1, not a dead pad
	CHECK_EQ(pad, -1);
	CHECK_EQ(set, 0);
	Resolve(0, 0x4, &pad, &set);
	CHECK_EQ(pad, 2);
	// Player 3's own pad is claimed by player 1, plugged in or not.
	Resolve(2, 0x7, &pad, &set);
	CHECK_EQ(pad, -1);
	CHECK_EQ(set, 2);
	// Shown on the Player Controls screen as player 1's pad even while unplugged.
	CHECK_EQ(CoopControls_GetPlayerPad(0, TRUE), 2);
	CHECK_EQ(CoopControls_GetPlayerPad(2), -1);
}

static void TestSessionPresets()
{
	g_test = "session presets";
	ResetIni("[players]\nplayer1 = gamepad1\nplayer2 = gamepad2\n");
	// Joined on the pick screen: player 1 with keyboard set 3, player 2 with pad 1.
	CoopControls_SetSessionPreset(0, c_coopPresetKeyboard1 + 2);
	CoopControls_SetSessionPreset(1, c_coopPresetGamepad1);
	LegoS32 pad, set;
	Resolve(0, 0x3, &pad, &set);
	CHECK_EQ(pad, -1);
	CHECK_EQ(set, 2);
	Resolve(1, 0x3, &pad, &set);
	CHECK_EQ(pad, 0);
	CoopControls_SetSessionPreset(0, c_coopPresetNone);
	Resolve(0, 0x3, &pad, &set);
	CHECK_EQ(pad, 0);
	CoopControls_SetSessionPreset(1, c_coopPresetNone);
}

static void TestRaceBinding()
{
	g_test = "race binding";
	ResetIni("[players]\nplayer1 = keyboard1\nplayer2 = gamepad1\n[gamepad1]\naccelerate = RT\nbrake = LT\n");
	InputManager* manager = reinterpret_cast<InputManager*>(g_fakeManager);
	InputBindingState::Entry entry;

	// No pads plugged in (this test attaches none): player 2 falls back to keyboard set 2.
	CoopControls_GetBinding(manager, 1, &entry);
	CHECK_EQ(entry.m_deviceType, DIDEVTYPE_KEYBOARD);
	CHECK_EQ(entry.m_events[c_coopActionAccelerate], KeyEvent("Keypad 8"));

	// Joined with pad 1 on the pick screen: the pad, with its own [gamepad1] bindings.
	CoopControls_SetSessionPreset(1, c_coopPresetGamepad1);
	CHECK(CoopControls_GetBinding(manager, 1, &entry));
	CHECK_EQ(entry.m_deviceType, DIDEVTYPE_JOYSTICK);
	CHECK_EQ(entry.m_deviceId, 0);
	CHECK_EQ(entry.m_events[c_coopActionAccelerate], c_axis | 4);
	CHECK_EQ(entry.m_events[c_coopActionBrake], c_axis | 10);
	CHECK_EQ(entry.m_events[c_coopActionPowerup], c_button | 0);
	CHECK_EQ(entry.m_events[c_coopActionLeft], 0); // analog stick steers in the race
	CoopControls_SetSessionPreset(1, c_coopPresetNone);

	CoopControls_GetBinding(manager, 0, &entry);
	CHECK_EQ(entry.m_deviceType, DIDEVTYPE_KEYBOARD);
	CHECK_EQ(entry.m_events[c_coopActionAccelerate], KeyEvent("Up"));

	CHECK(!CoopControls_GetBinding(manager, 4, &entry));
}

static void TestLegends()
{
	g_test = "legends";
	ResetIni("[gamepad2]\naccelerate = rt\n");
	char text[160];
	CoopControls_GetActionName(c_coopPresetGamepad1 + 1, c_coopActionAccelerate, text, sizeof(text));
	CHECK_STR(text, "RT");
	CoopControls_GetActionName(c_coopPresetGamepad1, c_coopActionPowerup, text, sizeof(text));
	CHECK_STR(text, "A");
	CoopControls_GetActionName(c_coopPresetGamepad1, c_coopActionSlide, text, sizeof(text));
	CHECK_STR(text, "LT");
	CoopControls_GetActionName(c_coopPresetKeyboard1, c_coopActionCamera, text, sizeof(text));
	CHECK_STR(text, "TAB");
	CoopControls_DescribePreset(c_coopPresetGamepad1 + 1, text, sizeof(text));
	CHECK(SDL_strstr(text, "GO RT") != NULL);
}

// controls.ini files from before 2026-11-30 still list the old pad defaults; they switch to the
// new ones (RT accelerate, LT slide, A power-up) unless the player changed that block.
static const char* const c_oldDefaultFile =
	"; LEGO Racers - controls for Versus races (2 to 4 players, split screen)\n"
	";\n"
	"; Player N uses gamepad N when it is plugged in, otherwise keyboard set N.\n"
	"; Gamepads can be plugged in or out at any time; the first pad becomes gamepad 1,\n"
	"; and a pad that is unplugged frees its number for the next one.\n"
	";\n"
	"[players]\n"
	"player1 = auto\n"
	"player2 = keyboard2\n"
	"\n"
	"; Steering always works with the left stick (analog) and the D-pad.\n"
	"; RT also presses A and LT also presses B (when A / B are bound). Start pauses the race.\n"
	"[gamepad]\n"
	"left = none\n"
	"right = none\n"
	"accelerate = A\n"
	"brake = B\n"
	"powerup = X\n"
	"camera = Y\n"
	"hud = Back\n"
	"slide = RB\n"
	"lookback = LB\n"
	"\n"
	"[keyboard1]\n"
	"accelerate = W\n";

static void TestOldDefaultsMigrated()
{
	g_test = "old defaults migrated";
	ResetIni(c_oldDefaultFile);
	LegoU32 events[c_coopActionCount];
	CoopControls_GetPresetEvents(c_coopPresetGamepad1, events);
	CHECK_EQ(events[c_coopActionAccelerate], c_axis | 4);
	CHECK_EQ(events[c_coopActionSlide], c_axis | 10);
	CHECK_EQ(events[c_coopActionPowerup], c_button | 0);
	char* text = ReadIni();
	char lines[512];
	SectionLines(text, "gamepad", lines, sizeof(lines));
	CHECK_STR(
		lines,
		"left = none\nright = none\naccelerate = RT\nbrake = B\npowerup = A\ncamera = Y\nhud = Back\nslide = "
		"LT\nlookback = LB\n"
	);
	CHECK(SDL_strstr(text, "RT also presses A") == NULL);
	CHECK(SDL_strstr(text, "Keyboard set 1 always drives player 1") != NULL);
	// Everything else is kept as the player left it.
	CHECK(SDL_strstr(text, "player2 = keyboard2\n") != NULL);
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1, events);
	CHECK_EQ(events[c_coopActionAccelerate], KeyEvent("W"));
	SDL_free(text);

	// Read again: nothing changes the second time.
	CoopControls_GetPresetEvents(c_coopPresetGamepad1, events);
	text = ReadIni();
	CHECK_EQ(CountOccurrences(text, "accelerate = RT"), 1);
	SDL_free(text);

	// A [gamepad] block the player edited is left alone.
	ResetIni("[gamepad]\nleft = none\nright = none\naccelerate = A\nbrake = B\npowerup = X\ncamera = Y\nhud = "
			 "Back\nslide = RS\nlookback = LB\n");
	CoopControls_GetPresetEvents(c_coopPresetGamepad1, events);
	CHECK_EQ(events[c_coopActionAccelerate], c_button | 0);
	CHECK_EQ(events[c_coopActionSlide], c_button | 8);
}

// controls.ini files from before the 2026-11-30 keyboard defaults: keys still on an old default
// move to the new default once and keys the player changed stay (sets 3 and 4 are emptied
// outright); later edits are never undone.
static void TestOldKeyboardDefaultsMigrated()
{
	g_test = "old keyboard defaults migrated";
	ResetIni(
		"; LEGO Racers - race controls\n"
		"; Esc pauses the race.\n"
		"[keyboard1]\n"
		"left = Left\nright = Right\naccelerate = Up\nbrake = Down\npowerup = Return\n"
		"camera = Right Ctrl\nhud = M\nslide = Space\nlookback = Right Alt\n"
		"\n"
		"[keyboard2]\n"
		"left = A\nright = D\naccelerate = W\nbrake = S\npowerup = Left Alt\n"
		"camera = Q\nhud = E\nslide = Left Shift\nlookback = F\n" // F: the player's own key
		"\n"
		"[keyboard3]\n"
		"left = 9\nright = L\naccelerate = 0\nbrake = K\npowerup = O\n"
		"camera = 9\nhud = 0\nslide = U\nlookback = P\n"
		"\n"
		"[keyboard4]\n"
		"left = Keypad 4\nright = Keypad 6\naccelerate = Keypad 8\nbrake = Keypad 5\npowerup = Keypad 0\n"
		"camera = Keypad /\nhud = Keypad *\nslide = Keypad Enter\nlookback = Keypad 7\n"
	);
	LegoU32 events[c_coopActionCount];
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1, events);
	CHECK_EQ(events[c_coopActionPowerup], KeyEvent("Space"));
	CHECK_EQ(events[c_coopActionCamera], KeyEvent("Tab"));
	CHECK_EQ(events[c_coopActionHud], KeyEvent("Left Alt"));
	CHECK_EQ(events[c_coopActionSlide], KeyEvent("Left Shift"));
	CHECK_EQ(events[c_coopActionLookback], KeyEvent("Left Ctrl"));
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + 1, events);
	CHECK_EQ(events[c_coopActionAccelerate], KeyEvent("Keypad 8"));
	CHECK_EQ(events[c_coopActionPowerup], KeyEvent("Keypad Enter"));
	CHECK_EQ(events[c_coopActionLookback], KeyEvent("F"));
	for (LegoS32 set = 2; set < 4; set++) {
		CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + set, events);
		for (LegoS32 i = 0; i < c_coopActionCount; i++) {
			CHECK_EQ(events[i], 0);
		}
	}
	char* text = ReadIni();
	CHECK(SDL_strncmp(text, "; controls.ini version 2\n", 25) == 0);
	CHECK(SDL_strstr(text, "Players 3 and 4 have no keys") != NULL);
	char lines[512];
	SectionLines(text, "keyboard3", lines, sizeof(lines));
	CHECK_EQ(CountOccurrences(lines, "= none"), 9);
	SDL_free(text);

	// Once updated, a key the player sets back to an old default stays.
	CoopControls_SetKeyboardEvent(0, c_coopActionPowerup, KeyEvent("Return"));
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1, events);
	CHECK_EQ(events[c_coopActionPowerup], KeyEvent("Return"));
	text = ReadIni();
	CHECK_EQ(CountOccurrences(text, "; controls.ini version 2"), 1);
	SDL_free(text);

	// A file with Windows line ends (Master's own, 2026-11-30) is updated too, pads included.
	ResetIni(
		"[gamepad]\r\nleft = none\r\nright = none\r\naccelerate = A\r\nbrake = B\r\npowerup = X\r\n"
		"camera = Y\r\nhud = Back\r\nslide = RB\r\nlookback = LB\r\n\r\n"
		"[keyboard2]\r\nleft = A\r\nright = D\r\naccelerate = W\r\n"
	);
	CoopControls_GetPresetEvents(c_coopPresetGamepad1, events);
	CHECK_EQ(events[c_coopActionAccelerate], c_axis | 4);
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + 1, events);
	CHECK_EQ(events[c_coopActionAccelerate], KeyEvent("Keypad 8"));
	text = ReadIni();
	CHECK(SDL_strchr(text, '\r') == NULL);
	CHECK(SDL_strstr(text, "accelerate = RT\n") != NULL);
	SDL_free(text);
}

// One-player races: the first plugged-in pad drives player 1, keyboard set 1 otherwise.
static void TestSoloPad()
{
	g_test = "solo pad";
	ResetIni();
	CHECK_EQ(CoopControls_SoloPad(0), -1);
	CHECK_EQ(CoopControls_SoloPad(0x1), 0);
	CHECK_EQ(CoopControls_SoloPad(0x3), 0);
	// Pad 1 was pulled out, pad 2 is still in: pad 2 drives the one-player race.
	CHECK_EQ(CoopControls_SoloPad(0x2), 1);
	CHECK_EQ(CoopControls_SoloPad(0xc), 2);
	// Player 1 set to the keyboard on purpose: no pad.
	ResetIni("[players]\nplayer1 = keyboard1\n");
	CHECK_EQ(CoopControls_SoloPad(0x1), -1);
	// Player 1 given pad 3: that pad when it is in, else the keyboard.
	ResetIni("[players]\nplayer1 = gamepad3\n");
	CHECK_EQ(CoopControls_SoloPad(0x5), 2);
	CHECK_EQ(CoopControls_SoloPad(0x1), 0);

	ResetIni();
	InputManager* manager = reinterpret_cast<InputManager*>(g_fakeManager);
	InputBindingState::Entry entry;
	// No pads plugged in here (MiniwinGamepad_ConnectedMask is 0): keyboard set 1. (The fake
	// input manager has no keyboard object, so the return value is not checked.)
	CoopControls_GetSoloBinding(manager, &entry);
	CHECK_EQ(entry.m_deviceType, DIDEVTYPE_KEYBOARD);
	CHECK_EQ(entry.m_events[c_coopActionAccelerate], KeyEvent("Up"));
}

// Keyboard set 1 also drives player 1 while player 1 is on a pad.
static void TestKeyboardAssist()
{
	g_test = "keyboard assist";
	ResetIni();
	InputBindingState::Entry entries[4];
	SDL_memset(entries, 0, sizeof(entries));
	entries[0].m_deviceType = DIDEVTYPE_JOYSTICK;
	LegoU32 events[c_coopActionCount];

	CHECK(CoopControls_GetKeyboardAssist(0, entries, 1, events));
	CHECK_EQ(events[c_coopActionAccelerate], KeyEvent("Up"));
	CHECK_EQ(events[c_coopActionLeft], KeyEvent("Left"));
	CHECK_EQ(events[c_coopActionSlide], KeyEvent("Left Shift"));

	// Only player 1, and only on a pad.
	CHECK(!CoopControls_GetKeyboardAssist(1, entries, 2, events));
	entries[0].m_deviceType = DIDEVTYPE_KEYBOARD;
	CHECK(!CoopControls_GetKeyboardAssist(0, entries, 1, events));
	entries[0].m_deviceType = DIDEVTYPE_JOYSTICK;

	// Player 2 joined with keyboard set 1 on the pick screen: those keys stay player 2's.
	entries[1].m_deviceType = DIDEVTYPE_KEYBOARD;
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1, entries[1].m_events);
	CHECK(!CoopControls_GetKeyboardAssist(0, entries, 2, events));

	// Player 2 on keyboard set 2: no clash, player 1 keeps set 1 in full.
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + 1, entries[1].m_events);
	CHECK(CoopControls_GetKeyboardAssist(0, entries, 2, events));
	CHECK_EQ(events[c_coopActionAccelerate], KeyEvent("Up"));

	// A shared key is dropped from player 1's set only.
	entries[1].m_events[c_coopActionBrake] = KeyEvent("Down");
	CHECK(CoopControls_GetKeyboardAssist(0, entries, 2, events));
	CHECK_EQ(events[c_coopActionBrake], 0);
	CHECK_EQ(events[c_coopActionAccelerate], KeyEvent("Up"));
}

int main(int, char**)
{
	char* temp = SDL_GetPrefPath("LegoRacers4K", "controls-tests");
	SDL_snprintf(g_iniPath, sizeof(g_iniPath), "%scontrols-test.ini", temp ? temp : "");
	SDL_free(temp);
	SDL_setenv_unsafe("RACERS_CONTROLS", g_iniPath, 1);

	TestDefaultsWritten();
	TestPadNames();
	TestPadNameAliasesAndJunk();
	TestPadEventPerPad();
	TestKeyboardEvents();
	TestMissingSectionAppended();
	TestAutoDevices();
	TestAssignPadMovesOthers();
	TestHandEditedPlayers();
	TestUnpluggedNamedPad();
	TestSessionPresets();
	TestRaceBinding();
	TestLegends();
	TestOldDefaultsMigrated();
	TestOldKeyboardDefaultsMigrated();
	TestSoloPad();
	TestKeyboardAssist();

	SDL_RemovePath(g_iniPath);
	printf("%d checks, %d failed\n", g_checks, g_failures);
	return g_failures ? 1 : 0;
}

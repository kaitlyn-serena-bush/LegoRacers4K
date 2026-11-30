// [library:input] 4-player couch co-op controls; see coopcontrols.h.

#include "app/coopcontrols.h"

#include "input/inputdevice.h"
#include "input/inputmanager.h"
#include "input/joystickdevice.h"
#include "input/keyboarddevice.h"

#include <SDL3/SDL.h>
#include <miniwin/dinput.h>
#include <miniwin/hdtexture.h>
#include <miniwin/miniwinapp.h>
#include <miniwin/windows.h>
#include <string.h>

namespace
{

// Order of the nine race actions in InputBindingState::Entry::m_events.
const char* const c_actionNames[9] =
	{"left", "right", "accelerate", "brake", "powerup", "camera", "hud", "slide", "lookback"};

const char* const c_defaultIni =
	"; controls.ini version 2\n"
	"; LEGO Racers - race controls (single player and 2 to 4 player split screen)\n"
	";\n"
	"; Gamepads are numbered in the order they are plugged in: the first pad is gamepad 1\n"
	"; (player 1), the next gamepad 2 (player 2), and so on up to 4. Pads can be plugged in\n"
	"; or out at any time; a pad that is unplugged frees its number for the next one.\n"
	"; Player N uses gamepad N when it is plugged in, otherwise keyboard set N.\n"
	"; Keyboard set 1 always drives player 1 as well, even when player 1 has a pad.\n"
	";\n"
	"; This file is read again before every race, so edits apply on the next race.\n"
	"; Delete it to get the defaults back.\n"
	"\n"
	"[players]\n"
	"; auto | gamepad1 | gamepad2 | gamepad3 | gamepad4 | keyboard1 | keyboard2 | keyboard3 | keyboard4\n"
	"player1 = auto\n"
	"player2 = auto\n"
	"player3 = auto\n"
	"player4 = auto\n"
	"\n"
	"; Gamepad buttons (same for every pad), SDL/Xbox names:\n"
	";   A B X Y LB RB LS RS Back Start\n"
	";   RT LT (triggers), StickLeft StickRight (left stick as buttons), none\n"
	"; Steering always works with the left stick (analog) and the D-pad. Start pauses the race.\n"
	"; In the menus A selects, B goes back and the left stick or D-pad moves.\n"
	"; Each pad belongs to one player: binding a pad button on the Player Controls screen\n"
	"; gives that pad to the player (playerN = gamepadK) and moves anyone else off it.\n"
	"; More names: StickUp StickDown, RStickLeft RStickRight RStickUp RStickDown, Button0-15.\n"
	"; [gamepad1] .. [gamepad4] (written by the Player Controls screen) override this per pad.\n"
	"[gamepad]\n"
	"left = none\n"
	"right = none\n"
	"accelerate = RT\n"
	"brake = B\n"
	"powerup = A\n"
	"camera = Y\n"
	"hud = Back\n"
	"slide = LT\n"
	"lookback = LB\n"
	"\n"
	"; Keyboard sets use SDL key names, for example:\n"
	";   A-Z, 0-9, Up Down Left Right, Space, Return, Tab, Backspace,\n"
	";   Left Shift, Right Shift, Left Ctrl, Right Ctrl, Left Alt, Right Alt,\n"
	";   Keypad 0-9, Keypad Enter, Keypad +, Keypad -, Keypad *, Keypad /\n"
	"; Esc pauses the race. Players 3 and 4 have no keys by default (they use gamepads).\n"
	"[keyboard1]\n"
	"left = Left\n"
	"right = Right\n"
	"accelerate = Up\n"
	"brake = Down\n"
	"powerup = Space\n"
	"camera = Tab\n"
	"hud = Left Alt\n"
	"slide = Left Shift\n"
	"lookback = Left Ctrl\n"
	"\n"
	"[keyboard2]\n"
	"left = Keypad 4\n"
	"right = Keypad 6\n"
	"accelerate = Keypad 8\n"
	"brake = Keypad 5\n"
	"powerup = Keypad Enter\n"
	"camera = Keypad 7\n"
	"hud = Keypad 9\n"
	"slide = Keypad 0\n"
	"lookback = Keypad +\n"
	"\n"
	"[keyboard3]\n"
	"left = none\n"
	"right = none\n"
	"accelerate = none\n"
	"brake = none\n"
	"powerup = none\n"
	"camera = none\n"
	"hud = none\n"
	"slide = none\n"
	"lookback = none\n"
	"\n"
	"[keyboard4]\n"
	"left = none\n"
	"right = none\n"
	"accelerate = none\n"
	"brake = none\n"
	"powerup = none\n"
	"camera = none\n"
	"hud = none\n"
	"slide = none\n"
	"lookback = none\n";

// Keyboard sets 1-4 as written before 2026-11-30 (c_actionNames order). MigrateOldDefaults
// moves every key still on one of these to the new default once.
const char* const c_oldKeyboardDefaults[4][9] = {
	{"Left", "Right", "Up", "Down", "Return", "Right Ctrl", "M", "Space", "Right Alt"},
	{"A", "D", "W", "S", "Left Alt", "Q", "E", "Left Shift", "Z"},
	{"J", "L", "I", "K", "O", "9", "0", "U", "P"},
	{"Keypad 4", "Keypad 6", "Keypad 8", "Keypad 5", "Keypad 0", "Keypad /", "Keypad *", "Keypad Enter", "Keypad 7"},
};

// Line every controls.ini with the 2026-11-30 keyboard defaults carries (written first).
const char* const c_keyboardV2Marker = "; controls.ini version 2\n";

char g_path[1024];

struct Ini {
	// section index: 0 players, 1 gamepad, 2..5 keyboard1..4, 6..9 gamepad1..4
	char m_values[10][9][48];
	char m_players[4][24];
};

LegoS32 FindAction(const char* p_name)
{
	for (LegoS32 i = 0; i < 9; i++) {
		if (SDL_strcasecmp(p_name, c_actionNames[i]) == 0) {
			return i;
		}
	}
	return -1;
}

void Trim(char* p_text)
{
	char* start = p_text;
	while (*start == ' ' || *start == '\t') {
		start++;
	}
	size_t length = SDL_strlen(start);
	while (length && (start[length - 1] == ' ' || start[length - 1] == '\t' || start[length - 1] == '\r' ||
					  start[length - 1] == '\n')) {
		length--;
	}
	SDL_memmove(p_text, start, length);
	p_text[length] = '\0';
}

void Parse(const char* p_text, Ini* p_ini)
{
	LegoS32 section = -1;
	const char* cursor = p_text;

	while (*cursor) {
		char line[256];
		size_t length = 0;
		while (cursor[length] && cursor[length] != '\n') {
			length++;
		}
		size_t copy = length < sizeof(line) - 1 ? length : sizeof(line) - 1;
		SDL_memcpy(line, cursor, copy);
		line[copy] = '\0';
		cursor += length;
		if (*cursor == '\n') {
			cursor++;
		}

		char* comment = SDL_strchr(line, ';');
		if (comment) {
			*comment = '\0';
		}
		comment = SDL_strchr(line, '#');
		if (comment) {
			*comment = '\0';
		}
		Trim(line);
		if (!line[0]) {
			continue;
		}

		if (line[0] == '[') {
			char* end = SDL_strchr(line, ']');
			if (end) {
				*end = '\0';
			}
			const char* name = line + 1;
			section = -1;
			if (SDL_strcasecmp(name, "players") == 0) {
				section = 0;
			}
			else if (SDL_strcasecmp(name, "gamepad") == 0) {
				section = 1;
			}
			else if (SDL_strncasecmp(name, "keyboard", 8) == 0 && name[8] >= '1' && name[8] <= '4' && !name[9]) {
				section = 2 + (name[8] - '1');
			}
			else if (SDL_strncasecmp(name, "gamepad", 7) == 0 && name[7] >= '1' && name[7] <= '4' && !name[8]) {
				section = 6 + (name[7] - '1');
			}
			continue;
		}

		char* equals = SDL_strchr(line, '=');
		if (!equals || section < 0) {
			continue;
		}
		*equals = '\0';
		char* key = line;
		char* value = equals + 1;
		Trim(key);
		Trim(value);

		if (section == 0) {
			if (SDL_strncasecmp(key, "player", 6) == 0 && key[6] >= '1' && key[6] <= '4' && !key[7]) {
				SDL_strlcpy(p_ini->m_players[key[6] - '1'], value, sizeof(p_ini->m_players[0]));
			}
			continue;
		}

		LegoS32 action = FindAction(key);
		if (action >= 0) {
			SDL_strlcpy(p_ini->m_values[section][action], value, sizeof(p_ini->m_values[0][0]));
		}
	}
}

// controls.ini files written before 2026-11-30 have the old pad defaults (A accelerate,
// B brake, X item, RB slide) and comments about RT/LT doubling as A/B. When the [gamepad]
// block is still exactly that default, swap it (and those comments) for the new defaults:
// RT accelerate, LT slide, A item. A block the player edited is left alone.
const char* const c_oldPadBlock = "[gamepad]\n"
								  "left = none\n"
								  "right = none\n"
								  "accelerate = A\n"
								  "brake = B\n"
								  "powerup = X\n"
								  "camera = Y\n"
								  "hud = Back\n"
								  "slide = RB\n"
								  "lookback = LB\n";
const char* const c_newPadBlock = "[gamepad]\n"
								  "left = none\n"
								  "right = none\n"
								  "accelerate = RT\n"
								  "brake = B\n"
								  "powerup = A\n"
								  "camera = Y\n"
								  "hud = Back\n"
								  "slide = LT\n"
								  "lookback = LB\n";
const char* const c_oldComments[][2] = {
	{"; LEGO Racers - controls for Versus races (2 to 4 players, split screen)\n"
	 ";\n"
	 "; Player N uses gamepad N when it is plugged in, otherwise keyboard set N.\n"
	 "; Gamepads can be plugged in or out at any time; the first pad becomes gamepad 1,\n"
	 "; and a pad that is unplugged frees its number for the next one.\n",
	 "; LEGO Racers - race controls (single player and 2 to 4 player split screen)\n"
	 ";\n"
	 "; Gamepads are numbered in the order they are plugged in: the first pad is gamepad 1\n"
	 "; (player 1), the next gamepad 2 (player 2), and so on up to 4. Pads can be plugged in\n"
	 "; or out at any time; a pad that is unplugged frees its number for the next one.\n"
	 "; Player N uses gamepad N when it is plugged in, otherwise keyboard set N.\n"
	 "; Keyboard set 1 always drives player 1 as well, even when player 1 has a pad.\n"},
	{"; Steering always works with the left stick (analog) and the D-pad.\n"
	 "; RT also presses A and LT also presses B (when A / B are bound). Start pauses the race.\n",
	 "; Steering always works with the left stick (analog) and the D-pad. Start pauses the race.\n"
	 "; In the menus A selects, B goes back and the left stick or D-pad moves.\n"},
};

// Replaces the first p_old in *p_text with p_new (reallocating). Returns TRUE if replaced.
LegoBool32 ReplaceOnce(char** p_text, const char* p_old, const char* p_new)
{
	char* at = SDL_strstr(*p_text, p_old);
	if (!at) {
		return FALSE;
	}
	size_t head = static_cast<size_t>(at - *p_text);
	size_t oldLength = SDL_strlen(p_old);
	size_t newLength = SDL_strlen(p_new);
	size_t tail = SDL_strlen(at + oldLength);
	char* out = static_cast<char*>(SDL_malloc(head + newLength + tail + 1));
	SDL_memcpy(out, *p_text, head);
	SDL_memcpy(out + head, p_new, newLength);
	SDL_memcpy(out + head + newLength, at + oldLength, tail + 1);
	SDL_free(*p_text);
	*p_text = out;
	return TRUE;
}

// Sets one "key = value" line of a [section] in *p_text (reallocating): rewrites the line, or
// adds it under the section header, or adds the section at the end. Everything else (comments
// included) stays as it was.
void SetIniText(char** p_text, const char* p_sectionName, const char* p_key, const char* p_value)
{
	const char* text = *p_text;
	size_t size = SDL_strlen(text);
	char section[24];
	SDL_snprintf(section, sizeof(section), "[%s]", p_sectionName);
	char line[96];
	SDL_snprintf(line, sizeof(line), "%s = %s", p_key, p_value);

	size_t replaceStart = size;
	size_t replaceEnd = size;
	size_t insertAt = size;
	LegoBool32 inSection = FALSE;
	LegoBool32 sawSection = FALSE;
	LegoBool32 found = FALSE;
	size_t pos = 0;
	while (pos < size && !found) {
		size_t end = pos;
		while (end < size && text[end] != '\n') {
			end++;
		}
		size_t start = pos;
		while (start < end && (text[start] == ' ' || text[start] == '\t')) {
			start++;
		}
		if (start < end && text[start] == '[') {
			if (inSection) {
				break;
			}
			inSection = SDL_strncasecmp(text + start, section, SDL_strlen(section)) == 0;
			if (inSection) {
				sawSection = TRUE;
				insertAt = end < size ? end + 1 : size;
			}
		}
		else if (inSection) {
			size_t length = SDL_strlen(p_key);
			size_t after = start + length;
			if (end - start >= length && SDL_strncasecmp(text + start, p_key, length) == 0 && after <= end) {
				while (after < end && (text[after] == ' ' || text[after] == '\t')) {
					after++;
				}
				if (after < end && text[after] == '=') {
					replaceStart = pos;
					replaceEnd = end;
					found = TRUE;
				}
			}
		}
		pos = end < size ? end + 1 : size;
	}

	size_t lineLength = SDL_strlen(line);
	char* out = static_cast<char*>(SDL_malloc(size + lineLength + SDL_strlen(section) + 8));
	size_t n = 0;
	if (found) {
		SDL_memcpy(out, text, replaceStart);
		n = replaceStart;
		SDL_memcpy(out + n, line, lineLength);
		n += lineLength;
		SDL_memcpy(out + n, text + replaceEnd, size - replaceEnd);
		n += size - replaceEnd;
	}
	else if (sawSection) {
		SDL_memcpy(out, text, insertAt);
		n = insertAt;
		if (n && out[n - 1] != '\n') {
			out[n++] = '\n';
		}
		SDL_memcpy(out + n, line, lineLength);
		n += lineLength;
		out[n++] = '\n';
		SDL_memcpy(out + n, text + insertAt, size - insertAt);
		n += size - insertAt;
	}
	else {
		SDL_memcpy(out, text, size);
		n = size;
		if (n && out[n - 1] != '\n') {
			out[n++] = '\n';
		}
		out[n++] = '\n';
		SDL_memcpy(out + n, section, SDL_strlen(section));
		n += SDL_strlen(section);
		out[n++] = '\n';
		SDL_memcpy(out + n, line, lineLength);
		n += lineLength;
		out[n++] = '\n';
	}
	out[n] = '\0';
	SDL_free(*p_text);
	*p_text = out;
}

// Keyboard defaults of 2026-11-30 (Master): set 1 arrows + Space/Tab/Left Alt/Left Shift/Left
// Ctrl, set 2 the numpad, sets 3 and 4 no keys. A controls.ini from before then (no version 2
// line) is updated once: in sets 1 and 2 every key still on its old default moves to the new
// default and keys the player changed stay; sets 3 and 4 lose all their keys. Afterwards the
// file carries the version line, so later changes are left alone.
LegoBool32 MigrateKeyboardDefaults(char** p_text)
{
	if (SDL_strstr(*p_text, c_keyboardV2Marker)) {
		return FALSE;
	}
	Ini current;
	SDL_memset(&current, 0, sizeof(current));
	Parse(*p_text, &current);
	Ini defaults;
	SDL_memset(&defaults, 0, sizeof(defaults));
	Parse(c_defaultIni, &defaults);

	for (LegoS32 set = 0; set < 4; set++) {
		char section[16];
		SDL_snprintf(section, sizeof(section), "keyboard%d", set + 1);
		for (LegoS32 action = 0; action < 9; action++) {
			const char* value = current.m_values[2 + set][action];
			// Sets 3 and 4 are emptied outright: players 3 and 4 use gamepads (Master).
			if (value[0] && (set >= 2 ? SDL_strcasecmp(value, "none") != 0
									  : SDL_strcasecmp(value, c_oldKeyboardDefaults[set][action]) == 0)) {
				SetIniText(p_text, section, c_actionNames[action], defaults.m_values[2 + set][action]);
			}
		}
	}

	size_t markerLength = SDL_strlen(c_keyboardV2Marker);
	size_t length = SDL_strlen(*p_text);
	char* out = static_cast<char*>(SDL_malloc(markerLength + length + 1));
	SDL_memcpy(out, c_keyboardV2Marker, markerLength);
	SDL_memcpy(out + markerLength, *p_text, length + 1);
	SDL_free(*p_text);
	*p_text = out;
	// The old header said nothing about players 3 and 4.
	ReplaceOnce(
		p_text,
		"; Esc pauses the race.\n",
		"; Esc pauses the race. Players 3 and 4 have no keys by default (they use gamepads).\n"
	);
	return TRUE;
}

LegoBool32 MigrateOldDefaults(char** p_text)
{
	LegoBool32 changed = FALSE;
	if (ReplaceOnce(p_text, c_oldPadBlock, c_newPadBlock)) {
		for (size_t i = 0; i < sizeof(c_oldComments) / sizeof(c_oldComments[0]); i++) {
			ReplaceOnce(p_text, c_oldComments[i][0], c_oldComments[i][1]);
		}
		changed = TRUE;
	}
	if (MigrateKeyboardDefaults(p_text)) {
		changed = TRUE;
	}
	return changed;
}

void LoadIni(Ini* p_ini)
{
	SDL_memset(p_ini, 0, sizeof(*p_ini));
	Parse(c_defaultIni, p_ini);

	if (!g_path[0]) {
		const char* custom = SDL_getenv("RACERS_CONTROLS");
		if (custom && custom[0]) {
			SDL_strlcpy(g_path, custom, sizeof(g_path));
		}
		else {
			MiniwinUserFilePath("controls.ini", g_path, sizeof(g_path));
		}
	}

	size_t size = 0;
	char* text = static_cast<char*>(SDL_LoadFile(g_path, &size));
	if (text) {
		// Windows line ends (a file saved by an older build or by Notepad) become plain ones, so
		// the default blocks below can be recognised.
		char* to = text;
		for (const char* from = text; *from; from++) {
			if (*from != '\r') {
				*to++ = *from;
			}
		}
		*to = '\0';
	}
	if (text && MigrateOldDefaults(&text)) {
		SDL_IOStream* stream = SDL_IOFromFile(g_path, "wb");
		if (stream) {
			SDL_WriteIO(stream, text, SDL_strlen(text));
			SDL_CloseIO(stream);
			SDL_Log("Controls: updated %s to the new default controls", g_path);
		}
	}
	if (text) {
		Parse(text, p_ini);
		SDL_free(text);
		return;
	}

	SDL_IOStream* stream = SDL_IOFromFile(g_path, "wb");
	if (stream) {
		SDL_WriteIO(stream, c_defaultIni, SDL_strlen(c_defaultIni));
		SDL_CloseIO(stream);
		SDL_Log("Controls: wrote default %s", g_path);
	}
	else {
		SDL_Log("Controls: could not write %s, using defaults", g_path);
	}
}

struct PadName {
	const char* m_name;
	LegoU32 m_event;
};

// Raw pad events (no menu mapping): buttons in SDL gamepad order, axis buttons in pairs
// (+, -) per axis: left stick X/Y (the D-pad drives these too), right trigger (Z), right
// stick X/Y, left trigger (Rz). Triggers only pull positive.
const PadName c_pad[] = {
	{"A", InputDevice::c_sourceJoystickButton | 0},
	{"B", InputDevice::c_sourceJoystickButton | 1},
	{"X", InputDevice::c_sourceJoystickButton | 2},
	{"Y", InputDevice::c_sourceJoystickButton | 3},
	{"Back", InputDevice::c_sourceJoystickButton | 4},
	{"Select", InputDevice::c_sourceJoystickButton | 4},
	{"Guide", InputDevice::c_sourceJoystickButton | 5},
	{"Start", InputDevice::c_sourceJoystickButton | 6},
	{"LS", InputDevice::c_sourceJoystickButton | 7},
	{"RS", InputDevice::c_sourceJoystickButton | 8},
	{"LB", InputDevice::c_sourceJoystickButton | 9},
	{"RB", InputDevice::c_sourceJoystickButton | 10},
	{"StickRight", InputDevice::c_sourceJoystickAxisButton | 0},
	{"StickLeft", InputDevice::c_sourceJoystickAxisButton | 1},
	{"StickDown", InputDevice::c_sourceJoystickAxisButton | 2},
	{"StickUp", InputDevice::c_sourceJoystickAxisButton | 3},
	{"RT", InputDevice::c_sourceJoystickAxisButton | 4},
	{"LT", InputDevice::c_sourceJoystickAxisButton | 10},
	{"RStickRight", InputDevice::c_sourceJoystickAxisButton | 6},
	{"RStickLeft", InputDevice::c_sourceJoystickAxisButton | 7},
	{"RStickDown", InputDevice::c_sourceJoystickAxisButton | 8},
	{"RStickUp", InputDevice::c_sourceJoystickAxisButton | 9},
};

LegoU32 PadEvent(const char* p_name)
{
	for (size_t i = 0; i < sizeof(c_pad) / sizeof(c_pad[0]); i++) {
		if (SDL_strcasecmp(p_name, c_pad[i].m_name) == 0) {
			return c_pad[i].m_event;
		}
	}
	if (SDL_strncasecmp(p_name, "Button", 6) == 0 && p_name[6] >= '0' && p_name[6] <= '9') {
		return InputDevice::c_sourceJoystickButton | (LegoU32) SDL_atoi(p_name + 6);
	}
	if (SDL_strncasecmp(p_name, "Axis", 4) == 0 && p_name[4] >= '0' && p_name[4] <= '9') {
		return InputDevice::c_sourceJoystickAxisButton | (LegoU32) SDL_atoi(p_name + 4);
	}
	if (p_name[0] && SDL_strcasecmp(p_name, "none") != 0) {
		SDL_Log("Controls: unknown gamepad button '%s'", p_name);
	}
	return 0;
}

// A pad slot's value for an action: [gamepadN] if set, else the shared [gamepad].
const char* PadValue(const Ini& p_ini, LegoS32 p_slot, LegoS32 p_action)
{
	if (p_slot >= 0 && p_slot < 4 && p_ini.m_values[6 + p_slot][p_action][0]) {
		return p_ini.m_values[6 + p_slot][p_action];
	}
	return p_ini.m_values[1][p_action];
}

// The pad slot a player uses (-1 = keyboard): "gamepadN" in [players], or for "auto" pad N
// (player N's own) unless another player claims that pad by name, so no pad drives two players.
LegoS32 PlayerPadSlot(const Ini& p_ini, LegoU32 p_player)
{
	const char* device = p_ini.m_players[p_player];
	if (SDL_strncasecmp(device, "gamepad", 7) == 0 && device[7] >= '1' && device[7] <= '4' && !device[8]) {
		// Named twice (a hand edit): the lower-numbered player keeps it.
		for (LegoU32 other = 0; other < p_player; other++) {
			if (SDL_strcasecmp(p_ini.m_players[other], device) == 0) {
				return -1;
			}
		}
		return device[7] - '1';
	}
	if (SDL_strncasecmp(device, "keyboard", 8) == 0) {
		return -1;
	}
	for (LegoU32 other = 0; other < c_coopMaxPlayers; other++) {
		const char* claim = p_ini.m_players[other];
		if (other != p_player && SDL_strncasecmp(claim, "gamepad", 7) == 0 &&
			claim[7] == static_cast<char>('1' + p_player) && !claim[8]) {
			return -1;
		}
	}
	return static_cast<LegoS32>(p_player);
}

LegoU32 KeyEvent(const char* p_name)
{
	if (!p_name[0] || SDL_strcasecmp(p_name, "none") == 0) {
		return 0;
	}
	int dik = MiniwinInput_DikFromKeyName(p_name);
	if (!dik) {
		SDL_Log("Controls: unknown key '%s'", p_name);
		return 0;
	}
	return InputDevice::c_sourceKeyboard | (LegoU32) dik;
}

} // namespace

const char* CoopControls_GetPath()
{
	return g_path;
}

namespace
{
LegoS32 g_sessionPresets[c_coopMaxPlayers] = {c_coopPresetNone, c_coopPresetNone, c_coopPresetNone, c_coopPresetNone};
CoopVersusSettings g_versusSettings = {2, FALSE, 3};

void UpperCopy(char* p_out, size_t p_size, const char* p_in)
{
	size_t i = 0;
	for (; p_in[i] && i + 1 < p_size; i++) {
		p_out[i] = static_cast<char>(SDL_toupper(static_cast<unsigned char>(p_in[i])));
	}
	p_out[i] = '\0';
}
} // namespace

CoopVersusSettings* CoopVersus_GetSettings()
{
	return &g_versusSettings;
}

void CoopControls_SetSessionPreset(LegoU32 p_playerIndex, LegoS32 p_preset)
{
	if (p_playerIndex < c_coopMaxPlayers) {
		g_sessionPresets[p_playerIndex] = p_preset;
	}
}

void CoopControls_GetPresetEvents(LegoS32 p_preset, LegoU32 p_events[c_coopActionCount])
{
	Ini ini;
	LoadIni(&ini);
	for (LegoS32 i = 0; i < c_coopActionCount; i++) {
		if (p_preset >= c_coopPresetKeyboard1 && p_preset < c_coopPresetCount) {
			p_events[i] = KeyEvent(ini.m_values[2 + p_preset - c_coopPresetKeyboard1][i]);
		}
		else if (p_preset >= c_coopPresetGamepad1 && p_preset < c_coopPresetKeyboard1) {
			p_events[i] = PadEvent(PadValue(ini, p_preset - c_coopPresetGamepad1, i));
		}
		else {
			p_events[i] = 0;
		}
	}
	if (p_preset >= c_coopPresetGamepad1 && p_preset < c_coopPresetKeyboard1) {
		// Steering is always on the left stick.
		if (!p_events[c_coopActionLeft]) {
			p_events[c_coopActionLeft] = InputDevice::c_sourceJoystickAxisButton | 1;
		}
		if (!p_events[c_coopActionRight]) {
			p_events[c_coopActionRight] = InputDevice::c_sourceJoystickAxisButton | 0;
		}
	}
}

namespace
{
// Rewrites one "action = value" line of a controls.ini section (adding the line or section if
// needed), keeping everything else (comments included) as it was.
void WriteIniValue(const char* p_sectionName, const char* p_key, const char* p_value)
{
	Ini ini;
	LoadIni(&ini); // makes sure the file exists and g_path is set

	size_t size = 0;
	char* text = static_cast<char*>(SDL_LoadFile(g_path, &size));
	if (!text) {
		return;
	}
	SetIniText(&text, p_sectionName, p_key, p_value);
	SDL_IOStream* stream = SDL_IOFromFile(g_path, "wb");
	if (stream) {
		SDL_WriteIO(stream, text, SDL_strlen(text));
		SDL_CloseIO(stream);
	}
	SDL_free(text);
}
} // namespace

void CoopControls_SetKeyboardEvent(LegoS32 p_set, LegoS32 p_action, LegoU32 p_event)
{
	if (p_set < 0 || p_set > 3 || p_action < 0 || p_action >= c_coopActionCount) {
		return;
	}
	const char* name = "none";
	if ((p_event & InputDevice::c_sourceMask) == InputDevice::c_sourceKeyboard) {
		const char* keyName = MiniwinInput_KeyNameFromDik(static_cast<int>(p_event & 0xff));
		if (keyName[0]) {
			name = keyName;
		}
	}
	char section[16];
	SDL_snprintf(section, sizeof(section), "keyboard%d", p_set + 1);
	WriteIniValue(section, c_actionNames[p_action], name);
}

void CoopControls_GetPadEventName(LegoU32 p_event, char* p_buffer, LegoU32 p_size)
{
	for (size_t i = 0; i < sizeof(c_pad) / sizeof(c_pad[0]); i++) {
		if (c_pad[i].m_event == p_event) {
			SDL_strlcpy(p_buffer, c_pad[i].m_name, p_size);
			return;
		}
	}
	if ((p_event & InputDevice::c_sourceMask) == InputDevice::c_sourceJoystickButton) {
		SDL_snprintf(p_buffer, p_size, "Button%u", (unsigned) (p_event & 0xffff));
	}
	else if ((p_event & InputDevice::c_sourceMask) == InputDevice::c_sourceJoystickAxisButton) {
		SDL_snprintf(p_buffer, p_size, "Axis%u", (unsigned) (p_event & 0xffff));
	}
	else {
		SDL_strlcpy(p_buffer, "none", p_size);
	}
}

void CoopControls_SetPadEvent(LegoS32 p_pad, LegoS32 p_action, LegoU32 p_event)
{
	if (p_pad < 0 || p_pad > 3 || p_action < 0 || p_action >= c_coopActionCount) {
		return;
	}
	char name[24];
	CoopControls_GetPadEventName(p_event, name, sizeof(name));
	char section[16];
	SDL_snprintf(section, sizeof(section), "gamepad%d", p_pad + 1);
	WriteIniValue(section, c_actionNames[p_action], name);
}

LegoS32 CoopControls_GetPlayerPad(LegoU32 p_player, LegoBool32 p_namedOnly)
{
	Ini ini;
	LoadIni(&ini);
	if (p_player >= c_coopMaxPlayers) {
		return -1;
	}
	if (p_namedOnly && SDL_strncasecmp(ini.m_players[p_player], "gamepad", 7) != 0) {
		return -1;
	}
	return PlayerPadSlot(ini, p_player);
}

void CoopControls_AssignPad(LegoU32 p_player, LegoS32 p_pad)
{
	if (p_player >= c_coopMaxPlayers || p_pad < 0 || p_pad > 3) {
		return;
	}
	Ini ini;
	LoadIni(&ini);
	// Whoever had this pad goes back to their own keyboard set.
	for (LegoU32 other = 0; other < c_coopMaxPlayers; other++) {
		if (other != p_player && PlayerPadSlot(ini, other) == p_pad) {
			char key[16];
			char value[16];
			SDL_snprintf(key, sizeof(key), "player%u", other + 1);
			SDL_snprintf(value, sizeof(value), "keyboard%u", other + 1);
			WriteIniValue("players", key, value);
		}
	}
	char key[16];
	char value[16];
	SDL_snprintf(key, sizeof(key), "player%u", p_player + 1);
	SDL_snprintf(value, sizeof(value), "gamepad%d", p_pad + 1);
	WriteIniValue("players", key, value);
}

void CoopControls_GetActionName(LegoS32 p_preset, LegoS32 p_action, char* p_buffer, LegoU32 p_size)
{
	Ini ini;
	LoadIni(&ini);
	LegoBool32 pad = p_preset >= c_coopPresetGamepad1 && p_preset < c_coopPresetKeyboard1;
	LegoS32 section = pad ? 1 : 2 + (p_preset - c_coopPresetKeyboard1);
	if (section < 1 || section > 5 || p_action < 0 || p_action >= c_coopActionCount) {
		p_buffer[0] = '\0';
		return;
	}
	const char* value =
		pad ? PadValue(ini, p_preset - c_coopPresetGamepad1, p_action) : ini.m_values[section][p_action];
	UpperCopy(p_buffer, p_size, value[0] ? value : "NONE");
}

void CoopControls_DescribePreset(LegoS32 p_preset, char* p_buffer, LegoU32 p_size)
{
	Ini ini;
	LoadIni(&ini);
	char names[c_coopActionCount][48];
	LegoBool32 pad = p_preset >= c_coopPresetGamepad1 && p_preset < c_coopPresetKeyboard1;
	LegoS32 section = pad ? 1 : 2 + (p_preset - c_coopPresetKeyboard1);
	if (section < 1 || section > 5) {
		p_buffer[0] = '\0';
		return;
	}
	for (LegoS32 i = 0; i < c_coopActionCount; i++) {
		const char* value = pad ? PadValue(ini, p_preset - c_coopPresetGamepad1, i) : ini.m_values[section][i];
		UpperCopy(names[i], sizeof(names[i]), value[0] ? value : "NONE");
	}
	if (pad) {
		SDL_snprintf(
			p_buffer,
			p_size,
			"STEER STICK  GO %s  BRAKE %s\nITEM %s  SLIDE %s",
			names[c_coopActionAccelerate],
			names[c_coopActionBrake],
			names[c_coopActionPowerup],
			names[c_coopActionSlide]
		);
	}
	else {
		SDL_snprintf(
			p_buffer,
			p_size,
			"STEER %s %s  GO %s  BRAKE %s\nITEM %s  SLIDE %s",
			names[c_coopActionLeft],
			names[c_coopActionRight],
			names[c_coopActionAccelerate],
			names[c_coopActionBrake],
			names[c_coopActionPowerup],
			names[c_coopActionSlide]
		);
	}
}

void CoopControls_ResolveDevice(LegoU32 p_playerIndex, int p_connectedMask, LegoS32* p_pad, LegoS32* p_keyboardSet)
{
	Ini ini;
	LoadIni(&ini);
	*p_pad = -1;
	*p_keyboardSet = -1;
	if (p_playerIndex >= c_coopMaxPlayers) {
		return;
	}

	const char* device = ini.m_players[p_playerIndex];
	LegoS32 preset = g_sessionPresets[p_playerIndex];
	if (preset >= c_coopPresetKeyboard1 && preset < c_coopPresetCount) {
		*p_keyboardSet = preset - c_coopPresetKeyboard1;
		return;
	}
	if (preset >= c_coopPresetGamepad1 && preset < c_coopPresetKeyboard1) {
		*p_pad = preset; // joined on the pick screen with this pad
		return;
	}
	if (SDL_strncasecmp(device, "keyboard", 8) == 0 && device[8] >= '1' && device[8] <= '4' && !device[9]) {
		*p_keyboardSet = device[8] - '1';
		return;
	}
	if (SDL_strcasecmp(device, "auto") != 0 && device[0] &&
		!(SDL_strncasecmp(device, "gamepad", 7) == 0 && device[7] >= '1' && device[7] <= '4' && !device[8])) {
		SDL_Log("Controls: unknown device '%s' for player %u, using auto", device, p_playerIndex + 1);
	}

	// A named or automatic pad counts only while it is plugged in; otherwise the player's own
	// keyboard set (keyboard sets never overlap: set N belongs to player N).
	LegoS32 slot = PlayerPadSlot(ini, p_playerIndex);
	if (slot >= 0 && (p_connectedMask & (1 << slot))) {
		*p_pad = slot;
	}
	else {
		*p_keyboardSet = static_cast<LegoS32>(p_playerIndex);
	}
}

LegoBool32 CoopControls_GetBinding(
	InputManager* p_inputManager,
	LegoU32 p_playerIndex,
	InputBindingState::Entry* p_entry
)
{
	if (p_playerIndex >= c_coopMaxPlayers) {
		return FALSE;
	}

	SDL_memset(p_entry, 0, sizeof(*p_entry));

	LegoS32 padSlot;
	LegoS32 keyboardSet;
	CoopControls_ResolveDevice(p_playerIndex, MiniwinGamepad_ConnectedMask(), &padSlot, &keyboardSet);

	if (padSlot >= 0) {
		JoystickDevice* joystick = p_inputManager ? p_inputManager->FindJoystickByDeviceId(padSlot) : NULL;
		if (joystick) {
			p_entry->m_deviceType = DIDEVTYPE_JOYSTICK;
			p_entry->m_deviceSubType = static_cast<LegoU8>(joystick->GetDeviceSubType());
			p_entry->m_deviceId = static_cast<LegoU8>(padSlot);
			// Unbound left/right stay 0 here: the analog left stick steers in the race.
			Ini ini;
			LoadIni(&ini);
			for (LegoS32 i = 0; i < c_coopActionCount; i++) {
				p_entry->m_events[i] = PadEvent(PadValue(ini, padSlot, i));
			}
			SDL_Log("Controls: player %u uses gamepad %d", p_playerIndex + 1, padSlot + 1);
			return TRUE;
		}
		keyboardSet = static_cast<LegoS32>(p_playerIndex);
	}

	KeyboardDevice* keyboard = p_inputManager ? p_inputManager->GetKeyboard() : NULL;
	p_entry->m_deviceType = DIDEVTYPE_KEYBOARD;
	p_entry->m_deviceSubType = keyboard ? static_cast<LegoU8>(keyboard->GetDeviceSubType()) : 0;
	p_entry->m_deviceId = 0;
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + keyboardSet, p_entry->m_events);
	SDL_Log("Controls: player %u uses keyboard set %d", p_playerIndex + 1, keyboardSet + 1);
	return keyboard != NULL;
}

LegoS32 CoopControls_SoloPad(int p_connectedMask)
{
	LegoS32 pad;
	LegoS32 keyboardSet;
	CoopControls_ResolveDevice(0, p_connectedMask, &pad, &keyboardSet);
	if (pad >= 0) {
		return pad;
	}
	// Player 1 set to "auto" with gamepad 1 unplugged (say pad 1 was pulled out and pad 2 is
	// still in): any plugged-in pad drives a one-player race, the lowest-numbered first.
	Ini ini;
	LoadIni(&ini);
	if (g_sessionPresets[0] != c_coopPresetNone || SDL_strncasecmp(ini.m_players[0], "keyboard", 8) == 0) {
		return -1;
	}
	for (LegoS32 slot = 0; slot < c_coopMaxPlayers; slot++) {
		if (p_connectedMask & (1 << slot)) {
			return slot;
		}
	}
	return -1;
}

LegoBool32 CoopControls_GetSoloBinding(InputManager* p_inputManager, InputBindingState::Entry* p_entry)
{
	LegoS32 pad = CoopControls_SoloPad(MiniwinGamepad_ConnectedMask());
	JoystickDevice* joystick = pad >= 0 && p_inputManager ? p_inputManager->FindJoystickByDeviceId(pad) : NULL;
	if (!joystick) {
		return CoopControls_GetBinding(p_inputManager, 0, p_entry);
	}
	SDL_memset(p_entry, 0, sizeof(*p_entry));
	p_entry->m_deviceType = DIDEVTYPE_JOYSTICK;
	p_entry->m_deviceSubType = static_cast<LegoU8>(joystick->GetDeviceSubType());
	p_entry->m_deviceId = static_cast<LegoU8>(pad);
	Ini ini;
	LoadIni(&ini);
	for (LegoS32 i = 0; i < c_coopActionCount; i++) {
		p_entry->m_events[i] = PadEvent(PadValue(ini, pad, i));
	}
	SDL_Log("Controls: player 1 uses gamepad %d", pad + 1);
	return TRUE;
}

LegoBool32 CoopControls_GetKeyboardAssist(
	LegoU32 p_playerIndex,
	const InputBindingState::Entry* p_entries,
	LegoU32 p_playerCount,
	LegoU32 p_events[c_coopActionCount]
)
{
	if (p_playerIndex != 0 || !p_playerCount || p_entries[0].m_deviceType != DIDEVTYPE_JOYSTICK) {
		return FALSE;
	}
	LegoU32 set1[c_coopActionCount];
	CoopControls_GetPresetEvents(c_coopPresetKeyboard1, set1);
	// Another player racing on the keyboard keeps their keys to themselves: any key they use
	// is left out of player 1's extra set (normally they use their own set and nothing clashes).
	LegoBool32 any = FALSE;
	for (LegoS32 i = 0; i < c_coopActionCount; i++) {
		LegoU32 event = set1[i];
		for (LegoU32 other = 1; other < p_playerCount && event; other++) {
			if (p_entries[other].m_deviceType != DIDEVTYPE_KEYBOARD) {
				continue;
			}
			for (LegoS32 j = 0; j < c_coopActionCount; j++) {
				if (p_entries[other].m_events[j] == event) {
					event = 0;
					break;
				}
			}
		}
		p_events[i] = event;
		any = any || event != 0;
	}
	return any;
}

// ---------------------------------------------------------------------------
// LegoRacers4K: the menu and HUD text use the LEGO Movie font set (MiniwinHdSetFontSet).

void GameSettings_Load()
{
	MiniwinHdSetFontSet("legomovie_v2");
}

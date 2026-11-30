#ifndef COOPCONTROLS_H
#define COOPCONTROLS_H

// [library:input] 4-player couch co-op controls (portable build only).
//
// Versus races take every player's controls from controls.ini in the user data folder (with the saves)
// (written with defaults on first use, re-read before each race). By default
// player N uses gamepad N when one is plugged in, otherwise keyboard set N.

#include "save/inputbindingstate.h"
#include "types.h"

class InputManager;

enum {
	c_coopMaxPlayers = 4,
};

// Fills the race binding for p_playerIndex (0-3). Returns FALSE when no device fits.
LegoBool32 CoopControls_GetBinding(
	InputManager* p_inputManager,
	LegoU32 p_playerIndex,
	InputBindingState::Entry* p_entry
);

// Which device a player races with, given the plugged-in pads (bit i = pad slot i):
// *p_pad = pad slot 0-3 or -1, *p_keyboardSet = keyboard set 0-3 or -1 (exactly one is set
// for a valid player). Order: the pick-screen session preset, then [players]; a named or
// "auto" pad only while it is plugged in, else the player's own keyboard set. No pad ever
// goes to two players.
void CoopControls_ResolveDevice(LegoU32 p_playerIndex, int p_connectedMask, LegoS32* p_pad, LegoS32* p_keyboardSet);

// Path of controls.ini (for logs/messages).
const char* CoopControls_GetPath();

// Control presets: 0-3 = gamepad 1-4, 4-7 = keyboard set 1-4.
enum {
	c_coopPresetNone = -1,
	c_coopPresetGamepad1 = 0,
	c_coopPresetKeyboard1 = 4,
	c_coopPresetCount = 8,
};

// The nine race actions, in InputBindingState::Entry::m_events order.
enum {
	c_coopActionLeft = 0,
	c_coopActionRight,
	c_coopActionAccelerate,
	c_coopActionBrake,
	c_coopActionPowerup,
	c_coopActionCamera,
	c_coopActionHud,
	c_coopActionSlide,
	c_coopActionLookback,
	c_coopActionCount
};

// Players who joined on the Versus pick screen use the preset they joined with
// (overrides [players] in controls.ini). c_coopPresetNone clears it.
void CoopControls_SetSessionPreset(LegoU32 p_playerIndex, LegoS32 p_preset);

// Event codes of a preset's nine actions (0 = unbound).
void CoopControls_GetPresetEvents(LegoS32 p_preset, LegoU32 p_events[c_coopActionCount]);

// Binds one action of keyboard set p_set (0-3) to a keyboard event and saves controls.ini.
void CoopControls_SetKeyboardEvent(LegoS32 p_set, LegoS32 p_action, LegoU32 p_event);

// Saves a raw pad event (button or stick/trigger direction) for an action to [gamepadN]
// (p_pad 0-3), which overrides the shared [gamepad] section for that pad.
void CoopControls_SetPadEvent(LegoS32 p_pad, LegoS32 p_action, LegoU32 p_event);

// The pad slot (0-3) a player uses, or -1 for their keyboard set ([players] in controls.ini;
// "auto" = pad N unless another player claims it).
// p_namedOnly: only a pad named in [players] (set by binding a pad button), not "auto".
LegoS32 CoopControls_GetPlayerPad(LegoU32 p_player, LegoBool32 p_namedOnly = FALSE);

// Gives pad p_pad to player p_player only: anyone else using it goes back to their keyboard set.
void CoopControls_AssignPad(LegoU32 p_player, LegoS32 p_pad);

// The controls.ini name of a raw pad event ("A", "RT", "StickUp", "Button12", ...).
// Unknown events give "none".
void CoopControls_GetPadEventName(LegoU32 p_event, char* p_buffer, LegoU32 p_size);

// Uppercase key legend for a preset, two lines separated by '\n'.
void CoopControls_DescribePreset(LegoS32 p_preset, char* p_buffer, LegoU32 p_size);

// Uppercase name of the key or button bound to one action of a preset.
void CoopControls_GetActionName(LegoS32 p_preset, LegoS32 p_action, char* p_buffer, LegoU32 p_size);

// Versus setup chosen on the Versus race screen.
struct CoopVersusSettings {
	LegoU32 m_playerCount; // 2-4
	LegoBool32 m_grandPrix;
	LegoU8 m_lapCount; // 1-5
};
CoopVersusSettings* CoopVersus_GetSettings();

// LegoRacers4K: selects the LEGO Movie font set for the menu and HUD text.
void GameSettings_Load();

#endif // COOPCONTROLS_H

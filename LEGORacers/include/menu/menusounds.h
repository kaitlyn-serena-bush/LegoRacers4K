#ifndef MENUSOUNDS_H
#define MENUSOUNDS_H

#include "types.h"

class SoundGroupBinding;

// [library:audio] LegoRacers4K: the menus' interface sounds, in one place. Each cue names what
// happened (a button press, a selection, turning the car...) and this file decides which sound
// plays and how loud, so every screen sounds the same for the same thing.
enum MenuSoundCue {
	e_menuSoundSelect,      // a button, row or preview becomes the selected one
	e_menuSoundPage,        // a tab, category or page of a grid changes
	e_menuSoundCarTurn,     // Build Car: the car view turns a step
	e_menuSoundCarGrab,     // Build Car: the car view is taken or let go (drag to turn)
	e_menuSoundBrickSelect, // Build Car: a new brick in the hand
	e_menuSoundBrickRemove, // Build Car: a placed brick comes off
	e_menuSoundPaint        // Build Car: a brick takes the paint colour
};

void MenuSound_Play(SoundGroupBinding* p_binding, MenuSoundCue p_cue);

// A page changed and its own control plays the sound: only keeps the new page's selection quiet.
void MenuSound_PageChanged();

// The new page is ready: the quiet counts from here, however long it took to load.
void MenuSound_PageOpened();

// The one button press. Every button calls this when it is pressed, whichever way (click, Enter,
// Esc, a pad button, a button the port draws itself). p_ownSound is the button's own sound from
// the game data (1-based menu sound, 0 = none given); back buttons pass MenuSound_c_back.
// [library:audio] LegoRacers4K: a brick that cannot go where it was put (was the game's sound 18,
// noconnct.pcm).
void MenuSound_PlayDeny(SoundGroupBinding* p_binding);
void MenuSound_PlayPress(SoundGroupBinding* p_binding, LegoU32 p_ownSound);

// Options volume slider: one soft tick per step, the same at every level.
void MenuSound_PlayVolumeStep(SoundGroupBinding* p_binding, LegoS32 p_level);

// Menu sound bank (MENUDATA/GENC0R0.SBK), 1-based like SoundGroupBinding::PlaySoundByIndex.
enum {
	MenuSound_c_activate = 1,
	MenuSound_c_back = 2, // backup.pcm
	MenuSound_c_camAct = 5,
	MenuSound_c_camMove = 6,
	MenuSound_c_disconnect = 13,
	MenuSound_c_highlight = 14,
	MenuSound_c_moveBrick = 16
};

#endif // MENUSOUNDS_H

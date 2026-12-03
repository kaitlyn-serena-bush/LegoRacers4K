#include "menu/menusounds.h"

#include "audio/replacedsounds.h"
#include "audio/sounddata.h"
#include "audio/soundgroupbinding.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

// [library:audio] LegoRacers4K. Volumes are the game's 0-1 sound volumes (before the player's
// sound setting): 1 is full, and each 0.1 below is 3 dB quieter (ConvertVolumeToDirectSound).
// The sounds themselves are Master's picks, one per game sound file (audio/replacedsounds.cpp).

namespace
{
const LegoFloat c_fullVolume = 1.0f;  // the LEGO sounds are levelled in their samples
const LegoFloat c_pageVolume = 0.85f; // -4.5 dB: a soft swish (Master: slightly louder)
const LegoFloat c_paintVolume = 0.9f;
const LegoFloat c_volumeStepVolume = 0.85f;

const LegoS32 c_sampleRate = 22050;

// RACERS_SOUND_LOG=1 logs every interface sound ("Sound: <what> <volume>"), for tests.
void LogSound(const char* p_what, LegoS32 p_value, LegoFloat p_volume)
{
	static int s_log = -1;
	if (s_log < 0) {
		const char* env = SDL_getenv("RACERS_SOUND_LOG");
		s_log = env && *env && *env != '0';
	}
	if (s_log) {
		SDL_Log("Sound: %s %d %.2f", p_what, static_cast<int>(p_value), static_cast<double>(p_volume));
	}
}

// Paint: a short, soft spray can "psst" (Master, 12-01: the spray can from their samples, softened).
#include "paintspray.inc"
SoundData* PaintSound()
{
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	if (!s_made) {
		s_made = TRUE;
		s_sound.LoadSamples(
			c_paintSpraySamples,
			sizeof(c_paintSpraySamples) / sizeof(c_paintSpraySamples[0]),
			c_sampleRate
		);
	}
	return &s_sound;
}

void PlayFile(SoundGroupBinding* p_binding, const LegoChar* p_file, LegoFloat p_volume)
{
	if (p_binding) {
		p_binding->PlaySoundDataAtVolume(ReplacedSound_Get(p_file), p_volume);
	}
}
} // namespace

void MenuSound_PlayDeny(SoundGroupBinding* p_binding)
{
	LogSound("deny", 0, 1.0f);
	PlayFile(p_binding, "noconnct.pcm", c_fullVolume);
}

void MenuSound_Play(SoundGroupBinding* p_binding, MenuSoundCue p_cue)
{
	if (!p_binding) {
		return;
	}
	static const char* const c_names[] =
		{"select", "page", "car-turn", "car-grab", "brick-select", "brick-remove", "paint"};
	LogSound(c_names[p_cue], 0, 0.0f);
	switch (p_cue) {
	case e_menuSoundSelect: {
		// A screen that opens can select several things in the same moment: one sound, not a stack
		// of them (four at once were four times as loud).
		static Uint64 s_lastSelectMs = 0;
		Uint64 now = SDL_GetTicks();
		if (!s_lastSelectMs || now - s_lastSelectMs >= 30) {
			PlayFile(p_binding, "hilight1.pcm", c_fullVolume);
		}
		s_lastSelectMs = now;
		break;
	}
	case e_menuSoundPage:
		PlayFile(p_binding, "cammove.pcm", c_pageVolume);
		break;
	case e_menuSoundCarTurn:
	case e_menuSoundCarGrab:
		break; // Master, 12-01: turning the car makes no sound
	case e_menuSoundBrickSelect:
		PlayFile(p_binding, "movbrick.pcm", c_fullVolume);
		break;
	case e_menuSoundBrickRemove:
		PlayFile(p_binding, "discnnct.pcm", c_fullVolume);
		break;
	case e_menuSoundPaint:
		p_binding->PlaySoundDataAtVolume(PaintSound(), c_paintVolume);
		break;
	}
}

void MenuSound_PlayPress(SoundGroupBinding* p_binding, LegoU32 p_ownSound)
{
	// A press that runs a screen's own handler and also releases a button reaches here twice in
	// the same moment: one press, one sound.
	static Uint64 s_lastPressMs = 0;
	Uint64 now = SDL_GetTicks();
	if (s_lastPressMs && now - s_lastPressMs < 60) {
		return;
	}
	s_lastPressMs = now;
	LogSound("press", static_cast<LegoS32>(p_ownSound), c_fullVolume);
	// Every menu button (BACK, OPTIONS, a screen's own buttons) plays the same click.
	PlayFile(p_binding, "activate.pcm", c_fullVolume);
}

void MenuSound_PlayVolumeStep(SoundGroupBinding* p_binding, LegoS32 p_level)
{
	LogSound("volume-step", p_level, c_volumeStepVolume);
	PlayFile(p_binding, "slider2.pcm", c_volumeStepVolume);
}

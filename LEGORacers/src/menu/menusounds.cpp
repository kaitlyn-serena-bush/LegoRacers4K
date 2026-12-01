#include "menu/menusounds.h"

#include "audio/sounddata.h"
#include "audio/soundgroupbinding.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <math.h>

// [library:audio] LegoRacers4K. Volumes are the game's 0-1 sound volumes (before the player's
// sound setting): 1 is full, and each 0.1 below is 3 dB quieter (ConvertVolumeToDirectSound).
// Master's notes (12-01): selection, brick select, brick removal and turning the car softer;
// page and tab changes very subtle; painting a sound of its own; volume steps not harsh.
// Later (12-01): "softer" means less sharp, not quieter: those sounds now play rounded (Rounded:
// the bright top taken off and the click of the first moment smoothed) at close to the game's own
// level; the volume step keeps one pitch at every level.

namespace
{
const LegoFloat c_pressVolume = 1.0f;       // as the game had it
const LegoFloat c_selectVolume = 0.9f;      // -3 dB (rounded)
const LegoFloat c_pageVolume = 0.85f;       // -4.5 dB: a soft swish (Master: slightly louder)
const LegoFloat c_brickSelectVolume = 0.9f; // -3 dB (rounded)
const LegoFloat c_brickRemoveVolume = 0.9f; // -3 dB (rounded)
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
const LegoFloat c_pi = 3.14159265f;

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

// A game sound made less sharp: mixed to mono, a gentle 12 dB/octave low-pass from about 1.8 kHz
// (the hard, clicky top of the game's interface samples), a 6 ms fade-in so the first moment does
// not snap, and the peak put back where it was (rounder, not quieter). Made once per sound.
SoundData* Rounded(SoundGroupBinding* p_binding, LegoU32 p_index)
{
	enum {
		c_max = 8
	};
	static SoundData* s_from[c_max];
	static SoundData s_made[c_max];
	static LegoS32 s_count = 0;
	SoundData* source = p_binding->GetSoundDataAt(p_index);
	if (!source || !source->IsLoaded() || source->GetBitsPerSample() != 16) {
		return source;
	}
	for (LegoS32 i = 0; i < s_count; i++) {
		if (s_from[i] == source) {
			return &s_made[i];
		}
	}
	if (s_count == c_max) {
		return source;
	}
	LegoU32 bytes = source->GetDecodedSize() << source->GetShift();
	LegoS32 channels = source->GetChannelCount() ? source->GetChannelCount() : 1;
	LegoS32 rate = source->GetSampleRate() << source->GetShift();
	LegoU32 count = bytes / (2 * channels);
	if (!count || rate <= 0) {
		return source;
	}
	LegoS16* decoded = new LegoS16[bytes / 2 + 1];
	LegoS16* out = new LegoS16[count];
	source->Decode(decoded);
	LegoFloat coefficient = 1.0f - expf(-2.0f * c_pi * 1800.0f / static_cast<LegoFloat>(rate));
	LegoFloat stage1 = 0.0f;
	LegoFloat stage2 = 0.0f;
	LegoFloat peakIn = 0.0f;
	LegoFloat peakOut = 0.0f;
	LegoFloat* filtered = new LegoFloat[count];
	for (LegoU32 i = 0; i < count; i++) {
		LegoFloat sample = 0.0f;
		for (LegoS32 c = 0; c < channels; c++) {
			sample += decoded[i * channels + c];
		}
		sample /= static_cast<LegoFloat>(channels);
		peakIn = fabsf(sample) > peakIn ? fabsf(sample) : peakIn;
		stage1 += coefficient * (sample - stage1);
		stage2 += coefficient * (stage1 - stage2);
		LegoFloat t = static_cast<LegoFloat>(i) / static_cast<LegoFloat>(rate);
		filtered[i] = stage2 * (t < 0.006f ? t / 0.006f : 1.0f);
		peakOut = fabsf(filtered[i]) > peakOut ? fabsf(filtered[i]) : peakOut;
	}
	LegoFloat gain = peakOut > 0.0f ? peakIn / peakOut : 1.0f;
	if (gain > 4.0f) {
		gain = 4.0f;
	}
	for (LegoU32 i = 0; i < count; i++) {
		LegoFloat v = filtered[i] * gain;
		out[i] = static_cast<LegoS16>(v > 32767.0f ? 32767.0f : (v < -32768.0f ? -32768.0f : v));
	}
	s_made[s_count].LoadSamples(out, count, rate);
	s_from[s_count] = source;
	delete[] filtered;
	delete[] out;
	delete[] decoded;
	return &s_made[s_count++];
}
// Menus (Master, 12-01, from Freesound, CC0): one hover sound, and the same sound pitched up for
// clicking any menu button (BACK too) and for the option sliders. A brick that cannot go where it
// was put plays "deny place".
#include "brickpop.inc"
#include "denyplace.inc"
#include "menuhover.inc"
#include "menuselect.inc"
#include "pagewoosh.inc"
SoundData* EmbeddedSound(SoundData* p_sound, LegoBool32* p_made, const LegoS16* p_samples, LegoU32 p_count)
{
	if (!*p_made) {
		*p_made = TRUE;
		p_sound->LoadSamples(p_samples, p_count, c_sampleRate);
	}
	return p_sound;
}

SoundData* MenuHover()
{
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	return EmbeddedSound(
		&s_sound,
		&s_made,
		c_menuHoverSamples,
		sizeof(c_menuHoverSamples) / sizeof(c_menuHoverSamples[0])
	);
}

SoundData* MenuSelect()
{
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	return EmbeddedSound(
		&s_sound,
		&s_made,
		c_menuSelectSamples,
		sizeof(c_menuSelectSamples) / sizeof(c_menuSelectSamples[0])
	);
}

SoundData* PageWoosh()
{
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	return EmbeddedSound(
		&s_sound,
		&s_made,
		c_pageWooshSamples,
		sizeof(c_pageWooshSamples) / sizeof(c_pageWooshSamples[0])
	);
}

SoundData* BrickPop()
{
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	return EmbeddedSound(
		&s_sound,
		&s_made,
		c_brickPopSamples,
		sizeof(c_brickPopSamples) / sizeof(c_brickPopSamples[0])
	);
}

SoundData* DenyPlace()
{
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	return EmbeddedSound(
		&s_sound,
		&s_made,
		c_denyPlaceSamples,
		sizeof(c_denyPlaceSamples) / sizeof(c_denyPlaceSamples[0])
	);
}
} // namespace

void MenuSound_PlayDeny(SoundGroupBinding* p_binding)
{
	LogSound("deny", 0, 1.0f);
	if (p_binding) {
		p_binding->PlaySoundDataAtVolume(DenyPlace(), 1.0f);
	}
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
	case e_menuSoundSelect:
		p_binding->PlaySoundDataAtVolume(MenuHover(), c_selectVolume);
		break;
	case e_menuSoundPage:
		p_binding->PlaySoundDataAtVolume(PageWoosh(), c_pageVolume);
		break;
	case e_menuSoundCarTurn:
	case e_menuSoundCarGrab:
		break; // Master, 12-01: turning the car makes no sound
	case e_menuSoundBrickSelect:
		p_binding->PlaySoundDataAtVolume(BrickPop(), c_brickSelectVolume);
		break;
	case e_menuSoundBrickRemove:
		p_binding->PlaySoundDataAtVolume(Rounded(p_binding, MenuSound_c_disconnect), c_brickRemoveVolume);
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
	LogSound("press", static_cast<LegoS32>(p_ownSound), c_pressVolume);
	// Every menu button (BACK, OPTIONS, a screen's own buttons) plays the same select sound.
	(void) p_ownSound;
	if (p_binding) {
		p_binding->PlaySoundDataAtVolume(MenuSelect(), c_pressVolume);
	}
}

void MenuSound_PlayVolumeStep(SoundGroupBinding* p_binding, LegoS32 p_level)
{
	LogSound("volume-step", p_level, c_volumeStepVolume);
	if (p_binding) {
		p_binding->PlaySoundDataAtVolume(MenuSelect(), c_volumeStepVolume);
	}
}

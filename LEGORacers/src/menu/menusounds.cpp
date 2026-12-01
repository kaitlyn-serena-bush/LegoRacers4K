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
const LegoFloat c_pageVolume = 0.6f;        // -12 dB (rounded): only just there
const LegoFloat c_carTurnVolume = 0.9f;     // -3 dB (rounded)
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

// Paint: a short soft spray, like a brush dab of colour: band-limited noise with a quick rise
// and fall, over a small low "pat" so it feels like it lands on the brick.
SoundData* PaintSound()
{
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	if (!s_made) {
		s_made = TRUE;
		const LegoS32 count = c_sampleRate * 14 / 100; // 140 ms
		static LegoS16 s_samples[c_sampleRate * 14 / 100];
		LegoFloat buffer[c_sampleRate * 14 / 100];
		LegoU32 seed = 0x2545f491u;
		LegoFloat low = 0.0f;
		LegoFloat lowSlow = 0.0f;
		LegoFloat peak = 0.0f;
		for (LegoS32 i = 0; i < count; i++) {
			LegoFloat t = static_cast<LegoFloat>(i) / c_sampleRate;
			seed = seed * 1664525u + 1013904223u;
			LegoFloat noise = static_cast<LegoFloat>((seed >> 9) & 0xffff) / 32768.0f - 1.0f;
			low += 0.55f * (noise - low);       // keeps it below ~4 kHz: no hiss
			lowSlow += 0.08f * (low - lowSlow); // and above ~300 Hz: no rumble
			LegoFloat spray = low - lowSlow;
			LegoFloat rise = t < 0.012f ? t / 0.012f : 1.0f;
			LegoFloat sprayEnv = rise * expf(-(t > 0.012f ? t - 0.012f : 0.0f) / 0.038f);
			LegoFloat pat = sinf(2.0f * c_pi * (240.0f - 500.0f * t) * t) * expf(-t / 0.025f);
			buffer[i] = spray * sprayEnv + 0.35f * pat * (t < 0.003f ? t / 0.003f : 1.0f);
			if (fabsf(buffer[i]) > peak) {
				peak = fabsf(buffer[i]);
			}
		}
		LegoFloat scale = peak > 0.0f ? 0.6f * 32767.0f / peak : 0.0f;
		for (LegoS32 i = 0; i < count; i++) {
			s_samples[i] = static_cast<LegoS16>(buffer[i] * scale);
		}
		s_sound.LoadSamples(s_samples, count, c_sampleRate);
	}
	return &s_sound;
}

// Volume step: a round wooden-ish tick (sine with a little second harmonic, fast decay), the same
// 620 Hz at every level (Master: the pitch should not change with the level). Made once.
SoundData* VolumeTick()
{
	enum {
		c_count = c_sampleRate * 6 / 100 // 60 ms
	};
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	static LegoS16 s_samples[c_count];
	if (!s_made) {
		s_made = TRUE;
		const LegoFloat frequency = 620.0f;
		for (LegoS32 i = 0; i < c_count; i++) {
			LegoFloat t = static_cast<LegoFloat>(i) / c_sampleRate;
			LegoFloat env = (t < 0.002f ? t / 0.002f : 1.0f) * expf(-t / 0.014f);
			LegoFloat wave = sinf(2.0f * c_pi * frequency * t) + 0.18f * sinf(4.0f * c_pi * frequency * t);
			s_samples[i] = static_cast<LegoS16>(0.5f * 32767.0f * env * wave / 1.18f);
		}
		s_sound.LoadSamples(s_samples, c_count, c_sampleRate);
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
// BACK (and Esc): a simple wooden click (Master, 12-01: "a simple click sound", from their samples).
#include "backclick.inc"
SoundData* BackClick()
{
	static SoundData s_sound;
	static LegoBool32 s_made = FALSE;
	if (!s_made) {
		s_made = TRUE;
		s_sound
			.LoadSamples(c_backClickSamples, sizeof(c_backClickSamples) / sizeof(c_backClickSamples[0]), c_sampleRate);
	}
	return &s_sound;
}
} // namespace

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
		p_binding->PlaySoundDataAtVolume(Rounded(p_binding, MenuSound_c_highlight), c_selectVolume);
		break;
	case e_menuSoundPage:
		p_binding->PlaySoundDataAtVolume(Rounded(p_binding, MenuSound_c_highlight), c_pageVolume);
		break;
	case e_menuSoundCarTurn:
		p_binding->PlaySoundDataAtVolume(Rounded(p_binding, MenuSound_c_camMove), c_carTurnVolume);
		break;
	case e_menuSoundCarGrab:
		p_binding->PlaySoundDataAtVolume(Rounded(p_binding, MenuSound_c_camAct), c_carTurnVolume);
		break;
	case e_menuSoundBrickSelect:
		p_binding->PlaySoundDataAtVolume(Rounded(p_binding, MenuSound_c_moveBrick), c_brickSelectVolume);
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
	if (p_binding) {
		if (p_ownSound == MenuSound_c_back) {
			p_binding->PlaySoundDataAtVolume(BackClick(), c_pressVolume);
		}
		else {
			p_binding->PlaySoundAtVolume(p_ownSound ? p_ownSound : MenuSound_c_activate, c_pressVolume);
		}
	}
}

void MenuSound_PlayVolumeStep(SoundGroupBinding* p_binding, LegoS32 p_level)
{
	LogSound("volume-step", p_level, c_volumeStepVolume);
	if (p_binding) {
		p_binding->PlaySoundDataAtVolume(VolumeTick(), c_volumeStepVolume);
	}
}

#include "audio/replacedsounds.h"

#include "audio/sounddata.h"

#include <SDL3/SDL_stdinc.h>

namespace
{
#include "../menu/menusoundsamples.inc"

struct Replacement {
	const LegoChar* m_file;
	const LegoS16* m_samples;
	LegoU32 m_count;
};

const LegoS32 c_sampleRate = 44100;

#define REPLACEMENT(file, samples) {file, samples, sizeof(samples) / sizeof(samples[0])}

const Replacement c_replacements[] = {
	REPLACEMENT("hilight1.pcm", c_hoverSamples),     // button hover
	REPLACEMENT("activate.pcm", c_clickSamples),     // button click
	REPLACEMENT("backup.pcm", c_clickSamples),       // BACK
	REPLACEMENT("movbrick.pcm", c_pickSamples),      // picking a brick, racer or part
	REPLACEMENT("connect.pcm", c_snapOnSamples),     // a brick snaps on
	REPLACEMENT("discnnct.pcm", c_takeOffSamples),   // a brick comes off
	REPLACEMENT("rotatepc.pcm", c_rotateSamples),    // rotating a brick, undo and redo
	REPLACEMENT("noconnct.pcm", c_denyPlaceSamples), // a brick that cannot go there
	REPLACEMENT("cammove.pcm", c_tabsSamples),       // tabs and pages
	REPLACEMENT("slider2.pcm", c_tabsSamples),       // the arrow pickers: circuits, races, time trial, players, laps
	REPLACEMENT("slider.pcm", c_sliderSamples),      // the Options sliders (not a file of the game\'s)
	REPLACEMENT("paint.pcm", c_paintSamples),        // painting a brick (not a file of the game's)
};

const LegoS32 c_replacementCount = sizeof(c_replacements) / sizeof(c_replacements[0]);

LegoS32 Find(const LegoChar* p_path)
{
	const LegoChar* name = p_path;
	for (const LegoChar* c = p_path; *c; c++) {
		if (*c == '\\' || *c == '/') {
			name = c + 1;
		}
	}
	for (LegoS32 i = 0; i < c_replacementCount; i++) {
		if (!SDL_strcasecmp(name, c_replacements[i].m_file)) {
			return i;
		}
	}
	return -1;
}
} // namespace

LegoBool32 ReplacedSound_Load(const LegoChar* p_path, SoundData* p_data)
{
	LegoS32 i = Find(p_path);
	return i >= 0 && p_data->LoadSamples(c_replacements[i].m_samples, c_replacements[i].m_count, c_sampleRate);
}

SoundData* ReplacedSound_Get(const LegoChar* p_file)
{
	static SoundData s_sounds[c_replacementCount];
	LegoS32 i = Find(p_file);
	if (i < 0 || (!s_sounds[i].IsLoaded() && !ReplacedSound_Load(p_file, &s_sounds[i]))) {
		return NULL;
	}
	return &s_sounds[i];
}

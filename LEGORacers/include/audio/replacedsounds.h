#ifndef REPLACEDSOUNDS_H
#define REPLACEDSOUNDS_H

#include "types.h"

class SoundData;

// [library:audio] LegoRacers4K: the menu sound files that play a new sound instead. A replacement
// belongs to the file, so it plays everywhere the game uses that file (SoundData::Load asks here).

// Loads the replacement of the file p_path into p_data. FALSE: the file has none.
LegoBool32 ReplacedSound_Load(const LegoChar* p_path, SoundData* p_data);

// The replacement of a file by name ("activate.pcm"), for a sound played without a sound bank.
SoundData* ReplacedSound_Get(const LegoChar* p_file);

#endif // REPLACEDSOUNDS_H

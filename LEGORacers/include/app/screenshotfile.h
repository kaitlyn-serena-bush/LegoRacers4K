#ifndef SCREENSHOTFILE_H
#define SCREENSHOTFILE_H

// [library:filesystem] LegoRacers4K: Print Screen (MenuManager::TakeScreenshot,
// RaceSession::TakeScreenshot) saves the frame on screen, at the display's resolution, as
// Screenshots/LEGO<n>.png in the user data folder with the saves, as everything else the game
// writes. The original read the 640x480 software render target (in this port only a stale menu
// picture; the frame is drawn on the GPU) and wrote LEGO<n>.bmp into the game data folder.

#include "types.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>
#include <miniwin/miniwinapp.h>
#include <miniwin/windows.h>

// Asks for a picture of the next presented frame under the first unused name (n from 0 to
// p_maxIndex; names asked for earlier in this run count as used, as their files may still be
// being written). Does nothing when every name is taken.
inline void Screenshot_Take(LegoU32 p_maxIndex)
{
	static LegoU32 s_nextIndex = 0;

	char folder[1024];
	MiniwinUserFilePath("Screenshots/", folder, sizeof(folder));

	for (LegoU32 index = s_nextIndex; index <= p_maxIndex; index++) {
		char path[1100];
		SDL_snprintf(path, sizeof(path), "%sLEGO%u.png", folder, index);
		SDL_PathInfo info;
		if (!SDL_GetPathInfo(path, &info)) {
			s_nextIndex = index + 1;
			MiniwinScreenshot_Save(path);
			return;
		}
	}
}

#endif // SCREENSHOTFILE_H

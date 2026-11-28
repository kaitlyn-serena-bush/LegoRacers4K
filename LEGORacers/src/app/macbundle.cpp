// LegoRacers4K: macOS .app bundle support ([library:filesystem]).
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <SDL3/SDL.h>
#include <dlfcn.h>
#include <stdlib.h>

// [library:filesystem] The folder holding the running .app. A downloaded app that wasn't
// moved by Finder runs from a read-only translocated copy; ask Security.framework for the
// original location so the data folder next to it is found.
static bool MacAppFolder(char* p_out, size_t p_size)
{
	const char* base = SDL_GetBasePath();
	const char* mark = base ? SDL_strstr(base, ".app/Contents/Resources") : NULL;
	if (!mark) {
		return false;
	}
	char app[1024];
	SDL_strlcpy(app, base, SDL_min(sizeof(app), (size_t) (mark - base) + 5));

	typedef Boolean (*IsTranslocatedFn)(CFURLRef, bool*, CFErrorRef*);
	typedef CFURLRef (*OriginalPathFn)(CFURLRef, CFErrorRef*);
	if (void* security = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY)) {
		IsTranslocatedFn isTranslocated = (IsTranslocatedFn) dlsym(security, "SecTranslocateIsTranslocatedURL");
		OriginalPathFn originalPath = (OriginalPathFn) dlsym(security, "SecTranslocateCreateOriginalPathForURL");
		CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) app, SDL_strlen(app), true);
		bool translocated = false;
		if (url && isTranslocated && originalPath && isTranslocated(url, &translocated, NULL) && translocated) {
			if (CFURLRef original = originalPath(url, NULL)) {
				CFURLGetFileSystemRepresentation(original, true, (UInt8*) app, sizeof(app));
				CFRelease(original);
			}
		}
		if (url) {
			CFRelease(url);
		}
	}
	char* slash = SDL_strrchr(app, '/');
	if (slash && slash[1] == '\0') {
		*slash = '\0';
		slash = SDL_strrchr(app, '/');
	}
	if (!slash) {
		return false;
	}
	slash[1] = '\0';
	SDL_strlcpy(p_out, app, p_size);
	return true;
}

bool MacBundleDataDir(char* p_out, size_t p_size)
{
	char folder[1024];
	if (!MacAppFolder(folder, sizeof(folder))) {
		return false;
	}
	SDL_snprintf(p_out, p_size, "%sLEGO Racers 4K Data/", folder);
	SDL_PathInfo info;
	if (SDL_GetPathInfo(p_out, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
		return true;
	}
	SDL_ShowSimpleMessageBox(
		SDL_MESSAGEBOX_ERROR,
		"LEGO Racers 4K",
		"The \"LEGO Racers 4K Data\" folder wasn't found. Keep it in the same folder as the LEGO Racers 4K app.",
		NULL
	);
	exit(1);
}
#endif

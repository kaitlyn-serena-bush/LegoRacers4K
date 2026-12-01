// [library:3d] Still pictures of parts of the screen (the race pickers' preview grid).
//
// The game renders a 3D preview into a screen area once; MiniwinStill_Capture asks for that area
// to be read back when the frame is presented (MiniwinStill_Service, called from each backend's
// Present after the frame-dump hook, while the scene target still holds the frame). The pixels
// become a backend texture the first time the still is drawn, and MiniwinStill_Draw draws it at
// that point of a later frame, in game coordinates (shifted into the widescreen canvas like every
// game draw). Captures and draws happen on the game thread.
//
// The exe and GolDP each link their own copy of miniwin (separate globals on Windows): the game asks
// for captures from the exe while the backend (and its Present) lives in GolDP, so all state, the
// backend included, is one object reached through SDL's global properties.
//
// Named stills are kept on disk as PNG. The game ships with every picture already made
// (tools/make-stills.sh runs the game headless over every picker screen before a release), kept
// with the game's art in stills/ beside the HD folder (game data, not user data), so the pickers
// never wait for one; a picture missing from that set (or too small for this screen) is taken on
// the first visit and kept in "User Data/stills/" next to the exe (written on a thread). The file name holds only the
// HD switch, the name and c_stillsVersion (raise it when the previews' look changes): a picture kept from another
// screen size is drawn scaled, unless it is too small for this one. All kept pictures are read on a thread at startup
// and made into textures a few per frame, so even the first visit of a run opens with every picture in place.

#include "renderbackend.h"

#include <SDL3/SDL.h>
#include <map>
#include <miniwin/hdtexture.h>
#include <miniwin/miniwinapp.h>
#include <miniwin/windows.h>
#include <string>
#include <vector>

namespace
{

struct Still {
	// Requested area, in canvas coordinates (game x + wide extra).
	float m_x = 0.f;
	float m_y = 0.f;
	float m_w = 0.f;
	float m_h = 0.f;
	bool m_captured = false;
	bool m_fromDisk = false; // kept from an earlier run: shown at any screen size
	int m_scaleKey = 0;      // the presented frame's size when captured (see ScaleKey)
	int m_width = 0;
	int m_height = 0;
	std::vector<Uint8> m_rgba; // until the texture is made
	Uint32 m_texture = 0;
	std::string m_file; // where to keep the picture once taken (named stills)
};

// A picture read from disk at startup (see PreloadThread), waiting for MiniwinStill_Load.
struct Preloaded {
	int m_width = 0;
	int m_height = 0;
	std::vector<Uint8> m_rgba; // kept after the texture is made, for a picture asked for again
	Uint32 m_texture = 0;
	bool m_given = false; // its texture went to a still: the next one makes its own from m_rgba
};

struct StillState {
	std::map<int, Still> m_stills;
	int m_nextId = 1;
	bool m_pending = false;
	MiniwinRenderBackend* m_backend = nullptr;    // the presenting backend (GolDP's on Windows)
	SDL_AtomicInt m_preloadStage = {0};           // 0 not started, 1 reading, 2 read (m_preloaded is ours)
	std::map<std::string, Preloaded> m_preloaded; // by file
	std::string m_screenshotFile;                 // MiniwinScreenshot_Save: picture of the next frame
};

const int c_stillsVersion = 1;

#define MINIWIN_PROP_STILLS "miniwin.stills"

StillState& State()
{
	SDL_PropertiesID props = SDL_GetGlobalProperties();
	StillState* state = (StillState*) SDL_GetPointerProperty(props, MINIWIN_PROP_STILLS, nullptr);
	if (!state) {
		state = new StillState; // never destroyed: shared by both modules for the whole run
		SDL_SetPointerProperty(props, MINIWIN_PROP_STILLS, state);
	}
	return *state;
}

MiniwinRenderBackend* Backend()
{
	// The backend that presents frames (it registers itself in MiniwinStill_Service).
	MiniwinRenderBackend* backend = State().m_backend;
	return backend ? backend : MiniwinBackend_Get();
}

int ScaleKey(MiniwinRenderBackend* p_backend)
{
	return p_backend ? (p_backend->m_vpW << 16) ^ (p_backend->m_vpH << 2) ^ p_backend->m_width : 0;
}

// Where pictures taken at run time are kept: "User Data/stills/" next to the exe, or
// RACERS_STILLS_DIR (tools/make-stills.sh writes the shipped set there).
std::string CacheDir()
{
	const char* dir = SDL_getenv("RACERS_STILLS_DIR");
	if (dir && *dir) {
		std::string path = dir;
		if (path.back() != '/' && path.back() != '\\') {
			path += '/';
		}
		return path;
	}
	char path[1024];
	MiniwinUserFilePath("stills/", path, sizeof(path));
	return path;
}

// The shipped set is game data, not user data: it sits with the HD art, in stills/ beside the HD
// folder (LegoRacersArt/stills, or "LEGO Racers 4K Data/stills"), else stills/ in the game data
// folder. Empty when there is none, or under RACERS_STILLS_DIR (make-stills.sh reads nothing).
std::string ShippedDir()
{
	const char* custom = SDL_getenv("RACERS_STILLS_DIR");
	if (custom && *custom) {
		return std::string();
	}
	std::vector<std::string> candidates;
	std::string hd = MiniwinHdRootDir();
	while (!hd.empty() && (hd.back() == '/' || hd.back() == '\\')) {
		hd.pop_back();
	}
	size_t slash = hd.find_last_of("/\\");
	if (slash != std::string::npos) {
		candidates.push_back(hd.substr(0, slash + 1) + "stills/");
	}
	candidates.push_back("stills/");
	for (const std::string& dir : candidates) {
		SDL_PathInfo info;
		if (SDL_GetPathInfo(dir.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
			return dir;
		}
	}
	return std::string();
}

// The picture's file name (the HD switch, the name and c_stillsVersion).
std::string StillName(const char* p_name)
{
	if (!p_name || !*p_name) {
		return std::string();
	}
	char name[256];
	SDL_snprintf(
		name,
		sizeof(name),
		"%s-%s-v%d.png",
		SDL_getenv("RACERS_NO_HD") ? "orig" : "hd",
		p_name,
		c_stillsVersion
	);
	for (char* c = name; *c; ++c) {
		if (*c == ' ' || *c == ':' || *c == '/' || *c == '\\') {
			*c = '_';
		}
	}
	return name;
}

// Where a newly taken picture is kept.
std::string StillFile(const char* p_name)
{
	std::string name = StillName(p_name);
	return name.empty() ? name : CacheDir() + name;
}

// Reads a kept picture as RGBA32 rows (no padding).
bool DecodeStill(const std::string& p_file, Preloaded* p_out)
{
	SDL_Surface* loaded = SDL_LoadPNG(p_file.c_str());
	if (!loaded) {
		return false;
	}
	SDL_Surface* rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
	SDL_DestroySurface(loaded);
	if (!rgba) {
		return false;
	}
	p_out->m_width = rgba->w;
	p_out->m_height = rgba->h;
	p_out->m_rgba.resize((size_t) rgba->w * rgba->h * 4);
	for (int y = 0; y < rgba->h; y++) {
		SDL_memcpy(
			p_out->m_rgba.data() + (size_t) y * rgba->w * 4,
			(const Uint8*) rgba->pixels + (size_t) y * rgba->pitch,
			(size_t) rgba->w * 4
		);
	}
	SDL_DestroySurface(rgba);
	return true;
}

std::string BaseName(const char* p_path)
{
	std::string name = p_path;
	size_t slash = name.find_last_of("/\\");
	return slash == std::string::npos ? name : name.substr(slash + 1);
}

// Reads every picture of this HD switch and version in p_dir into m_preloaded (by file name; a later
// folder's copy replaces an earlier one's).
int ReadStills(const std::string& p_dir)
{
	StillState& state = State();
	int count = 0;
	char suffix[16];
	SDL_snprintf(suffix, sizeof(suffix), "-v%d.png", c_stillsVersion);
	const char* prefix = SDL_getenv("RACERS_NO_HD") ? "orig-" : "hd-";
	char** names = SDL_GlobDirectory(p_dir.c_str(), "*.png", 0, &count);
	int read = 0;
	for (int i = 0; names && i < count; i++) {
		std::string name = BaseName(names[i]);
		bool current = name.size() > SDL_strlen(suffix) &&
					   name.compare(name.size() - SDL_strlen(suffix), std::string::npos, suffix) == 0;
		if (!current || name.rfind(prefix, 0) != 0) {
			continue;
		}
		Preloaded picture;
		if (DecodeStill(p_dir + name, &picture)) {
			state.m_preloaded[name] = std::move(picture);
			read++;
		}
	}
	SDL_free(names);
	return read;
}

// Reads every picture of this HD switch and version: the shipped set (made before release by
// tools/make-stills.sh, kept with the game data), then any taken since for a picture missing from
// it or too small for this screen (User Data). Removes the .bmp pictures earlier builds kept. With
// RACERS_STILLS_RETAKE set (make-stills.sh) nothing is read, so every picture is taken again.
int SDLCALL PreloadThread(void*)
{
	StillState& state = State();
	std::string dir = CacheDir();
	Uint64 start = SDL_GetTicksNS();
	int count = 0;
	char** old = SDL_GlobDirectory(dir.c_str(), "*.bmp", 0, &count);
	for (int i = 0; old && i < count; i++) {
		SDL_RemovePath((dir + BaseName(old[i])).c_str());
	}
	SDL_free(old);
	if (SDL_getenv("RACERS_STILLS_RETAKE")) {
		SDL_SetAtomicInt(&state.m_preloadStage, 2);
		return 0;
	}
	std::string shipped = ShippedDir();
	int fromShipped = shipped.empty() ? 0 : ReadStills(shipped);
	int fromCache = ReadStills(dir);
	SDL_Log(
		"Stills: read %d shipped pictures (%s) and %d taken here in %.1f ms",
		fromShipped,
		shipped.empty() ? "none found" : shipped.c_str(),
		fromCache,
		(double) (SDL_GetTicksNS() - start) / 1e6
	);
	SDL_SetAtomicInt(&state.m_preloadStage, 2);
	return 0;
}

// Makes textures of the read pictures, two per frame (each is under 3 ms at 4K).
void UploadPreloaded(MiniwinRenderBackend* p_backend)
{
	StillState& state = State();
	if (SDL_GetAtomicInt(&state.m_preloadStage) != 2) {
		return;
	}
	int made = 0;
	for (auto& entry : state.m_preloaded) {
		Preloaded& picture = entry.second;
		if (picture.m_texture || picture.m_given || picture.m_rgba.empty()) {
			continue;
		}
		picture.m_texture = p_backend->CreateTexture(picture.m_width, picture.m_height, picture.m_rgba.data(), true);
		if (++made == 2) {
			return;
		}
	}
}

struct SaveJob {
	std::string m_file;
	std::vector<Uint8> m_rgba;
	int m_width;
	int m_height;
};

int SDLCALL SaveJobThread(void* p_job)
{
	SaveJob* job = (SaveJob*) p_job;
	std::string dir = job->m_file.substr(0, job->m_file.find_last_of('/'));
	SDL_CreateDirectory(dir.c_str());
	SDL_Surface* surface = SDL_CreateSurfaceFrom(
		job->m_width,
		job->m_height,
		SDL_PIXELFORMAT_RGBA32,
		(void*) job->m_rgba.data(),
		job->m_width * 4
	);
	if (surface) {
		SDL_SavePNG(surface, job->m_file.c_str());
		SDL_DestroySurface(surface);
	}
	delete job;
	return 0;
}

// Written on a thread of its own, so the frame never waits for the disk.
void SaveStill(const Still& p_still)
{
	if (p_still.m_file.empty() || p_still.m_rgba.empty()) {
		return;
	}
	SaveJob* job = new SaveJob{p_still.m_file, p_still.m_rgba, p_still.m_width, p_still.m_height};
	SDL_Thread* thread = SDL_CreateThread(SaveJobThread, "still save", job);
	if (thread) {
		SDL_DetachThread(thread);
	}
	else {
		SaveJobThread(job);
	}
}

// The whole presented frame at the scene resolution, as PNG, written on a thread of its own.
void SaveScreenshot(MiniwinRenderBackend* p_backend, const std::string& p_file)
{
	SDL_Surface* shot = p_backend->ReadBackbuffer();
	SDL_Surface* rgba = shot ? SDL_ConvertSurface(shot, SDL_PIXELFORMAT_RGBA32) : nullptr;
	SDL_DestroySurface(shot);
	if (!rgba) {
		SDL_Log("Screenshot: could not read the frame back: %s", SDL_GetError());
		return;
	}
	SaveJob* job = new SaveJob{p_file, std::vector<Uint8>((size_t) rgba->w * rgba->h * 4), rgba->w, rgba->h};
	for (int y = 0; y < rgba->h; y++) {
		SDL_memcpy(
			&job->m_rgba[(size_t) y * rgba->w * 4],
			(const Uint8*) rgba->pixels + (size_t) y * rgba->pitch,
			(size_t) rgba->w * 4
		);
	}
	SDL_DestroySurface(rgba);
	SDL_Log("Screenshot: %dx%d to %s", job->m_width, job->m_height, p_file.c_str());
	SDL_Thread* thread = SDL_CreateThread(SaveJobThread, "screenshot save", job);
	if (thread) {
		SDL_DetachThread(thread);
	}
	else {
		SaveJobThread(job);
	}
}

void Draw(MiniwinRenderBackend* p_backend, const MiniwinRasterState& p_state, const D3DTLVERTEX* p_vertices)
{
	static const Uint16 c_indices[6] = {0, 1, 2, 0, 2, 3};
	p_backend->DrawTriangles(p_state, p_vertices, 4, c_indices, 6);
}

void Quad(D3DTLVERTEX* p_out, float p_x0, float p_y0, float p_x1, float p_y1, Uint32 p_color)
{
	float extra = (float) MiniwinGetWideExtra();
	const float xs[4] = {p_x0, p_x1, p_x1, p_x0};
	const float ys[4] = {p_y0, p_y0, p_y1, p_y1};
	for (int i = 0; i < 4; i++) {
		D3DTLVERTEX& v = p_out[i];
		v.sx = xs[i] + extra;
		v.sy = ys[i];
		v.sz = 0.f;
		v.rhw = 1.f;
		v.color = p_color;
		v.specular = 0;
		v.tu = 0.f;
		v.tv = 0.f;
	}
}

} // namespace

int MiniwinStill_Capture(float p_x, float p_y, float p_w, float p_h)
{
	return MiniwinStill_CaptureNamed(nullptr, p_x, p_y, p_w, p_h);
}

int MiniwinStill_CaptureNamed(const char* p_name, float p_x, float p_y, float p_w, float p_h)
{
	if (p_w <= 0.f || p_h <= 0.f) {
		return 0;
	}
	StillState& state = State();
	int id = state.m_nextId++;
	Still& still = state.m_stills[id];
	still.m_x = p_x + (float) MiniwinGetWideExtra();
	still.m_y = p_y;
	still.m_w = p_w;
	still.m_h = p_h;
	still.m_file = StillFile(p_name);
	state.m_pending = true;
	return id;
}

int MiniwinStill_Load(const char* p_name, float p_w, float p_h)
{
	MiniwinRenderBackend* backend = Backend();
	std::string name = StillName(p_name);
	if (!backend || name.empty() || SDL_getenv("RACERS_STILLS_RETAKE")) {
		return 0;
	}
	StillState& state = State();
	Preloaded picture;
	auto found = state.m_preloaded.end();
	if (SDL_GetAtomicInt(&state.m_preloadStage) == 2) {
		found = state.m_preloaded.find(name);
		if (found == state.m_preloaded.end()) {
			return 0;
		}
		// Kept for the rest of the run: a picker that lets a picture go (its cells changed size)
		// gets it back at once instead of taking it again live.
		Preloaded& kept = found->second;
		picture.m_width = kept.m_width;
		picture.m_height = kept.m_height;
		if (kept.m_texture) {
			picture.m_texture = kept.m_texture;
			kept.m_texture = 0;
			kept.m_given = true;
		}
		else {
			picture.m_rgba = kept.m_rgba;
		}
	}
	else if (!DecodeStill(CacheDir() + name, &picture)) {
		std::string shipped = ShippedDir();
		if (shipped.empty() || !DecodeStill(shipped + name, &picture)) {
			return 0;
		}
	}
	// A picture taken in a much smaller window would look soft: take it again (and keep the new one).
	if (backend->m_width > 0 &&
		picture.m_width * 10 < (int) (p_w * backend->SceneTargetWidth() / backend->m_width) * 9) {
		if (picture.m_texture) {
			backend->DestroyTexture(picture.m_texture);
		}
		return 0;
	}
	int id = state.m_nextId++;
	Still& still = state.m_stills[id];
	still.m_w = p_w;
	still.m_h = p_h;
	still.m_captured = true;
	still.m_fromDisk = true;
	still.m_scaleKey = ScaleKey(backend);
	still.m_width = picture.m_width;
	still.m_height = picture.m_height;
	still.m_texture = picture.m_texture;
	still.m_rgba = std::move(picture.m_rgba);
	return id;
}

bool MiniwinStill_Ready(int p_id)
{
	StillState& state = State();
	auto it = state.m_stills.find(p_id);
	return it != state.m_stills.end() && it->second.m_captured &&
		   (it->second.m_fromDisk || it->second.m_scaleKey == ScaleKey(Backend()));
}

void MiniwinStill_Release(int p_id)
{
	StillState& state = State();
	auto it = state.m_stills.find(p_id);
	if (it == state.m_stills.end()) {
		return;
	}
	if (it->second.m_texture) {
		if (MiniwinRenderBackend* backend = Backend()) {
			backend->DestroyTexture(it->second.m_texture);
		}
	}
	state.m_stills.erase(it);
}

void MiniwinStill_Draw(int p_id, float p_x0, float p_y0, float p_x1, float p_y1, bool p_mirror)
{
	MiniwinRenderBackend* backend = Backend();
	StillState& stateAll = State();
	auto it = stateAll.m_stills.find(p_id);
	if (!backend || it == stateAll.m_stills.end() || !it->second.m_captured) {
		return;
	}
	Still& still = it->second;
	if (!still.m_texture) {
		still.m_texture = backend->CreateTexture(still.m_width, still.m_height, still.m_rgba.data(), true);
		std::vector<Uint8>().swap(still.m_rgba);
		if (!still.m_texture) {
			return;
		}
	}

	MiniwinRasterState state;
	state.zEnable = false;
	state.zWrite = false;
	state.zFunc = D3DCMP_ALWAYS;
	state.alphaBlend = false;
	state.textured = true;
	state.textureId = still.m_texture;
	state.textureLinear = true;
	state.textureWrap = false;
	state.colorOp = MiniwinTextureOp::Texture;
	state.alphaOp = MiniwinTextureOp::Texture;

	D3DTLVERTEX vertices[4];
	Quad(vertices, p_x0, p_y0, p_x1, p_y1, 0xffffffff);
	const float u0 = p_mirror ? 1.f : 0.f;
	const float u1 = p_mirror ? 0.f : 1.f;
	vertices[0].tu = u0;
	vertices[1].tu = u1;
	vertices[2].tu = u1;
	vertices[3].tu = u0;
	vertices[2].tv = 1.f;
	vertices[3].tv = 1.f;
	Draw(backend, state, vertices);
}

void MiniwinStill_Fill(float p_x0, float p_y0, float p_x1, float p_y1, unsigned int p_argb)
{
	MiniwinRenderBackend* backend = Backend();
	if (!backend || p_x1 <= p_x0 || p_y1 <= p_y0) {
		return;
	}
	MiniwinRasterState state;
	state.zEnable = false;
	state.zWrite = false;
	state.zFunc = D3DCMP_ALWAYS;
	state.alphaBlend = (p_argb >> 24) != 0xff;
	state.textured = false;
	state.colorOp = MiniwinTextureOp::Diffuse;
	state.alphaOp = MiniwinTextureOp::Diffuse;
	D3DTLVERTEX vertices[4];
	Quad(vertices, p_x0, p_y0, p_x1, p_y1, p_argb);
	Draw(backend, state, vertices);
}

void MiniwinStill_FillRounded(float p_x0, float p_y0, float p_x1, float p_y1, float p_radius, unsigned int p_argb)
{
	MiniwinRenderBackend* backend = Backend();
	if (!backend || p_x1 <= p_x0 || p_y1 <= p_y0) {
		return;
	}
	float radius = p_radius;
	if (radius > (p_x1 - p_x0) * 0.5f) {
		radius = (p_x1 - p_x0) * 0.5f;
	}
	if (radius > (p_y1 - p_y0) * 0.5f) {
		radius = (p_y1 - p_y0) * 0.5f;
	}
	if (radius <= 0.f) {
		MiniwinStill_Fill(p_x0, p_y0, p_x1, p_y1, p_argb);
		return;
	}

	// One convex outline (four quarter circles), drawn as a fan from the centre: no overlaps, so
	// a see-through colour stays even.
	const int c_segments = 12; // per quarter
	const int c_outline = 4 * (c_segments + 1);
	D3DTLVERTEX vertices[1 + c_outline];
	Uint16 indices[3 * c_outline];
	float extra = (float) MiniwinGetWideExtra();
	const float cx[4] = {p_x1 - radius, p_x0 + radius, p_x0 + radius, p_x1 - radius};
	const float cy[4] = {p_y0 + radius, p_y0 + radius, p_y1 - radius, p_y1 - radius};
	for (int i = 0; i <= c_outline; i++) {
		D3DTLVERTEX& v = vertices[i];
		if (i == 0) {
			v.sx = (p_x0 + p_x1) * 0.5f;
			v.sy = (p_y0 + p_y1) * 0.5f;
		}
		else {
			int corner = (i - 1) / (c_segments + 1);
			int step = (i - 1) % (c_segments + 1);
			float angle = (corner + step / (float) c_segments) * (SDL_PI_F * 0.5f);
			v.sx = cx[corner] + SDL_cosf(angle) * radius;
			v.sy = cy[corner] - SDL_sinf(angle) * radius;
		}
		v.sx += extra;
		v.sz = 0.f;
		v.rhw = 1.f;
		v.color = p_argb;
		v.specular = 0;
		v.tu = 0.f;
		v.tv = 0.f;
	}
	for (int i = 0; i < c_outline; i++) {
		indices[3 * i] = 0;
		indices[3 * i + 1] = (Uint16) (1 + i);
		indices[3 * i + 2] = (Uint16) (1 + (i + 1) % c_outline);
	}

	MiniwinRasterState state;
	state.zEnable = false;
	state.zWrite = false;
	state.zFunc = D3DCMP_ALWAYS;
	state.alphaBlend = (p_argb >> 24) != 0xff;
	state.textured = false;
	state.colorOp = MiniwinTextureOp::Diffuse;
	state.alphaOp = MiniwinTextureOp::Diffuse;
	backend->DrawTriangles(state, vertices, 1 + c_outline, indices, 3 * c_outline);
}

// Reads back the area of every capture asked for during the frame (only that area: a whole 4K
// frame takes far longer to come back from the GPU).
void MiniwinScreenshot_Save(const char* p_path)
{
	State().m_screenshotFile = p_path;
}

void MiniwinStill_Service(MiniwinRenderBackend* p_backend)
{
	StillState& state = State();
	if (p_backend) {
		state.m_backend = p_backend;
		if (SDL_CompareAndSwapAtomicInt(&state.m_preloadStage, 0, 1)) {
			SDL_Thread* thread = SDL_CreateThread(PreloadThread, "still preload", nullptr);
			if (thread) {
				SDL_DetachThread(thread);
			}
			else {
				PreloadThread(nullptr);
			}
		}
		UploadPreloaded(p_backend);
	}
	if (p_backend && !state.m_screenshotFile.empty()) {
		SaveScreenshot(p_backend, state.m_screenshotFile);
		state.m_screenshotFile.clear();
	}
	if (!state.m_pending || !p_backend) {
		return;
	}
	state.m_pending = false;
	const int key = ScaleKey(p_backend);
	const float w = (float) p_backend->m_width;
	const float h = (float) p_backend->m_height;
	for (auto& entry : state.m_stills) {
		Still& still = entry.second;
		if (still.m_captured) {
			continue;
		}
		Uint64 start = SDL_GetTicksNS();
		SDL_Surface* shot = p_backend->ReadBackbufferArea(
			still.m_x / w,
			still.m_y / h,
			(still.m_x + still.m_w) / w,
			(still.m_y + still.m_h) / h
		);
		still.m_captured = true;
		still.m_scaleKey = key;
		if (!shot) {
			still.m_width = 1;
			still.m_height = 1;
			still.m_rgba.assign(4, 0);
			continue;
		}
		still.m_width = shot->w;
		still.m_height = shot->h;
		still.m_rgba.resize((size_t) shot->w * shot->h * 4);
		for (int y = 0; y < shot->h; y++) {
			const Uint8* src = (const Uint8*) shot->pixels + (size_t) y * shot->pitch;
			Uint8* dst = still.m_rgba.data() + (size_t) y * shot->w * 4;
			SDL_memcpy(dst, src, (size_t) shot->w * 4);
			for (int x = 0; x < shot->w; x++) {
				dst[x * 4 + 3] = 0xff;
			}
		}
		SDL_DestroySurface(shot);
		SaveStill(still);
		SDL_Log(
			"Stills: took %dx%d picture in %.1f ms",
			still.m_width,
			still.m_height,
			(double) (SDL_GetTicksNS() - start) / 1e6
		);
	}
}

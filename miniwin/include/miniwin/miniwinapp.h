#pragma once

// [library:window] Support API for the SDL3 application shell: the thread-safe event
// queue bridging the main thread (SDL callbacks) and the game thread (blocking
// LegoRacers::Run()), main-thread dispatch, and portable configuration hooks.

#include "windows.h"

#include <SDL3/SDL.h>

// Event queue: the main thread pushes SDL events; the game thread drains them from
// Win32GolApp::Tick().
void MiniwinApp_PushEvent(const SDL_Event& p_event);
bool MiniwinApp_PollEvent(SDL_Event& p_event);

// Feeds a drained SDL event into the DirectInput emulation's buffered device data
// (keyboard/mouse rings). Call once per polled event, on the game thread.
void MiniwinInput_HandleEvent(const SDL_Event& p_event);

// [library:input] Gamepad slots for local multiplayer: four fixed DirectInput
// joysticks ("Gamepad 1".."4") bound to whichever SDL gamepads are plugged in
// (hot-plug). Init after SDL_Init; feed every main-thread SDL event.
#define MINIWIN_GAMEPAD_SLOTS 4
void MiniwinGamepad_Init();
void MiniwinGamepad_HandleMainThreadEvent(const SDL_Event& p_event);
int MiniwinGamepad_ConnectedMask(); // bit i set = slot i has a pad
// Tests: press (p_down) or release an SDL gamepad button on RACERS_VIRTUAL_PADS pad p_pad (1-4).
bool MiniwinGamepad_SetVirtualButton(int p_pad, int p_button, bool p_down);
// DirectInput DIK_* code for an SDL key name ("Left", "Right Ctrl", "Keypad 4"), 0 if unknown.
int MiniwinInput_DikFromKeyName(const char* p_name);
// SDL key name for a DirectInput DIK_* code ("" if unknown); the reverse of the above.
const char* MiniwinInput_KeyNameFromDik(int p_dik);

// Scales the relative mouse deltas fed to DirectInput into the game's cursor coordinate space
// (1.0 = no scaling). Used on the web, where the window fills the browser tab but the UI
// renders at a smaller fixed resolution, so unscaled deltas overshoot the cursor.
void MiniwinInput_SetMouseScale(float p_scaleX, float p_scaleY);

// Presses/releases the emulated left mouse button through the buffered mouse ring
// (touch tap-to-click; the menus consume it like a real click). Game thread.
void MiniwinInput_InjectMouseButton(bool p_down);

// Feeds relative mouse deltas through the buffered mouse ring. The touch layer pushes
// a 1-unit nudge with each finger placement/motion: the menu dispatcher only runs its
// hover pass (widget focus following the cursor) on frames where the mouse axes are
// non-zero, and hover is what arms the widget a tap then clicks. Game thread.
void MiniwinInput_InjectMouseMotion(long p_dx, long p_dy);

// Runs a callable synchronously on the main thread (window management must happen
// there on some platforms). Safe to call from the main thread itself.
template <typename F>
inline void MiniwinApp_RunOnMainThread(F&& p_fn)
{
	SDL_RunOnMainThread([](void* p_userdata) { (*static_cast<F*>(p_userdata))(); }, &p_fn, true);
}

// Seeds the emulated registry's LangID value (--language command-line argument).
void MiniwinSetRegistryLangId(DWORD p_langId);

// Fullscreen/window scaling of the logical resolution: preserve aspect ratio with
// black bars (default) or stretch to fill the drawable.
enum MiniwinScaleMode {
	MINIWIN_SCALE_LETTERBOX = 0,
	MINIWIN_SCALE_STRETCH = 1,
};
void MiniwinSetScaleMode(MiniwinScaleMode p_mode);
MiniwinScaleMode MiniwinGetScaleMode();

// [library:3d] Widescreen: with letterbox scaling on a window wider than the game's
// 4:3, the canvas grows sideways. 2D stays in the centered 4:3 area; the game can draw
// 3D into the extra MiniwinGetWideExtra() logical pixels on each side (x < 0 and
// x >= 640). On by default; MiniwinSetWidescreen(false) restores pillarboxing.
void MiniwinSetWidescreen(bool p_enabled);
int MiniwinGetWideExtra();

// Hides cutscene/menu text drawn through GolFontBase (used while a replacement is drawn).
// [library:3d] Still pictures of screen areas (the race pickers' preview grid). Coordinates are
// the game's 640x480 space (x may reach into the widescreen sides). Capture reads the area back
// when this frame is presented and returns a handle; Ready is true once that is done and the
// window size has not changed since. Draw draws it into a rect at this point of the frame (mirror
// flips it left to right); Fill draws a solid rectangle (colour 0xAARRGGBB).
int MiniwinStill_Capture(float p_x, float p_y, float p_w, float p_h);
// As MiniwinStill_Capture, and keeps the picture on disk under p_name (see MiniwinStill_Load).
int MiniwinStill_CaptureNamed(const char* p_name, float p_x, float p_y, float p_w, float p_h);
// A picture kept by an earlier MiniwinStill_CaptureNamed of the same name (also from an earlier
// run; kept pictures are read at startup), ready at once and drawn scaled to the area; 0 if there
// is none or it is too small for the present window.
int MiniwinStill_Load(const char* p_name, float p_w, float p_h);
bool MiniwinStill_Ready(int p_id);
void MiniwinStill_Draw(int p_id, float p_x0, float p_y0, float p_x1, float p_y1, bool p_mirror);
void MiniwinStill_Fill(float p_x0, float p_y0, float p_x1, float p_y1, unsigned int p_argb);
// As MiniwinStill_Fill with rounded corners (radius in game units; a square with radius = half its
// side is a circle).
void MiniwinStill_FillRounded(float p_x0, float p_y0, float p_x1, float p_y1, float p_radius, unsigned int p_argb);
void MiniwinStill_Release(int p_id);
// [library:filesystem] Saves the next presented frame (the whole scene at its full resolution, HUD
// and split-screen views included) as a PNG at p_path; the file is written on a thread.
void MiniwinScreenshot_Save(const char* p_path);

void MiniwinSetSceneTextHidden(bool p_hidden);
bool MiniwinIsSceneTextHidden();

// Internal rasterization resolution: the native drawable size (default) or the
// game's original logical resolution (640x480) upscaled at present time.
enum MiniwinRenderResolution {
	MINIWIN_RESOLUTION_NATIVE = 0,
	MINIWIN_RESOLUTION_ORIGINAL = 1,
};
void MiniwinSetRenderResolution(MiniwinRenderResolution p_resolution);

// Mutes/unmutes the DirectSound emulation (used while the app is deactivated, like
// the original's non-GLOBALFOCUS DirectSound buffers behaved).
void MiniwinSound_SetSuspended(bool p_suspended);
MiniwinRenderResolution MiniwinGetRenderResolution();

// Render backend selection. The backend rasterizes the game's Direct3D output. SDL_GPU
// is the desktop default, with OpenGL 3.3 as the fallback; OpenGL ES 3 / WebGL2 is the
// web backend (and an optional desktop one via --renderer opengles3). The value is read
// before the window is created.
enum MiniwinBackendId {
	MINIWIN_BACKEND_SDLGPU = 0,
	MINIWIN_BACKEND_OPENGL3 = 1,
	MINIWIN_BACKEND_OPENGLES3 = 2,
};
void MiniwinSetBackend(MiniwinBackendId p_backend);

// Maps a --renderer name to an id ("sdlgpu"/"gpu"; "opengl3"/"opengl"/"gl";
// "opengles3"/"gles3"/"gles"/"webgl2"). Returns false on an unknown name (the caller
// warns and keeps the default).
bool MiniwinBackendFromName(const char* p_name, MiniwinBackendId* p_id);
const char* MiniwinBackendName(MiniwinBackendId p_backend);

// The persisted renderer choice: the single source of truth for which backend boots.
// Written by an explicit --renderer (so a CLI choice sticks) and by an in-game switch;
// read at startup, before the window is created, when --renderer is not given.
bool MiniwinBackendLoadPref(MiniwinBackendId* p_id);
void MiniwinBackendSavePref(MiniwinBackendId p_backend);

// Records the process command line so the in-game renderer switch can relaunch the
// process, replaying it without --renderer (the new backend comes from the saved
// preference). Call once at startup.
void MiniwinApp_SetCommandLine(int p_argc, char** p_argv);

// Configures SDL window attributes required by the render backend; returns extra
// SDL_WindowFlags to OR into SDL_CreateWindow. Main thread, before window creation.
// Resolves the active backend (falling back if the requested one is unavailable), so
// the window is created with flags matching the backend that will actually be used.
Uint32 MiniwinBackend_PrepareWindowFlags();

// Marks the resolved backend unusable and re-resolves to the next candidate. Call when
// SDL_CreateWindow failed for the flags PrepareWindowFlags returned (e.g. an OpenGL ES
// pref on a desktop with no ES driver); returns true if a *different* usable backend is
// now active so the caller can reset the GL attributes and retry, false if none remain.
bool MiniwinBackend_DemoteActiveBackend();

// Presents one decoded video frame (tightly packed RGBA8, p_width x p_height) through
// the active render backend, letterboxed into the window — so intro/cutscene playback
// uses the selected renderer like the rest of the game. Game thread (VideoPlayer).
void MiniwinBackend_PresentVideoFrame(SDL_Window* p_window, const void* p_rgba, int p_width, int p_height);

// Fullscreen carried from an Alt+Enter during video playback into the game's first
// display init. The video player records its toggle; Win32GolApp::InitializeDisplay
// consumes it once (returning false when none was recorded, e.g. -novideo).
void MiniwinApp_SetVideoFullscreenChoice(bool p_fullscreen);
bool MiniwinApp_ConsumeVideoFullscreenChoice(bool* p_fullscreen);

// True when the main window is in real (SDL) fullscreen. Safe on the game thread.
bool MiniwinApp_IsWindowFullscreen();

// [library:input] Maps a mouse point inside the window (window points, 0..p_windowW/H) into the
// game's cursor space (x from -MiniwinGetWideExtra() to 640 + extra, y 0..480) by inverting the
// presented picture's letterbox, so the menu cursor sits exactly under the pointer and reaches
// every edge, in a window and in fullscreen, at any window size. Points on the black bars clamp
// to the picture's edge. Returns false when nothing has been presented yet (caller falls back).
bool MiniwinApp_WindowPointToCursor(float p_x, float p_y, int p_windowW, int p_windowH, long* p_outX, long* p_outY);

// [library:3d] Screen fade (LegoRacers4K: menu -> race goes fade to black, then fade in, with no
// loading screen). Drawn by every backend over the finished frame, letterbox bars included.
// MiniwinFade_Out darkens to black over p_ms (MiniwinFade_Level reports progress, 1 = black);
// MiniwinFade_In holds black until the next presented frame, then brightens over p_ms;
// MiniwinFade_Clear drops any fade at once. Game thread.
void MiniwinFade_Out(Uint32 p_ms);
void MiniwinFade_In(Uint32 p_ms);
void MiniwinFade_Clear();
float MiniwinFade_Level();

// Destroys the shared render backend. Call at application shutdown.
void MiniwinBackend_Shutdown();

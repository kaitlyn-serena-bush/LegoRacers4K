#include "menu/menuinputdispatcher.h"

#include "image/golimage.h"
#include "input/inputmanager.h"
#include "input/mousedevice.h"
#include "menu/screens/menugamescreen.h"
#include "menu/screens/menuscreen.h"
#include "menu/widgets/menuicon.h"
#include "render/golcommondrawstate.h"
#include "render/gold3drenderdevice.h"
#include "render/goldrawstate.h"

#include <memory.h>
#include <miniwin/miniwinapp.h>

DECOMP_SIZE_ASSERT(MenuInputDispatcher, 0x60)
DECOMP_SIZE_ASSERT(MenuInputDispatcher::Cursor::InitStruct, 0x24)
DECOMP_SIZE_ASSERT(MenuInputDispatcher::InitStruct, 0x18)

// GLOBAL: LEGORACERS 0x004c7648
LegoBool32 g_shiftPressed;

// GLOBAL: LEGORACERS 0x004c764c
LegoBool32 g_controlPressed;

// [library:input] LegoRacers4K: see ProcessInputEvents.
LegoBool32 g_menuRawInput = FALSE;

// FUNCTION: LEGORACERS 0x00468ec0
MenuInputDispatcher::MenuInputDispatcher()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x00468f30
MenuInputDispatcher::~MenuInputDispatcher()
{
	Shutdown();
}

// FUNCTION: LEGORACERS 0x00468f80
LegoS32 MenuInputDispatcher::Reset()
{
	m_inputManager = NULL;
	m_inputEvents = NULL;
	m_activeScreen = NULL;
	m_screenWidth = 0;
	m_screenHeight = 0;

	return m_cursor.Shutdown();
}

// FUNCTION: LEGORACERS 0x00468fa0
LegoS32 MenuInputDispatcher::InitializeCursor(InitStruct* p_initStruct)
{
	m_screenWidth = m_drawState->m_width;
	m_screenHeight = m_drawState->m_height;

	if (!p_initStruct->m_inputManager->IsMouseAvailable() || !p_initStruct->m_cursorImage) {
		return TRUE;
	}

	Rect bounds;
	Cursor::InitStruct cursorInit;

	bounds.m_left = 0;
	bounds.m_top = 0;
	bounds.m_right = m_screenWidth - p_initStruct->m_cursorImage->m_width;
	bounds.m_bottom = m_screenHeight - p_initStruct->m_cursorImage->m_height;

	cursorInit.m_golExport = p_initStruct->m_golExport;
	cursorInit.m_renderer = p_initStruct->m_renderer;
	cursorInit.m_cursorImage = p_initStruct->m_cursorImage;
	cursorInit.m_inputManager = p_initStruct->m_inputManager;
	cursorInit.m_bounds = &bounds;
	cursorInit.m_initialCursorX = 0;
	cursorInit.m_initialCursorY = 0;
	cursorInit.m_initialOriginX = 0;
	cursorInit.m_initialOriginY = 0;

	return m_cursor.Initialize(&cursorInit);
}

// FUNCTION: LEGORACERS 0x00469040
LegoS32 MenuInputDispatcher::Initialize(InitStruct* p_initStruct)
{
	m_inputManager = p_initStruct->m_inputManager;
	m_inputEvents = p_initStruct->m_inputEvents;
	m_drawState = p_initStruct->m_renderer->GetDrawState();

	return InitializeCursor(p_initStruct);
}

// FUNCTION: LEGORACERS 0x00469070
LegoS32 MenuInputDispatcher::Shutdown()
{
	if (!m_drawState) {
		return TRUE;
	}

	if (m_cursor.Shutdown()) {
		Reset();

		return m_drawState == NULL;
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x004690b0
void MenuInputDispatcher::FocusNext()
{
	MenuIcon* icon = m_activeScreen->GetRootIcon();

	if (!icon->SelectNext()) {
		icon->SelectFirst();
	}
}

// FUNCTION: LEGORACERS 0x004690d0
void MenuInputDispatcher::FocusPrevious()
{
	MenuIcon* icon = m_activeScreen->GetRootIcon();

	if (!icon->SelectPrevious()) {
		icon->SelectLast();
	}
}

// FUNCTION: LEGORACERS 0x004690f0
LegoS32 MenuInputDispatcher::DispatchMouseButtonEvent(InputEventQueue::Event* p_item)
{
	MenuIcon* icon = m_activeScreen->GetRootIcon();
	MenuWidget* active = icon->FindFocusedLeaf();
	undefined4 x = m_cursor.m_originX + m_cursor.m_cursorX;
	undefined4 y = m_cursor.m_originY + m_cursor.m_cursorY;

	if (p_item->m_isPressed) {
		if (m_activeScreen->HandleKeyDown(icon, p_item, x, y)) {
			return TRUE;
		}
		if (active) {
			Rect* rect = active->GetGlobalRect();

			if (active->OnKeyDown(p_item, x - rect->m_left, y - rect->m_top)) {
				return TRUE;
			}
		}
	}
	else {
		if (m_activeScreen->HandleKeyUp(icon, p_item, x, y)) {
			return TRUE;
		}
		if (active) {
			Rect* rect = active->GetGlobalRect();

			if (active->OnKeyUp(p_item, x - rect->m_left, y - rect->m_top)) {
				return TRUE;
			}
		}
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x004691e0
void MenuInputDispatcher::DispatchMouseMove(MouseDevice* p_mouse)
{
	MenuIcon* icon = m_activeScreen->GetRootIcon();
	MenuWidget* active = icon->FindFocusedLeaf();
	GolImage* cursorImage = m_cursor.m_cursorImage;

	Rect bounds;
	bounds.m_top = 0;
	bounds.m_left = 0;

	LegoS32 right = m_screenWidth - (cursorImage->m_width >> 2);
	LegoS32 bottom = m_screenHeight - (cursorImage->m_height >> 2);

	bounds.m_right = right;
	bounds.m_bottom = bottom;
	Rect* storedBounds = &m_cursor.m_bounds;
	*storedBounds = bounds;

	Cursor* cursor = &m_cursor;
	undefined4 x = cursor->m_originX + cursor->m_cursorX;
	undefined4 y = cursor->m_originY + cursor->m_cursorY;

	if (!m_activeScreen->OnWidgetKeyUp(icon, cursor, x, y)) {
		if (active) {
			if (active->OnCursorEvent(cursor, (LegoS32) p_mouse->GetAxisValue(1), (LegoS32) p_mouse->GetAxisValue(2))) {
				return;
			}
		}

		// [library:input] The one hover path for every menu: the cursor is only sampled once per
		// frame, so a fast move can jump over whole rows. Walk the straight path from the last
		// sampled position and hover every widget on the way; the last one hit stays selected.
		static LegoBool32 s_havePrevious = FALSE;
		static LegoS32 s_previousX = 0;
		static LegoS32 s_previousY = 0;
		LegoS32 currentX = static_cast<LegoS32>(x);
		LegoS32 currentY = static_cast<LegoS32>(y);
		if (s_havePrevious) {
			LegoS32 dx = currentX - s_previousX;
			LegoS32 dy = currentY - s_previousY;
			LegoS32 distance = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
			const LegoS32 c_step = 4;
			LegoS32 steps = distance / c_step;
			if (steps > 200) {
				steps = 200;
			}
			for (LegoS32 i = 1; i < steps; i++) {
				icon->DispatchCursorEvent(cursor, s_previousX + dx * i / steps, s_previousY + dy * i / steps);
			}
		}
		s_havePrevious = TRUE;
		s_previousX = currentX;
		s_previousY = currentY;
		icon->DispatchCursorEvent(cursor, x, y);
	}
}

// FUNCTION: LEGORACERS 0x004692b0
LegoS32 MenuInputDispatcher::ProcessInputEvents(MenuIcon*)
{
	InputEventQueue::Event* item;
	undefined4 x = m_cursor.m_originX + m_cursor.m_cursorX;
	undefined4 y = m_cursor.m_originY + m_cursor.m_cursorY;

	while (m_inputEvents->GetSize()) {
		item = m_inputEvents->Dequeue();
		if (DispatchMouseButtonEvent(item)) {
			break;
		}

		// [library:input] LegoRacers4K: screens that read every device themselves (the 4-player
		// Versus pick) get all keys and buttons, without menu focus navigation.
		if (g_menuRawInput) {
			if (item->m_isPressed) {
				m_activeScreen->GetRootIcon()->DispatchKeyDown(item, x, y);
			}
			else {
				m_activeScreen->GetRootIcon()->DispatchKeyUp(item, x, y);
			}
			continue;
		}

		// [library:input] LegoRacers4K: a gamepad's B button goes back, like Esc (the menu
		// button mapping keeps B as button 1; every other pad button selects).
		if (item->m_keyCode == c_joystickButton1) {
			item->m_keyCode = InputDevice::c_sourceKeyboard | 0x01;
		}

		switch (item->m_keyCode) {
		case c_keyboardLeftShift:
		case c_keyboardRightShift:
			g_shiftPressed = item->m_isPressed != FALSE;
			break;
		case c_keyboardLeftControl:
		case c_keyboardRightControl:
			g_controlPressed = item->m_isPressed != FALSE;
			break;
		case c_keyboardTab:
			if (item->m_isPressed) {
				if (g_shiftPressed) {
					FocusPrevious();
				}
				else {
					FocusNext();
				}
			}
			break;
		case c_keyboardDown:
		case c_joystickButton8:
		case c_joystickAxisButton2:
			if (item->m_isPressed) {
				FocusNext();
			}
			break;
		case c_keyboardUp:
		case c_joystickButton6:
		case c_joystickAxisButton3:
			if (item->m_isPressed) {
				FocusPrevious();
			}
			break;
		case c_joystickButton1:
			break;
		case c_mouseButton0:
		case c_mouseButton1:
		case c_mouseButton2:
		case c_mouseButton3:
			;
		default:
			// [library:input] LegoRacers4K: Esc goes back at once: the back button acts on the
			// press, without waiting for its press and release animations.
			if (item->m_isPressed && !item->m_isRepeat && item->m_keyCode == (InputDevice::c_sourceKeyboard | 0x01)) {
				MenuIcon* back = m_activeScreen->GetRootIcon()->FindHotkeyIcon(item->m_keyCode);
				if (back) {
					back->Focus(0);
					back->FinishRectTransition();
					back->Unfocus(0);
					back->FinishRectTransition();
					break;
				}
			}
			if (item->m_isPressed) {
				m_activeScreen->GetRootIcon()->DispatchKeyDown(item, x, y);
			}
			else {
				m_activeScreen->GetRootIcon()->DispatchKeyUp(item, x, y);
			}
			break;
		}
	}

	return TRUE;
}

// FUNCTION: LEGORACERS 0x004694b0
LegoS32 MenuInputDispatcher::Update(undefined4 p_elapsedMs)
{
	MenuIcon* icon = m_activeScreen->GetRootIcon();

	if (icon) {
		icon->BroadcastEvent(p_elapsedMs);
		if (!ProcessInputEvents(icon)) {
			return FALSE;
		}
	}

	if (m_cursor.m_golExport) {
		MouseDevice* mouse = m_inputManager->GetMouse();

		if (mouse->GetAxisValue(1) != 0.0f || mouse->GetAxisValue(2) != 0.0f) {
			DispatchMouseMove(mouse);
		}

		// [library:input] The relative (DirectInput) accumulation is the captured-mouse model,
		// meant for fullscreen. In windowed mode the absolute OnCursorMoved path already positions
		// the cursor every frame, so also accumulating the relative deltas double-counts the motion
		// (rubber-banding). Only accumulate in true fullscreen; windowed -- and the web, which is
		// never real fullscreen -- relies on the absolute path.
		if (SDL_getenv("RACERS_INPUT_LOG") && (mouse->GetAxisValue(1) != 0.0f || mouse->GetAxisValue(2) != 0.0f)) {
			SDL_Log(
				"menu cursor: hw=%d fullscreen=%d dx=%f",
				(int) ((m_drawState->m_flags & GolDrawState::c_flagHardwareDevice) != 0),
				(int) MiniwinApp_IsWindowFullscreen(),
				mouse->GetAxisValue(1)
			);
		}
		if ((m_drawState->m_flags & GolDrawState::c_flagHardwareDevice) && MiniwinApp_IsWindowFullscreen()) {
			m_cursor.UpdatePosition(p_elapsedMs);
		}
	}

	return TRUE;
}

// FUNCTION: LEGORACERS 0x00469550
void MenuInputDispatcher::DrawCursor()
{
	Rect rect1;
	Rect rect2;

	rect2.m_left = 0;
	rect2.m_top = 0;
	rect1.m_left = 0;
	rect1.m_top = 0;
	rect1.m_right = rect2.m_right = m_drawState->m_width;
	rect1.m_bottom = rect2.m_bottom = m_drawState->m_height;

	if (m_activeScreen->Draw(&rect2, &rect1)) {
		m_cursor.Draw();
	}
}

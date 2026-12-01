#include "menu/screens/carbuildscreen.h"

#include "audio/soundgroupbinding.h"
#include "audio/soundnode.h"
#include "golhashtable.h"
#include "golstream.h"
#include "input/inputdevice.h"
#include "menu/menudialog.h"
#include "menu/menugamecontext.h"
#include "menu/menusounds.h"
#include "menu/portlayout.h"
#include "racer/drivermodelbuilder.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_log.h>
#include <string.h>

extern LegoBool32 g_menuRawInput; // [library:input]

DECOMP_SIZE_ASSERT(CarBuildScreen, 0x3c34)

// GLOBAL: LEGORACERS 0x004c1d12
const LegoU16 g_carBuildTextIds[] = {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 0};

// GLOBAL: LEGORACERS 0x004c1d38
const LegoChar g_carBuildHelpFontName[8] = {'f', 'o', 'n', 't', '_', 'h', 'l', 'p'};

// GLOBAL: LEGORACERS 0x004c1d78
const LegoS32 g_carBuildDragHorizontalOffsets[] = {-1, -1, 0,  1,  1,  1,  0,  -1, -1, -1, -1, 0,  1,  1,  1,  0,
												   0,  -1, -1, -1, 0,  1,  1,  1,  1,  0,  -1, -1, -1, 0,  1,  1,
												   1,  1,  0,  -1, -1, -1, 0,  1,  1,  1,  1,  0,  -1, -1, -1, 0,
												   0,  1,  1,  1,  0,  -1, -1, -1, -1, 0,  1,  1,  1,  0,  -1, -1};

// GLOBAL: LEGORACERS 0x004c1e78
const LegoS32 g_carBuildDragVerticalOffsets[] = {0,  1,  1,  1,  0,  -1, -1, -1, -1, 0,  1,  1,  1,  0,  -1, -1,
												 -1, -1, 0,  1,  1,  1,  0,  -1, -1, -1, -1, 0,  1,  1,  1,  0,
												 0,  -1, -1, -1, 0,  1,  1,  1,  1,  0,  -1, -1, -1, 0,  1,  1,
												 1,  1,  0,  -1, -1, -1, 0,  1,  1,  1,  1,  0,  -1, -1, -1, 0};

// FUNCTION: LEGORACERS 0x004736b0
CarBuildScreen::CarBuildScreen()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x004737b0
CarBuildScreen::~CarBuildScreen()
{
	m_helpStrings.ReleaseOwnedBuffers();
	Destroy();
}

// FUNCTION: LEGORACERS 0x004738a0
void CarBuildScreen::Reset()
{
	m_doubleClickMs = 0;
	m_dragDelayMs = 0;
	// [library:input]
	m_portRedoCount = 0;
	m_portLastX = -1;
	m_portLastY = -1;
	m_portPadButtons = 0;
	m_portPadArrow = 0;
	m_portPadRepeatMs = 0;
	m_portPadCamera = FALSE;
	m_portCtrl = FALSE;
	m_portShift = FALSE;
	m_portRightHeld = FALSE;
	m_portQueued = 0;
	m_portTab = c_portTabBricks;
	m_portPreviewIndex = -1;
	m_portHistoryCount = 0;
	m_portScale = 1.0f;
	m_portShapeCount = 0;
	m_portPendingPaint = -1;
	m_portHelpOpen = FALSE;
	m_portHelpHover = FALSE;
	m_portHelpMouseHeld = FALSE;
	m_portExit = c_portExitNone;
	m_portSavePending = FALSE;
	m_portUndoCarCount = 0;
	m_portRedoCarCount = 0;
	::memset(m_portName, 0, sizeof(m_portName));
	m_portNameLength = 0;
	m_portTyping = FALSE;
	m_portNameFlashMs = 0;
	m_portCaretMs = 0;
	m_portNoticeMs = 0;
	m_portHoverBottom = -1;
	m_portHoverCarTool = -1;
	m_portHoverName = FALSE;
	m_portChassisCursor = 0;
	m_portHoverChassis = -1;
	m_portOriginX = 0.0f;
	m_portOriginY = 0.0f;
	CarModelScreenBase::Reset();
}

// FUNCTION: LEGORACERS 0x004738c0
void CarBuildScreen::CreateWidgets()
{
	CarModelScreenBase::CreateWidgets();
	CreateHotspotButton(&m_movePad, 0xb5, 0xb5);
	CreateButton(&m_rotateButton, 0xb2, 0xb0);
	CreateButton(&m_placeButton, 0xb1, 0xb0);
	CreateButton(&m_undoButton, 0xb3, 0xb0);
	CreateHotspotButton(&m_viewPad, 0xb4, 0xb4);

	MenuButton* glyph0 = &m_pieceViewRegion;
	CreateButton(glyph0, 0xb8, 0xb0);

	MenuButton* glyph1 = &m_carViewRegion;
	CreateButton(glyph1, 0xb7, 0xb0);

	glyph0->ClearFlags(MenuIcon::c_flagSelected);
	glyph1->ClearFlags(MenuIcon::c_flagSelected);
	CreateButton(&m_doneButton, 0x3f, 0xb0);
}

// FUNCTION: LEGORACERS 0x004739a0
LegoBool32 CarBuildScreen::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	PortPrepareCar(p_context, p_createParams); // [library:config] the car, before the widgets
	if (!CarModelScreenBase::Initialize(p_context, p_createParams)) {
		return FALSE;
	}

	p_context->m_saveSystem.GetGameState().SetLanguageResourcePath();
	m_helpStrings.UseOwnedBuffers();
	m_helpStrings.Load("carbuild.srf");

	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA");
	}

	m_categorySelector.Select(4);

	// [library:input] LegoRacers4K: no on-screen move and camera pads (mouse, keys and pads do it).
	m_movePad.ClearFlags(2);
	m_movePad.Disable(0);
	m_viewPad.ClearFlags(2);
	m_viewPad.Disable(0);
	// ...nor the place / rotate / undo buttons (Space or a click, Q/E, Ctrl+Z).
	m_placeButton.ClearFlags(2);
	m_placeButton.Disable(0);
	m_rotateButton.ClearFlags(2);
	m_rotateButton.Disable(0);
	m_undoButton.ClearFlags(2);
	m_undoButton.Disable(0);
	m_categorySelector.Deselect(4);
	// [library:config] The door is BACK (ESC) now (drawn with the column, carbuildport.cpp).
	m_doneButton.ClearFlags(2);
	m_doneButton.Disable(0);
	PortCreateColumn();
	PortLoadName();
	// A new racer's car starts on the CHASSIS tab.
	if ((p_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) &&
		p_context->m_carBuildModel.GetPlacedPieceCount() <= 1) {
		PortSetTab(c_portTabChassis);
	}
	m_portChassisCursor = PortCurrentSet();
	return m_initialized;
}

// [library:input] Keys and pads come to this screen whole (no menu focus navigation).
LegoBool32 CarBuildScreen::Destroy()
{
	if (m_initialized) {
		g_menuRawInput = FALSE;
	}
	return CarModelScreenBase::Destroy();
}

// FUNCTION: LEGORACERS 0x00473a20 FOLDED
LegoBool32 CarBuildScreen::PointInRect(Rect* p_rect, LegoS32 p_x, LegoS32 p_y)
{
	return p_x >= p_rect->m_left && p_x <= p_rect->m_right && p_y >= p_rect->m_top && p_y <= p_rect->m_bottom;
}

// FUNCTION: LEGORACERS 0x00473a50
LegoBool32 CarBuildScreen::HandleSceneClick(InputEventQueue::Event* p_event, undefined4 p_cursorX, undefined4 p_cursorY)
{
	if (p_event->m_isRepeat) {
		return FALSE;
	}

	LegoS32 x = static_cast<LegoS32>(p_cursorX);
	LegoS32 y = static_cast<LegoS32>(p_cursorY);

	if (!PointInRect(m_sceneView.GetGlobalRect(), x, y)) {
		return FALSE;
	}

	if (PointInRect(m_pieceViewRegion.GetRect(), x, y)) {
		if (m_doubleClickMs) {
			if (m_mode == c_modeBrowse) {
				if (m_partPlacement.CommitPiece()) {
					m_nextMode = c_modeBusy;
					m_carouselAction = 4;
				}

				m_doubleClickMs = 0;
				return TRUE;
			}
		}

		m_nextMode = c_modePieceView;
		m_doubleClickMs = c_carBuildClickDelay;
		m_rootIcon.SetFocus();

		if (m_partPlacement.GetFocusedPane() != 1) {
			m_partPlacement.FocusPiece();
		}

		return TRUE;
	}

	if (PointInRect(m_carViewRegion.GetRect(), x, y)) {
		m_nextMode = c_modeCarView;
		m_rootIcon.SetFocus();

		if (m_partPlacement.GetFocusedPane() != 2) {
			m_partPlacement.FocusCar();
		}

		return TRUE;
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x00473b80
void CarBuildScreen::HandleCursorDrag(LegoS32 p_deltaX, LegoS32 p_deltaY)
{
	if (m_dragDelayMs) {
		return;
	}

	LegoS32 keyCode = c_carBuildRegionSource;
	if (p_deltaX >= c_carBuildDragThreshold) {
		if (p_deltaY >= c_carBuildDragThreshold) {
			keyCode = c_carBuildRegionSource | 4;
		}
		else if (p_deltaY > -c_carBuildDragThreshold) {
			keyCode = c_carBuildRegionSource | 3;
		}
		else {
			keyCode = c_carBuildRegionSource | 2;
		}
	}
	else if (p_deltaX <= -c_carBuildDragThreshold) {
		if (p_deltaY >= c_carBuildDragThreshold) {
			keyCode = c_carBuildRegionSource | 6;
		}
		else if (p_deltaY <= -c_carBuildDragThreshold) {
			keyCode = c_carBuildRegionSource | 8;
		}
		else {
			keyCode = c_carBuildRegionSource | 7;
		}
	}
	else if (p_deltaY >= c_carBuildDragThreshold) {
		keyCode = c_carBuildRegionSource | 5;
	}
	else if (p_deltaY <= -c_carBuildDragThreshold) {
		keyCode = c_carBuildRegionSource | 1;
	}

	LegoS32 regionId = keyCode & InputDevice::c_keyCodeMask;
	if (!regionId) {
		return;
	}

	LegoS32 categoryIndex = m_partPlacement.GetViewSlot();
	LegoS32 index = regionId - 1;
	MovePieceByDrag(
		g_carBuildDragHorizontalOffsets[categoryIndex * 8 + index],
		g_carBuildDragVerticalOffsets[categoryIndex * 8 + index],
		index & 1,
		0
	);
	m_dragDelayMs = c_carBuildDragDelay;
}

// FUNCTION: LEGORACERS 0x00473c40
void CarBuildScreen::EnterBrowseMode()
{
	if (m_movePad.GetStateFlags() & 4) {
		m_movePad.Unfocus(0);
	}

	if (m_viewPad.GetStateFlags() & 4) {
		m_viewPad.Unfocus(0);
	}

	m_cursor->SetCursorEnabled(TRUE);
}

// FUNCTION: LEGORACERS 0x00473c90
void CarBuildScreen::EnterPieceViewMode()
{
	m_categorySelector.Disable(0);
	m_pieceSelector.Disable(0);
	m_viewPad.Disable(0);
	m_placeButton.Disable(0);
	m_rotateButton.Disable(0);
	m_undoButton.Disable(0);
	m_doneButton.Disable(0);
	m_movePad.Select(5);
}

// FUNCTION: LEGORACERS 0x00473d20
void CarBuildScreen::ExitPieceViewMode()
{
	if (m_movePad.GetStateFlags() & 4) {
		m_movePad.Unfocus(5);
	}

	m_categorySelector.Enable(0);
	m_pieceSelector.Enable(0);
	m_viewPad.Enable(0);
	m_placeButton.Enable(0);
	m_rotateButton.Enable(0);
	m_undoButton.Enable(0);
	m_doneButton.Enable(0);
	m_cursor->SetCursorEnabled(TRUE);
}

// FUNCTION: LEGORACERS 0x00473dc0
void CarBuildScreen::EnterCarViewMode()
{
	m_categorySelector.Disable(0);
	m_pieceSelector.Disable(0);
	m_movePad.Disable(0);
	m_placeButton.Disable(0);
	m_rotateButton.Disable(0);
	m_undoButton.Disable(0);
	if (m_viewPad.GetFlags() & 2) { // [library:input] hidden in the port
		m_viewPad.Select(5);
	}
	m_cursor->SetCursorEnabled(FALSE);
}

// FUNCTION: LEGORACERS 0x00473e50
void CarBuildScreen::ExitCarViewMode()
{
	if (m_viewPad.GetStateFlags() & 4) {
		m_viewPad.Unfocus(5);
	}

	m_categorySelector.Enable(0);
	m_pieceSelector.Enable(0);
	m_movePad.Enable(0);
	m_placeButton.Enable(0);
	m_rotateButton.Enable(0);
	m_undoButton.Enable(0);
	m_cursor->SetCursorEnabled(TRUE);
}

// FUNCTION: LEGORACERS 0x004164c0 FOLDED
void CarBuildScreen::ExitBrowseMode()
{
}

// FUNCTION: LEGORACERS 0x004164c0 FOLDED
void CarBuildScreen::EnterBusyMode()
{
}

// FUNCTION: LEGORACERS 0x004164c0 FOLDED
void CarBuildScreen::ExitBusyMode()
{
}

// FUNCTION: LEGORACERS 0x00473ee0
LegoBool32 CarBuildScreen::HandleBuildKey(MenuWidget*, InputEventQueue::Event* p_event, undefined4, undefined4)
{
	LegoU32 sound = 0;
	LegoU32 keyCode = p_event->m_keyCode;
	if ((keyCode & InputDevice::c_sourceMask) != InputDevice::c_sourceKeyboard) {
		return FALSE;
	}

	LegoS32 categoryIndex = m_partPlacement.GetViewSlot();
	undefined4 nextMode = 1;
	LegoBool32 result = nextMode;
	LegoBool32 moved;
	SoundVector position;
	LegoBool32 spatial = FALSE;
	LegoU32 spatialSound;
	LegoFloat volume;

	switch (keyCode) {
	case c_carBuildKeyboardLeft:
		MovePieceByDrag(
			g_carBuildDragHorizontalOffsets[categoryIndex * 8 + 6],
			g_carBuildDragVerticalOffsets[categoryIndex * 8 + 6],
			0x10,
			FALSE
		);
		break;
	case c_carBuildKeyboardRight:
		MovePieceByDrag(
			g_carBuildDragHorizontalOffsets[categoryIndex * 8 + 2],
			g_carBuildDragVerticalOffsets[categoryIndex * 8 + 2],
			0x10,
			FALSE
		);
		break;
	case c_carBuildKeyboardDown:
		MovePieceByDrag(
			g_carBuildDragHorizontalOffsets[categoryIndex * 8 + 4],
			g_carBuildDragVerticalOffsets[categoryIndex * 8 + 4],
			0x10,
			FALSE
		);
		break;
	case c_carBuildKeyboardUp:
		MovePieceByDrag(
			g_carBuildDragHorizontalOffsets[categoryIndex * 8],
			g_carBuildDragVerticalOffsets[categoryIndex * 8],
			0x10,
			FALSE
		);
		break;
	case c_carBuildKeyboardEnd:
		MovePieceByDrag(
			g_carBuildDragHorizontalOffsets[categoryIndex * 8 + 5],
			g_carBuildDragVerticalOffsets[categoryIndex * 8 + 5],
			0x10,
			TRUE
		);
		break;
	case c_carBuildKeyboardPageDownNum:
		MovePieceByDrag(
			g_carBuildDragHorizontalOffsets[categoryIndex * 8 + 3],
			g_carBuildDragVerticalOffsets[categoryIndex * 8 + 3],
			0x10,
			TRUE
		);
		break;
	case c_carBuildKeyboardNumpad7:
		MovePieceByDrag(
			g_carBuildDragHorizontalOffsets[categoryIndex * 8 + 7],
			g_carBuildDragVerticalOffsets[categoryIndex * 8 + 7],
			0x10,
			TRUE
		);
		break;
	case c_carBuildKeyboardPageUpNum:
		MovePieceByDrag(
			g_carBuildDragHorizontalOffsets[categoryIndex * 8 + 1],
			g_carBuildDragVerticalOffsets[categoryIndex * 8 + 1],
			0x10,
			TRUE
		);
		break;
	case c_carBuildKeyboardNumpad5:
		m_partPlacement.RotatePiece();
		sound = 0x16;
		break;
	case c_carBuildKeyboardA:
		moved = m_partPlacement.RotateViewStep(-1, TRUE);
		goto playMovementSound;
	case c_carBuildKeyboardD:
		moved = m_partPlacement.RotateViewStep(1, TRUE);
		goto playMovementSound;
	case c_carBuildKeyboardS:
		moved = m_partPlacement.PitchViewStep(1, TRUE);
		goto playMovementSound;
	case c_carBuildKeyboardX:
		moved = m_partPlacement.PitchViewStep(-1, TRUE);

	playMovementSound:
		// [library:audio] Turning the car: 6 dB softer (was 0.6 / 0.7; 0.1 = 3 dB).
		if (moved) {
			spatialSound = 6;
			volume = 0.4f;
		}
		else {
			spatialSound = 8;
			volume = 0.5f;
		}
		spatial = TRUE;
		break;
	case c_carBuildKeyboardPlus:
		if (m_partPlacement.CommitPiece()) {
			nextMode = 6;
			m_carouselAction = 4;
		}
		break;
	case c_carBuildKeyboardMinus:
		if (UndoPiece()) {
			nextMode = 5;
		}
		break;
	case c_carBuildKeyboardInsert:
		if (!(m_categorySelector.GetStateFlags() & MenuIcon::c_flagFocused)) {
			m_categorySelector.GetPrevButton().Focus(1);
			m_categorySelector.OnPreviousPressed(0);
		}
		break;
	case c_carBuildKeyboardPageUp:
		if (!(m_categorySelector.GetStateFlags() & MenuIcon::c_flagFocused)) {
			m_categorySelector.GetNextButton().Focus(1);
			m_categorySelector.OnNextPressed(0);
		}
		break;
	case c_carBuildKeyboardDelete:
		if (!(m_pieceSelector.GetStateFlags() & MenuIcon::c_flagFocused)) {
			m_pieceSelector.GetPrevButton().Focus(1);
			m_pieceSelector.OnPreviousPressed(0);
		}
		break;
	case c_carBuildKeyboardPageDown:
		if (!(m_pieceSelector.GetStateFlags() & MenuIcon::c_flagFocused)) {
			m_pieceSelector.GetNextButton().Focus(1);
			m_pieceSelector.OnNextPressed(0);
		}
		break;
	default:
		nextMode = m_mode;
		result = FALSE;
		break;
	}

	if (!spatial) {
		m_soundGroupBinding->PlaySoundByIndex(sound & 0xffff);
	}
	else {
		position.m_x = 0.0f;
		position.m_y = 0.0f;
		position.m_z = 0.0f;
		m_soundGroupBinding->PlaySpatialSound(spatialSound & 0xffff, &position, 100.0f, 200.0f, volume, 1.0f);
	}

	m_nextMode = nextMode;
	return result;
}

// FUNCTION: LEGORACERS 0x00474330
LegoBool32 CarBuildScreen::HandleViewModeKey(MenuWidget*, InputEventQueue::Event* p_event, undefined4, undefined4)
{
	LegoU32 keyCode = p_event->m_keyCode;
	if ((keyCode & InputDevice::c_sourceMask) != InputDevice::c_sourceKeyboard) {
		return FALSE;
	}

	LegoBool32 result = TRUE;
	switch (keyCode) {
	case c_carBuildKeyboardInsert:
		m_categorySelector.GetPrevButton().Unfocus(1);
		break;
	case c_carBuildKeyboardPageUp:
		m_categorySelector.GetNextButton().Unfocus(1);
		break;
	case c_carBuildKeyboardDelete:
		m_pieceSelector.GetPrevButton().Unfocus(1);
		break;
	case c_carBuildKeyboardPageDown:
		m_pieceSelector.GetNextButton().Unfocus(1);
		break;
	default:
		result = FALSE;
		break;
	}

	return result;
}

// FUNCTION: LEGORACERS 0x004743f0
LegoBool32 CarBuildScreen::HandleMouseButton(
	InputEventQueue::Event* p_event,
	undefined4 p_cursorX,
	undefined4 p_cursorY
)
{
	switch (p_event->m_keyCode) {
	default:
		return FALSE;
	case c_carBuildMouseButton1: {
		MenuInputDispatcher::Cursor* cursor = m_cursor;
		LegoS32 x = cursor->m_cursorX + cursor->m_originX;
		LegoS32 y = cursor->m_cursorY + cursor->m_originY;

		if (PointInRect(m_pieceViewRegion.GetRect(), x, y)) {
			m_partPlacement.RotatePiece();
			m_soundGroupBinding->PlaySoundByIndex(0x16);
			return TRUE;
		}
		break;
	}
	case c_carBuildMouseButton0:
		return HandleSceneClick(p_event, p_cursorX, p_cursorY);
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x00474470
LegoBool32 CarBuildScreen::RouteWidgetKeyUp(
	MenuWidget* p_source,
	InputEventQueue::Event* p_event,
	undefined4 p_cursorX,
	undefined4 p_cursorY
)
{
	if (p_source == GetRootIcon()) {
		return HandleMouseButton(p_event, p_cursorX, p_cursorY);
	}

	if (p_source == &m_partCarousel) {
		OnWidgetValueChanged(&m_pieceSelector);
		return TRUE;
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x004744c0
LegoBool32 CarBuildScreen::HandleKeyDown(
	MenuWidget* p_source,
	InputEventQueue::Event* p_event,
	undefined4 p_cursorX,
	undefined4 p_cursorY
)
{
	// [library:config] The name box takes the keys while it is being typed in, then the help sheet
	// takes every key and click while it is open.
	if (!m_navPending && PortAskKey(p_event)) {
		return TRUE;
	}
	if (!m_navPending && PortTypingKey(p_event)) {
		return TRUE;
	}
	if (!m_navPending && PortHelpKey(p_event)) {
		return TRUE;
	}

	// [library:input] Ctrl+Z / Ctrl+Y also come during an animation (they wait for it to end).
	LegoU32 keyLow = p_event->m_keyCode & 0xff;
	LegoBool32 undoKey = (p_event->m_keyCode & InputDevice::c_sourceMask) == InputDevice::c_sourceKeyboard &&
						 (keyLow == 0x1d || keyLow == 0x9d || keyLow == 0x2c || keyLow == 0x15);
	if ((m_mode != c_modeBusy || undoKey) && !m_navPending) {
		LegoS32 handled = HandlePortKey(p_source, p_event, p_cursorX, p_cursorY);
		if (handled >= 0) {
			return handled;
		}
	}

	if (m_mode != c_modeBusy) {
		if (!m_navPending) {
			CarBuildScreenBase::HandleKeyDown(p_source, p_event, p_cursorX, p_cursorY);
			if (p_source != GetRootIcon() || !HandleBuildKey(p_source, p_event, p_cursorX, p_cursorY)) {
				switch (m_mode) {
				case c_modeBrowse:
					return RouteWidgetKeyUp(p_source, p_event, p_cursorX, p_cursorY);
				case c_modeCarView:
					return FALSE;
				case c_modePieceView:
					return FALSE;
				default:
					return FALSE;
				}
			}
		}
	}

	return TRUE;
}

// FUNCTION: LEGORACERS 0x00474550
LegoBool32 CarBuildScreen::HandleKeyUp(
	MenuWidget* p_source,
	InputEventQueue::Event* p_event,
	undefined4 p_cursorX,
	undefined4 p_cursorY
)
{
	if (p_event->m_keyCode == (InputDevice::c_sourceKeyboard | 0x1d) ||
		p_event->m_keyCode == (InputDevice::c_sourceKeyboard | 0x9d)) { // [library:input] Ctrl let go
		m_portCtrl = FALSE;
	}
	if (p_event->m_keyCode == c_carBuildMouseButton1) {
		m_portRightHeld = FALSE; // [library:input] right button let go
	}
	if (p_event->m_keyCode == c_carBuildMouseButton0 || p_event->m_keyCode == c_carBuildMouseButton1) {
		m_portHelpMouseHeld = FALSE; // [library:config] the click that closed the help sheet is over
	}
	if (p_event->m_keyCode == (InputDevice::c_sourceKeyboard | 0x2a) ||
		p_event->m_keyCode == (InputDevice::c_sourceKeyboard | 0x36)) { // [library:input] Shift let go
		m_portShift = FALSE;
	}

	if (m_mode == c_modeBusy) {
		return TRUE;
	}

	CarBuildScreenBase::HandleKeyUp(p_source, p_event, p_cursorX, p_cursorY);
	if (p_source == GetRootIcon() && HandleViewModeKey(p_source, p_event, p_cursorX, p_cursorY)) {
		return TRUE;
	}

	if ((p_event->m_keyCode & InputDevice::c_sourceMask) == InputDevice::c_sourceMouse) {
		m_nextMode = c_modeBrowse;
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x004745e0
void CarBuildScreen::OnWidgetFocused(MenuWidget* p_source)
{
	if (p_source == GetRootIcon()) {
		switch (m_nextMode) {
		case 2:
			MenuSound_Play(m_soundGroupBinding, e_menuSoundCarGrab); // [library:audio]
			break;
		case 3:
			m_soundGroupBinding->PlaySoundByIndex(17);
			break;
		default:
			return;
		}

		m_cursor->SetCursorEnabled(FALSE);
	}

	if (p_source == &m_movePad) {
		m_cursor->SetCursorEnabled(FALSE);
	}
}

// FUNCTION: LEGORACERS 0x00474640
void CarBuildScreen::OnWidgetUnfocused(MenuWidget* p_source)
{
	if (p_source == GetRootIcon()) {
		switch (m_mode) {
		case c_modeCarView:
			m_partPlacement.SnapViewRotation();
			m_partPlacement.SnapViewPitch();
			MenuSound_Play(m_soundGroupBinding, e_menuSoundCarGrab); // [library:audio]
			break;
		case c_modePieceView:
			m_soundGroupBinding->PlaySoundByIndex(17);
			break;
		default:
			return;
		}

		m_cursor->SetCursorEnabled(TRUE);
	}

	if (p_source == &m_movePad) {
		m_cursor->SetCursorEnabled(TRUE);
	}
}

// FUNCTION: LEGORACERS 0x004746c0
undefined4 CarBuildScreen::OnWidgetKeyDown(MenuWidget* p_source, void*, undefined4 p_cursorX, undefined4 p_cursorY)
{
	if (p_source == GetRootIcon()) {
		switch (m_mode) {
		case c_modeCarView:
			HandleViewDrag(p_cursorX, p_cursorY);
			break;
		case c_modePieceView:
			HandleCursorDrag(p_cursorX, p_cursorY);
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS 0x00474710
void CarBuildScreen::OnIconFocused(MenuIcon* p_icon)
{
	m_clickedWidget = NULL;
	if (p_icon == &m_movePad) {
		m_nextMode = c_modePieceView;
	}
	else if (p_icon == &m_viewPad) {
		m_nextMode = c_modeCarView;
	}
}

// FUNCTION: LEGORACERS 0x00474750
void CarBuildScreen::OnIconUnfocused(MenuWidget* p_source)
{
	if (m_mode != c_modeBusy) {
		m_clickedWidget = p_source;
		m_nextMode = c_modeBrowse;

		if (p_source == &m_placeButton) {
			if (m_partPlacement.CommitPiece()) {
				m_nextMode = c_modeBusy;
				m_carouselAction = 4;
			}
			return;
		}
		else if (p_source == &m_rotateButton) {
			m_partPlacement.RotatePiece();
			m_soundGroupBinding->PlaySoundByIndex(0x16);
			return;
		}
		else if (p_source == &m_undoButton) {
			if (UndoPiece()) {
				m_nextMode = c_modeResetView;
			}
			return;
		}
		else if (p_source == &m_doneButton) {
			PortExit(c_portExitBack); // [library:config]
			return;
		}
	}

	CarModelScreenBase::OnIconUnfocused(p_source);
}

// FUNCTION: LEGORACERS 0x00474820
void CarBuildScreen::OnWidgetValueChanged(MenuWidget* p_source)
{
	LegoU32 sound = 0;

	if (p_source == &m_movePad) {
		LegoU32 index = m_movePad.GetHotspotIndex();
		LegoS32 categoryIndex = m_partPlacement.GetViewSlot();

		if (index--) {
			MovePieceByDrag(
				g_carBuildDragHorizontalOffsets[index + (categoryIndex * 8)],
				g_carBuildDragVerticalOffsets[index + (categoryIndex * 8)],
				0x10,
				index & 1
			);
		}

		m_dragDelayMs = c_carBuildDragDelay;
	}
	else if (p_source == &m_viewPad) {
		switch (m_viewPad.GetHotspotIndex()) {
		case 1:
			if (m_partPlacement.PitchViewStep(1, TRUE)) {
				sound = 6;
			}
			break;
		case 3:
			if (m_partPlacement.RotateViewStep(1, TRUE)) {
				sound = 6;
			}
			break;
		case 5:
			if (m_partPlacement.PitchViewStep(-1, TRUE)) {
				sound = 6;
			}
			break;
		case 7:
			if (m_partPlacement.RotateViewStep(-1, TRUE)) {
				sound = 6;
			}
			break;
		case 9:
			m_partPlacement.BeginViewReset(TRUE);
			break;
		}

		if (sound) {
			MenuSound_Play(m_soundGroupBinding, e_menuSoundCarTurn); // [library:audio]
		}
	}
	else {
		CarModelScreenBase::OnWidgetValueChanged(p_source);
	}
}

// FUNCTION: LEGORACERS 0x00474940
void CarBuildScreen::UpdateHoverRegions()
{
	MenuInputDispatcher::Cursor* cursor = m_cursor;
	if (!cursor || !cursor->m_isCursorVisible) {
		return;
	}

	Rect rect;
	m_sceneView.GetEntityScreenRect(m_partPlacement.GetCarGroup(), &rect);
	m_carViewRegion.SetRect(&rect);
	m_sceneView.GetEntityScreenRect(m_partPlacement.GetPieceEntity(), &rect);
	m_pieceViewRegion.SetRect(&rect);

	LegoS32 x = cursor->m_cursorX + cursor->m_originX;
	LegoS32 y = cursor->m_cursorY + cursor->m_originY;

	if (PointInRect(m_sceneView.GetGlobalRect(), x, y)) {
		if (PointInRect(m_pieceViewRegion.GetRect(), x, y)) {
			if (m_partPlacement.GetFocusedPane() != 1) {
				m_hoverIcon = NULL;
				m_carViewRegion.Deselect(6);
				m_pieceViewRegion.Select(6);
				m_partPlacement.FocusPiece();
			}
			return;
		}

		if (PointInRect(m_carViewRegion.GetRect(), x, y)) {
			if (m_partPlacement.GetFocusedPane() != 2) {
				m_hoverIcon = NULL;
				m_pieceViewRegion.Deselect(6);
				m_carViewRegion.Select(6);
				m_partPlacement.FocusCar();
			}
			return;
		}
	}

	if ((m_pieceViewRegion.GetStateFlags() & MenuIcon::c_flagSelected) ||
		(m_carViewRegion.GetStateFlags() & MenuIcon::c_flagSelected)) {
		m_pieceViewRegion.Deselect(7);
		m_carViewRegion.Deselect(7);
		m_hoverIcon = NULL;
		CarModelScreenBase::Update(0);
		m_hoverIcon = m_rootIcon.FindSelectedLeaf();
		m_selectedIcon = m_hoverIcon;
	}

	m_partPlacement.ClearFocusPane();
}

// FUNCTION: LEGORACERS 0x00474b10
LegoBool32 CarBuildScreen::Update(undefined4 p_elapsed)
{
	// [library:input] LegoRacers4K: no hover highlight of the car / piece (the piece follows the
	// mouse instead), raw keys while no dialog is open, and the pads.
	if (FALSE) {
		UpdateHoverRegions();
	}
	g_menuRawInput = m_dialog->GetOpenCount() == 0;
	m_portCaretMs = (m_portCaretMs + p_elapsed) % 1000; // [library:config]
	m_portNameFlashMs = m_portNameFlashMs > static_cast<LegoS32>(p_elapsed) ? m_portNameFlashMs - p_elapsed : 0;
	m_portNoticeMs = m_portNoticeMs > static_cast<LegoS32>(p_elapsed) ? m_portNoticeMs - p_elapsed : 0;
	PortFollowMouse();
	PortUpdatePads(p_elapsed);
	if (m_portGrid.IsCreated()) {
		if (m_navPending) {
			PortClearPaintPreview(); // never save a preview colour
		}
		else if (m_cursor && m_cursor->IsCursorEnabled() && !m_portHelpOpen && !m_portAskOpen) {
			PortUpdateHover(m_cursor->m_cursorX + m_cursor->m_originX, m_cursor->m_cursorY + m_cursor->m_originY);
		}
		if (m_portPendingPaint >= 0 && m_mode == c_modeBrowse) {
			PortSetPieceColor(m_context->m_carBuildModel.GetPlacedPieceCount() - 1, m_portPendingPaint);
			m_portPendingPaint = -1;
		}
		PortRefreshGrid();
		m_portGrid.OnEvent(p_elapsed);
	}
	if (m_portQueued && m_mode == c_modeBrowse && !m_navPending) {
		LegoS32 queued = m_portQueued;
		m_portQueued = 0;
		if (queued == c_portQueuedUndo) {
			PortUndo();
		}
		else {
			PortRedo();
		}
	}

	if (p_elapsed >= m_doubleClickMs) {
		m_doubleClickMs = 0;
	}
	else {
		m_doubleClickMs -= p_elapsed;
	}

	if (p_elapsed >= m_dragDelayMs) {
		m_dragDelayMs = 0;
	}
	else {
		m_dragDelayMs -= p_elapsed;
	}

	return CarModelScreenBase::Update(p_elapsed);
}

// FUNCTION: LEGORACERS 0x00474b70
GolString* CarBuildScreen::GetHelpString(undefined4 p_index)
{
	if (!p_index) {
		return NULL;
	}

	m_helpStrings.CopyStringByIndex(&m_tooltipText, g_carBuildTextIds[p_index]);
	return &m_tooltipText;
}

// FUNCTION: LEGORACERS 0x00474ba0
GolFont* CarBuildScreen::GetHelpFont(undefined4 p_helpStringId)
{
	if (!p_helpStringId) {
		return NULL;
	}

	LegoChar fontName[sizeof(g_carBuildHelpFontName)];
	::memcpy(fontName, g_carBuildHelpFontName, sizeof(fontName));
	return m_renderer->FindFontByName(fontName);
}

// FUNCTION: LEGORACERS 0x004774e0
void CarBuildScreen::HandleViewDrag(LegoS32 p_deltaX, LegoS32 p_deltaY)
{
	if (m_mode == c_modeBusy) {
		return;
	}

	if (p_deltaX) {
		m_partPlacement.RotateViewAnalog(-(static_cast<LegoFloat>(p_deltaX) * 0.01f));
	}

	if (p_deltaY) {
		m_partPlacement.PitchViewAnalog(static_cast<LegoFloat>(p_deltaY) * 0.01f);
	}
}

// FUNCTION: LEGORACERS 0x00477540
LegoBool32 CarBuildScreen::UndoPiece()
{
	if (m_mode != c_modeBusy) {
		LegoS32 carSetPartId;
		LegoS32 pieceType;
		LegoS32 colorRecordIndex;
		m_partPlacement.UndoLastPiece(&carSetPartId, &pieceType, &colorRecordIndex);

		if (carSetPartId) {
			CarPartCarousel* partCarousel = &m_partCarousel;
			partCarousel->SelectPartByType(carSetPartId);
			partCarousel->SelectChoice(pieceType, colorRecordIndex);

			m_categoryCarousel.SelectChild(&m_categoryIcons[m_context->m_partSet.GetSelectedEntry()->GetIndex()]);
			m_partPlacement.SelectPieceChoice(partCarousel->GetChoiceIndex(partCarousel->GetSelectedIndex()));
			m_nextMode = c_modeResetView;
			return TRUE;
		}
	}

	return FALSE;
}

// [library:input] LegoRacers4K: building with the mouse, keys and pads (see the header).
namespace
{
const LegoU32 c_keyEscape = InputDevice::c_sourceKeyboard | 0x01;
const LegoU32 c_keyTab = InputDevice::c_sourceKeyboard | 0x0f;
const LegoU32 c_keyP = InputDevice::c_sourceKeyboard | 0x19;
const LegoU32 c_keyB = InputDevice::c_sourceKeyboard | 0x30;
const LegoU32 c_keyC = InputDevice::c_sourceKeyboard | 0x2e;
const LegoU32 c_keyQ = InputDevice::c_sourceKeyboard | 0x10;
const LegoU32 c_keyW = InputDevice::c_sourceKeyboard | 0x11;
const LegoU32 c_keyE = InputDevice::c_sourceKeyboard | 0x12;
const LegoU32 c_keyY = InputDevice::c_sourceKeyboard | 0x15;
const LegoU32 c_keyEnter = InputDevice::c_sourceKeyboard | 0x1c;
const LegoU32 c_keyA = InputDevice::c_sourceKeyboard | 0x1e;
const LegoU32 c_keyS = InputDevice::c_sourceKeyboard | 0x1f;
const LegoU32 c_keyD = InputDevice::c_sourceKeyboard | 0x20;
const LegoU32 c_keyZ = InputDevice::c_sourceKeyboard | 0x2c;
const LegoU32 c_keyLeftCtrl = InputDevice::c_sourceKeyboard | 0x1d;
const LegoU32 c_keyRightCtrl = InputDevice::c_sourceKeyboard | 0x9d;
const LegoU32 c_keyLeftShift = InputDevice::c_sourceKeyboard | 0x2a;
const LegoU32 c_keyRightShift = InputDevice::c_sourceKeyboard | 0x36;
const LegoU32 c_keySpace = InputDevice::c_sourceKeyboard | 0x39;
const LegoU32 c_keyPadEnter = InputDevice::c_sourceKeyboard | 0x9c;
const LegoU32 c_keyUp = InputDevice::c_sourceKeyboard | 0xc8;
const LegoU32 c_keyLeft = InputDevice::c_sourceKeyboard | 0xcb;
const LegoU32 c_keyRight = InputDevice::c_sourceKeyboard | 0xcd;
const LegoU32 c_keyDown = InputDevice::c_sourceKeyboard | 0xd0;
} // namespace

LegoBool32 CarBuildScreen::CursorInScene(LegoS32* p_x, LegoS32* p_y)
{
	MenuInputDispatcher::Cursor* cursor = m_cursor;
	if (!cursor) {
		return FALSE;
	}
	*p_x = cursor->m_cursorX + cursor->m_originX;
	*p_y = cursor->m_cursorY + cursor->m_originY;
	return PointInRect(m_sceneView.GetGlobalRect(), *p_x, *p_y);
}

// Returns TRUE/FALSE when the event was this screen's, -1 to let the original handling have it.
LegoS32 CarBuildScreen::HandlePortKey(MenuWidget* p_source, InputEventQueue::Event* p_event, undefined4, undefined4)
{
	LegoU32 key = p_event->m_keyCode;
	LegoU32 source = key & InputDevice::c_sourceMask;
	if (source == InputDevice::c_sourceJoystickButton || source == InputDevice::c_sourceJoystickAxisButton) {
		return TRUE; // the pads are read in PortUpdatePads
	}

	if (source == InputDevice::c_sourceMouse) {
		LegoS32 x;
		LegoS32 y;
		LegoBool32 inScene = CursorInScene(&x, &y);
		if (key == c_carBuildMouseButton0 && p_source == GetRootIcon() && !inScene && m_portGrid.IsCreated()) {
			if (p_event->m_isRepeat || PortClickColumn(x, y)) {
				return TRUE;
			}
		}
		if (p_source != GetRootIcon() || !inScene || m_mode != c_modeBrowse) {
			return -1;
		}
		// Shift + left or right drag turns the camera (the original's car view mode; letting go
		// snaps it); a left click places, a right click takes the brick under the cursor off.
		LegoBool32 shift = m_portShift || (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
		if ((key == c_carBuildMouseButton0 || key == c_carBuildMouseButton1) && shift) {
			if (!p_event->m_isRepeat) {
				m_nextMode = c_modeCarView;
				m_rootIcon.SetFocus();
			}
			return TRUE;
		}
		if (key == c_carBuildMouseButton0) {
			if (!p_event->m_isRepeat) {
				PortPlace();
			}
			return TRUE;
		}
		if (key == c_carBuildMouseButton1) {
			if (!p_event->m_isRepeat && !m_portRightHeld) {
				m_portRightHeld = TRUE; // the press arrives more than once; one removal per press
				PortRemoveAt(x, y);
			}
			return TRUE;
		}
		return -1;
	}

	if (source != InputDevice::c_sourceKeyboard) {
		return -1;
	}

	// The game reads keys a frame late, so SDL's live modifier state may already be released.
	LegoBool32 ctrl = m_portCtrl || (SDL_GetModState() & SDL_KMOD_CTRL) != 0;
	switch (key) {
	case c_keyLeftCtrl:
	case c_keyRightCtrl:
		m_portCtrl = TRUE;
		return -1;
	case c_keyLeftShift:
	case c_keyRightShift:
		m_portShift = TRUE;
		return -1;
	case c_keyZ:
		if (ctrl && !p_event->m_isRepeat) {
			PortUndo();
		}
		return TRUE;
	case c_keyY:
		if (ctrl && !p_event->m_isRepeat) {
			PortRedo();
		}
		return TRUE;
	case c_keyW:
		PortMove(c_carBuildKeyboardUp, p_event->m_isRepeat);
		return TRUE;
	case c_keyA:
		PortMove(c_carBuildKeyboardLeft, p_event->m_isRepeat);
		return TRUE;
	case c_keyS:
		PortMove(c_carBuildKeyboardDown, p_event->m_isRepeat);
		return TRUE;
	case c_keyD:
		PortMove(c_carBuildKeyboardRight, p_event->m_isRepeat);
		return TRUE;
	// Arrow keys pick in the column (Master 11-30): bricks step 1 / a row, paints the same on 3 columns.
	case c_keyLeft:
		PortStepColumn(-1, 0);
		return TRUE;
	case c_keyRight:
		PortStepColumn(1, 0);
		return TRUE;
	case c_keyUp:
		PortStepColumn(0, -1);
		return TRUE;
	case c_keyDown:
		PortStepColumn(0, 1);
		return TRUE;
	case c_keyQ:
		if (!p_event->m_isRepeat) {
			PortRotate(3);
		}
		return TRUE;
	case c_keyE:
		if (!p_event->m_isRepeat) {
			PortRotate(1);
		}
		return TRUE;
	case c_keySpace: // Space places (Master: not Enter)
		if (!p_event->m_isRepeat) {
			PortPlace();
		}
		return TRUE;
	case c_keyEnter:
	case c_keyPadEnter:
		return TRUE;
	case c_keyB:
		if (!p_event->m_isRepeat) {
			PortSetTab(c_portTabBricks);
		}
		return TRUE;
	case c_keyP:
		if (!p_event->m_isRepeat) {
			PortSetTab(c_portTabPaint);
		}
		return TRUE;
	case c_keyTab:
		if (m_portTab == c_portTabChassis) {
			PortStepColumn((SDL_GetModState() & SDL_KMOD_SHIFT) ? -1 : 1, 0);
		}
		else if (m_portTab == c_portTabBricks) {
			PortStepCell((SDL_GetModState() & SDL_KMOD_SHIFT) ? -1 : 1);
		}
		else {
			LegoS32 step = (SDL_GetModState() & SDL_KMOD_SHIFT) ? c_portColors - 1 : 1;
			PortSetPaintColor((m_portPaintColor + step) % c_portColors);
		}
		return TRUE;
	case c_keyEscape:
		if (!p_event->m_isRepeat) {
			PortExit(c_portExitBack);
		}
		return TRUE;
	case c_keyC:
		if (!p_event->m_isRepeat) {
			PortSetTab(c_portTabChassis);
		}
		return TRUE;
	}
	return -1;
}

void CarBuildScreen::PortPlace()
{
	if (m_portTab == c_portTabChassis) {
		PortPickChassisCell(m_portChassisCursor); // [library:config]
		return;
	}
	if (m_portTab == c_portTabPaint) {
		PortPaintHovered();
		return;
	}
	if (m_mode != c_modeBrowse && m_mode != c_modePieceView) {
		return;
	}
	if (m_partPlacement.CommitPiece()) {
		SDL_Log(
			"Build car: brick placed (%d pieces)",
			static_cast<int>(m_context->m_carBuildModel.GetPlacedPieceCount())
		);
		m_nextMode = c_modeBusy;
		m_carouselAction = 4;
		m_portRedoCount = 0;
		m_portRedoCarCount = 0;
		PortPushHistory(-1, 0, 0);
	}
}

void CarBuildScreen::PortUndo()
{
	CarBuildModel* model = &m_context->m_carBuildModel;
	LegoS32 count = model->GetPlacedPieceCount();
	PortClearPaintPreview();
	if (m_portHistoryCount > 0 && m_portHistory[m_portHistoryCount - 1].m_paintIndex == c_portCarAction) {
		if (m_mode != c_modeBrowse) {
			m_portQueued = c_portQueuedUndo;
			return;
		}
		m_portHistoryCount--;
		if (!PortUndoCar()) {
			MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
			return;
		}
		if (m_portRedoCount == c_portRedoMax) {
			::memmove(m_portRedo, m_portRedo + 1, sizeof(RedoEntry) * (c_portRedoMax - 1));
			m_portRedoCount--;
		}
		RedoEntry* redo = &m_portRedo[m_portRedoCount++];
		::memset(redo, 0, sizeof(*redo));
		redo->m_paintIndex = c_portCarAction;
		redo->m_removeIndex = -1;
		m_soundGroupBinding->PlaySoundByIndex(0x16);
		return;
	}
	if (m_portHistoryCount > 0 && m_portHistory[m_portHistoryCount - 1].m_removeIndex >= 0) {
		if (m_mode != c_modeBrowse) {
			m_portQueued = c_portQueuedUndo;
			return;
		}
		PortAction* action = &m_portHistory[m_portHistoryCount - 1];
		if (!model->PortInsertPiece(action->m_removeIndex, action->m_removed)) {
			MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
			return;
		}
		model->UpdateOffset(TRUE);
		model->RebuildModel(1, 127);
		if (m_portRedoCount == c_portRedoMax) {
			::memmove(m_portRedo, m_portRedo + 1, sizeof(RedoEntry) * (c_portRedoMax - 1));
			m_portRedoCount--;
		}
		RedoEntry* redo = &m_portRedo[m_portRedoCount++];
		::memset(redo, 0, sizeof(*redo));
		redo->m_paintIndex = -1;
		redo->m_removeIndex = action->m_removeIndex;
		m_portHistoryCount--;
		m_soundGroupBinding->PlaySoundByIndex(0x16);
		return;
	}
	if (m_portHistoryCount > 0 && m_portHistory[m_portHistoryCount - 1].m_paintIndex >= 0) {
		if (m_mode != c_modeBrowse) {
			m_portQueued = c_portQueuedUndo;
			return;
		}
		PortAction action = m_portHistory[--m_portHistoryCount];
		PortSetPieceColor(action.m_paintIndex, action.m_oldColor);
		if (m_portRedoCount == c_portRedoMax) {
			::memmove(m_portRedo, m_portRedo + 1, sizeof(RedoEntry) * (c_portRedoMax - 1));
			m_portRedoCount--;
		}
		RedoEntry* redo = &m_portRedo[m_portRedoCount++];
		::memset(redo, 0, sizeof(*redo));
		redo->m_paintIndex = action.m_paintIndex;
		redo->m_removeIndex = -1;
		redo->m_x = action.m_oldColor;
		redo->m_colorRecordIndex = action.m_newColor;
		m_soundGroupBinding->PlaySoundByIndex(0x16);
		return;
	}
	if (m_mode == c_modeBusy && count > 1) {
		m_portQueued = c_portQueuedUndo; // when the current animation ends
		return;
	}
	if (count <= 1) {
		MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
		return;
	}
	RedoEntry entry;
	LegoS32 height;
	model->GetPieceInfo(
		count - 1,
		&entry.m_record,
		&entry.m_x,
		&entry.m_y,
		&height,
		&entry.m_rotation,
		&entry.m_colorRecordIndex,
		&entry.m_partType
	);
	entry.m_paintIndex = -1;
	entry.m_removeIndex = -1;
	if (PortUndoPiece()) {
		if (m_portHistoryCount > 0) {
			m_portHistoryCount--;
		}
		if (m_portRedoCount == c_portRedoMax) {
			::memmove(m_portRedo, m_portRedo + 1, sizeof(RedoEntry) * (c_portRedoMax - 1));
			m_portRedoCount--;
		}
		m_portRedo[m_portRedoCount++] = entry;
		m_nextMode = c_modeResetView;
	}
}

// Puts the last undone brick back the way placing does (the same pick, the same drop).
void CarBuildScreen::PortRedo()
{
	if (m_portRedoCount == 0) {
		MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
		return;
	}
	if (m_mode == c_modeBusy) {
		m_portQueued = c_portQueuedRedo; // when the current animation ends
		return;
	}
	RedoEntry entry = m_portRedo[m_portRedoCount - 1];
	PortClearPaintPreview();
	if (entry.m_paintIndex == c_portCarAction) {
		if (m_mode != c_modeBrowse) {
			m_portQueued = c_portQueuedRedo;
			return;
		}
		m_portRedoCount--;
		if (!PortRedoCar()) {
			MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
			return;
		}
		PortPushHistory(c_portCarAction, 0, 0);
		m_soundGroupBinding->PlaySoundByIndex(0x16);
		return;
	}
	if (entry.m_removeIndex >= 0) {
		if (m_mode != c_modeBrowse) {
			m_portQueued = c_portQueuedRedo;
			return;
		}
		m_portRedoCount--;
		if (!PortRemovePiece(entry.m_removeIndex)) {
			MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
		}
		return;
	}
	if (entry.m_paintIndex >= 0) {
		if (m_mode != c_modeBrowse) {
			m_portQueued = c_portQueuedRedo;
			return;
		}
		PortSetPieceColor(entry.m_paintIndex, entry.m_colorRecordIndex);
		PortPushHistory(entry.m_paintIndex, entry.m_x, entry.m_colorRecordIndex);
		m_portRedoCount--;
		m_soundGroupBinding->PlaySoundByIndex(0x16);
		return;
	}
	LegoBool32 exact = PortSelectPiece(entry.m_partType, entry.m_record->m_pieceType, entry.m_colorRecordIndex);
	m_partPlacement.PlaceAt(entry.m_x, entry.m_y, entry.m_rotation);
	if (m_partPlacement.CommitPiece()) {
		m_portPendingPaint = exact ? -1 : entry.m_colorRecordIndex; // a painted brick: paint it once down
		m_portRedoCount--;
		PortPushHistory(-1, 0, 0);
		m_nextMode = c_modeBusy;
		m_carouselAction = 4;
	}
}

void CarBuildScreen::PortRotate(LegoS32 p_turns)
{
	if (m_mode == c_modeBusy) {
		return;
	}
	for (LegoS32 i = 0; i < p_turns; i++) {
		m_partPlacement.RotatePiece();
	}
	m_soundGroupBinding->PlaySoundByIndex(0x16);
}

// Moves the piece one stud the way an arrow key does (relative to the camera).
void CarBuildScreen::PortMove(LegoU32 p_arrowKey, LegoBool32 p_repeat)
{
	InputEventQueue::Event event;
	::memset(&event, 0, sizeof(event));
	event.m_keyCode = p_arrowKey;
	event.m_isPressed = TRUE;
	event.m_isRepeat = p_repeat ? TRUE : FALSE;
	HandleBuildKey(GetRootIcon(), &event, 0, 0);
}

// The piece goes where the mouse points, whenever the mouse moves over the preview.
void CarBuildScreen::PortFollowMouse()
{
	LegoS32 x;
	LegoS32 y;
	LegoBool32 inside = CursorInScene(&x, &y);
	LegoBool32 moved = x != m_portLastX || y != m_portLastY;
	m_portLastX = x;
	m_portLastY = y;
	if (!inside || !moved || m_mode != c_modeBrowse || !m_cursor->IsCursorEnabled() || m_portTab != c_portTabBricks ||
		m_portHelpOpen || m_portAskOpen) {
		return;
	}
	// [library:audio] Moving the brick over the car is silent (Master, 12-01).
	m_partPlacement.FollowScreenPoint(static_cast<LegoFloat>(x), static_cast<LegoFloat>(y));
}

// Pads (all of them): stick / d-pad move the piece, A places, B undoes, Y redoes, X rotates,
// LB / RB step bricks (or paints), LT / RT turn grid pages, the left stick's click switches tab, the right
// stick turns the camera and its click opens the help sheet, Back / Start finish.
void CarBuildScreen::PortUpdatePads(LegoU32 p_elapsed)
{
	LegoU32 buttons = 0;
	LegoFloat leftX = 0.0f;
	LegoFloat leftY = 0.0f;
	LegoFloat rightX = 0.0f;
	LegoFloat rightY = 0.0f;
	int count = 0;
	SDL_JoystickID* ids = SDL_GetGamepads(&count);
	for (int i = 0; ids && i < count; i++) {
		SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[i]);
		if (!pad) {
			continue;
		}
		for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && b < 30; b++) {
			if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b))) {
				buttons |= 1u << b;
			}
		}
		if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16000) {
			buttons |= 1u << 30;
		}
		if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000) {
			buttons |= 1u << 31;
		}
		auto axis = [pad](SDL_GamepadAxis p_axis) {
			return static_cast<LegoFloat>(SDL_GetGamepadAxis(pad, p_axis)) / 32767.0f;
		};
		LegoFloat lx = axis(SDL_GAMEPAD_AXIS_LEFTX);
		LegoFloat ly = axis(SDL_GAMEPAD_AXIS_LEFTY);
		LegoFloat rx = axis(SDL_GAMEPAD_AXIS_RIGHTX);
		LegoFloat ry = axis(SDL_GAMEPAD_AXIS_RIGHTY);
		if (lx * lx + ly * ly > leftX * leftX + leftY * leftY) {
			leftX = lx;
			leftY = ly;
		}
		if (rx * rx + ry * ry > rightX * rightX + rightY * rightY) {
			rightX = rx;
			rightY = ry;
		}
	}
	SDL_free(ids);

	LegoU32 pressed = buttons & ~m_portPadButtons;
	m_portPadButtons = buttons;
	if (m_navPending || m_dialog->GetOpenCount() > 0) {
		return;
	}
	// The unsaved-changes question: left / right choose, A picks, B keeps building.
	if (m_portAskOpen) {
		if (pressed & ((1u << SDL_GAMEPAD_BUTTON_DPAD_LEFT) | (1u << SDL_GAMEPAD_BUTTON_DPAD_RIGHT))) {
			m_portAskChoice = 1 - m_portAskChoice;
		}
		if (pressed & (1u << SDL_GAMEPAD_BUTTON_SOUTH)) {
			if (m_portAskChoice == 0) {
				PortExit(c_portExitBack);
			}
			else {
				m_portAskOpen = FALSE;
			}
		}
		if (pressed & ((1u << SDL_GAMEPAD_BUTTON_EAST) | (1u << SDL_GAMEPAD_BUTTON_BACK))) {
			m_portAskOpen = FALSE;
		}
		return;
	}
	// Pressing the right stick opens the help sheet; while it is open, any button closes it.
	if (m_portHelpOpen) {
		if (pressed) {
			PortSetHelp(FALSE);
		}
		return;
	}
	if (pressed & (1u << SDL_GAMEPAD_BUTTON_RIGHT_STICK)) {
		PortSetHelp(TRUE);
		return;
	}

	if (pressed & (1u << SDL_GAMEPAD_BUTTON_SOUTH)) {
		PortPlace();
	}
	if (pressed & (1u << SDL_GAMEPAD_BUTTON_EAST)) {
		PortUndo();
	}
	if (pressed & (1u << SDL_GAMEPAD_BUTTON_NORTH)) {
		PortRedo();
	}
	if (pressed & (1u << SDL_GAMEPAD_BUTTON_WEST)) {
		PortRotate(1);
	}
	if (m_mode != c_modeBusy) {
		if (pressed & (1u << SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) {
			if (m_portTab == c_portTabChassis) {
				PortStepColumn(-1, 0);
			}
			else if (m_portTab == c_portTabBricks) {
				PortStepCell(-1);
			}
			else {
				PortSetPaintColor((m_portPaintColor + c_portColors - 1) % c_portColors);
			}
		}
		if (pressed & (1u << SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) {
			if (m_portTab == c_portTabChassis) {
				PortStepColumn(1, 0);
			}
			else if (m_portTab == c_portTabBricks) {
				PortStepCell(1);
			}
			else {
				PortSetPaintColor((m_portPaintColor + 1) % c_portColors);
			}
		}
		if (pressed & (1u << SDL_GAMEPAD_BUTTON_LEFT_STICK)) {
			// CHASSIS, BRICKS, PAINT, CHASSIS...
			PortSetTab(
				m_portTab == c_portTabChassis  ? c_portTabBricks
				: m_portTab == c_portTabBricks ? c_portTabPaint
											   : c_portTabChassis
			);
		}
		LegoS32 pages = (m_portShapeCount + BrickGrid::c_cells - 1) / BrickGrid::c_cells;
		if ((pressed & (1u << 30)) && pages > 1) {
			m_portPage = (m_portPage + pages - 1) % pages;
		}
		if ((pressed & (1u << 31)) && pages > 1) {
			m_portPage = (m_portPage + 1) % pages;
		}
	}
	if (pressed & (1u << SDL_GAMEPAD_BUTTON_BACK)) {
		PortExit(c_portExitBack);
		return;
	}
	if (pressed & (1u << SDL_GAMEPAD_BUTTON_START)) {
		PortExit(c_portExitFinish);
		return;
	}

	// Stick or d-pad: one stud now, then repeating while held.
	LegoU32 arrow = 0;
	if (buttons & (1u << SDL_GAMEPAD_BUTTON_DPAD_UP) || leftY < -0.5f) {
		arrow = c_carBuildKeyboardUp;
	}
	else if (buttons & (1u << SDL_GAMEPAD_BUTTON_DPAD_DOWN) || leftY > 0.5f) {
		arrow = c_carBuildKeyboardDown;
	}
	else if (buttons & (1u << SDL_GAMEPAD_BUTTON_DPAD_LEFT) || leftX < -0.5f) {
		arrow = c_carBuildKeyboardLeft;
	}
	else if (buttons & (1u << SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || leftX > 0.5f) {
		arrow = c_carBuildKeyboardRight;
	}
	if (arrow != m_portPadArrow) {
		m_portPadArrow = arrow;
		m_portPadRepeatMs = 300;
		if (arrow && m_mode == c_modeBrowse) {
			PortMove(arrow, FALSE);
		}
	}
	else if (arrow) {
		m_portPadRepeatMs -= static_cast<LegoS32>(p_elapsed);
		if (m_portPadRepeatMs <= 0) {
			m_portPadRepeatMs = 140;
			if (m_mode == c_modeBrowse) {
				PortMove(arrow, TRUE);
			}
		}
	}

	// Right stick: the camera, snapping to the nearest view when it lets go.
	const LegoFloat c_deadZone = 0.25f;
	LegoBool32 turning = rightX * rightX + rightY * rightY > c_deadZone * c_deadZone;
	if (turning && (m_mode == c_modeBrowse || m_mode == c_modeCarView)) {
		LegoFloat elapsed = static_cast<LegoFloat>(p_elapsed);
		if (rightX > c_deadZone || rightX < -c_deadZone) {
			m_partPlacement.RotateViewAnalog(-rightX * elapsed * 0.004f);
		}
		if (rightY > c_deadZone || rightY < -c_deadZone) {
			m_partPlacement.PitchViewAnalog(rightY * elapsed * 0.002f);
		}
		m_portPadCamera = TRUE;
	}
	else if (m_portPadCamera && !turning) {
		m_portPadCamera = FALSE;
		m_partPlacement.SnapViewRotation();
		m_partPlacement.SnapViewPitch();
	}
}

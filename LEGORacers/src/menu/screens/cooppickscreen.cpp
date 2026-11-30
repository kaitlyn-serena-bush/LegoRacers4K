// [library:input] LegoRacers4K: simultaneous 2-4 player Versus racer pick; see cooppickscreen.h.

#include "menu/screens/cooppickscreen.h"

#include "golhashtable.h"
#include "render/gold3drenderdevice.h"
#include "font/golfont.h"
#include "input/inputmanager.h"
#include "input/joystickdevice.h"
#include "input/keyboarddevice.h"
#include "menu/menugamecontext.h"
#include "menu/menuinputdispatcher.h"
#include "menu/menuscreencreateparams.h"
#include "menu/menuscreenid.h"
#include "world/golworlddatabase.h"

#include <SDL3/SDL.h>
#include <miniwin/miniwinapp.h>
#include <string.h>

namespace
{
const LegoU32 c_keyEscape = InputDevice::c_sourceKeyboard | 0x01;
const LegoU32 c_padA = InputDevice::c_sourceJoystickButton | 0;
const LegoU32 c_padB = InputDevice::c_sourceJoystickButton | 1;
const LegoU32 c_padStart = InputDevice::c_sourceJoystickButton | 6;
// Start slots on every track's grid (STARTPOS.SPB); racers past this would share a slot.
const LegoU32 c_gridSlotCount = 6;

// Menus normally map every pad button to "accept" (MenuInputHandler::MapAllJoystickButtons).
undefined2 g_acceptAllMapping[256];

void MoveTo(MenuWidget* p_widget, LegoS32 p_left, LegoS32 p_top)
{
	Rect rect = *p_widget->GetRect();
	rect.m_right += p_left - rect.m_left;
	rect.m_bottom += p_top - rect.m_top;
	rect.m_left = p_left;
	rect.m_top = p_top;
	p_widget->SetRect(&rect);
}
} // namespace

CoopPickScreen::CoopPickScreen()
{
	Reset();
}

CoopPickScreen::~CoopPickScreen()
{
	Destroy();
}

LegoBool32 CoopPickScreen::Destroy()
{
	if (m_initialized) {
		g_menuRawInput = FALSE;
		for (LegoU32 i = 0; i < sizeOfArray(g_acceptAllMapping); i++) {
			g_acceptAllMapping[i] = 4;
		}
		InputManager* inputManager = m_context->m_context->m_golApp->GetInputManager();
		for (LegoS32 i = 0; i < inputManager->GetJoystickCount(); i++) {
			JoystickDevice* joystick = inputManager->GetJoystick(i);
			if (joystick) {
				joystick->SetEventMappings(g_acceptAllMapping, NULL);
			}
		}
	}
	return RacerModelScreenBase::Destroy();
}

void CoopPickScreen::Reset()
{
	::memset(m_lineBuffers, 0, sizeof(m_lineBuffers));
	::memset(m_presetEvents, 0, sizeof(m_presetEvents));
	for (LegoS32 i = 0; i < c_panelCount; i++) {
		m_panelPresets[i] = c_coopPresetNone;
		m_panelReady[i] = FALSE;
		m_panelDimmed[i] = FALSE;
	}
	m_playerCount = 2;
	RacerModelScreenBase::Reset();
}

static void PanelOrigin(LegoS32 p_panel, LegoS32 p_count, LegoS32* p_x, LegoS32* p_y)
{
	*p_x = (p_panel % 2) * 320;
	*p_y = p_count <= 2 ? 120 : (p_panel / 2) * 240;
}

void CoopPickScreen::CreateWidgets()
{
	LegoS32 i;

	CreateImage(&m_photoImage, 0x49, 0x49);

	if (g_hashTable != NULL) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA\\RS_SET");
	}

	MenuFramedSceneView::CreateParams* source = static_cast<MenuFramedSceneView::CreateParams*>(GetBindingEntry(0x6e));
	for (i = 0; i < m_modelSlotCount && source; i++) {
		LegoS32 x, y;
		PanelOrigin(i, m_modelSlotCount, &x, &y);

		MenuFramedSceneView::CreateParams createParams = *source;
		ApplyWidgetDefaults(&createParams);
		if (createParams.m_unk0x84) {
			ApplyWidgetDefaults(createParams.m_unk0x84);
		}
		createParams.m_rect.m_left = x + 6;
		createParams.m_rect.m_top = y + 4;
		createParams.m_rect.m_right = x + 314;
		createParams.m_rect.m_bottom = y + 236;
		createParams.m_eventCode = 0;
		createParams.m_worldScale = 1.0f;
		createParams.m_aspectScale = GetAspectScale();
		m_sceneViews[i].Create(&createParams, m_useBinaryFiles);
	}

	if (g_hashTable != NULL) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA");
	}

	// Text sits on top of each panel's 3D view: title at the top, the rest along the bottom.
	static const LegoS32 c_lineOffsets[c_lineCount] = {10, 150, 172, 190, 212};
	for (i = 0; i < m_modelSlotCount; i++) {
		LegoS32 x, y;
		PanelOrigin(i, m_modelSlotCount, &x, &y);
		for (LegoS32 line = 0; line < c_lineCount; line++) {
			CreateTextLabel(&m_lines[i][line], 0x3a, 0x37, 0x37);
			Rect rect;
			rect.m_left = x + 16;
			rect.m_top = y + c_lineOffsets[line];
			rect.m_right = x + 306;
			rect.m_bottom = rect.m_top + 18;
			m_lines[i][line].SetRect(&rect);
		}
	}

	CreateModelSlots();
}

LegoBool32 CoopPickScreen::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	CoopVersusSettings* settings = CoopVersus_GetSettings();
	m_playerCount = settings->m_playerCount;
	if (m_playerCount < 2) {
		m_playerCount = 2;
	}
	if (m_playerCount > c_panelCount) {
		m_playerCount = c_panelCount;
	}

	undefined4 params[3];
	params[0] = m_playerCount;
	params[1] = 1;
	params[2] = 0xffff3;
	p_context->m_saveSystem.GetActiveRecord().ClearSelectedRecords();

	// Widgets and bindings come from the single-player pick screen (pickrcr.mib).
	p_createParams->m_menuId = c_menuPickRacer;
	if (!RacerModelScreenBase::Initialize(p_context, p_createParams, params)) {
		return FALSE;
	}

	for (LegoS32 preset = 0; preset < c_coopPresetCount; preset++) {
		CoopControls_GetPresetEvents(preset, m_presetEvents[preset]);
	}

	// Read raw pad buttons and every key (menu focus navigation is off on this screen).
	InputManager* inputManager = m_context->m_context->m_golApp->GetInputManager();
	for (LegoS32 i = 0; i < inputManager->GetJoystickCount(); i++) {
		JoystickDevice* joystick = inputManager->GetJoystick(i);
		if (joystick) {
			joystick->SetAxisButtonEventsEnabled(TRUE);
			joystick->SetEventMappings(NULL, NULL);
		}
	}
	g_menuRawInput = TRUE;

	for (LegoS32 i = 0; i < m_modelSlotCount; i++) {
		m_lineStrings[i][1].CopyFromBufSelection(m_lineBuffers[i][1], 0x10);
		SwapSlotModel(i);
		RefreshPanel(i);
	}

	SetupLighting();
	return TRUE;
}

void CoopPickScreen::SetLine(LegoS32 p_panel, LegoS32 p_line, const char* p_text)
{
	undefined2* buffer = m_lineBuffers[p_panel][p_line];
	LegoU32 i = 0;
	for (; p_text[i] && i < c_textLength - 1; i++) {
		buffer[i] = static_cast<LegoU8>(p_text[i]);
	}
	buffer[i] = 0;
	m_lineStrings[p_panel][p_line].CopyFromBufSelection(buffer, static_cast<undefined2>(i + 1));
	m_lines[p_panel][p_line].SetString(&m_lineStrings[p_panel][p_line], 0);
}

void CoopPickScreen::RefreshPanel(LegoS32 p_panel)
{
	char text[128];
	LegoS32 preset = m_panelPresets[p_panel];

	if (preset == c_coopPresetNone) {
		SDL_snprintf(text, sizeof(text), "PLAYER %d", p_panel + 1);
	}
	else if (preset < c_coopPresetKeyboard1) {
		SDL_snprintf(text, sizeof(text), "PLAYER %d - GAMEPAD %d", p_panel + 1, preset + 1);
	}
	else {
		SDL_snprintf(text, sizeof(text), "PLAYER %d - KEYS %d", p_panel + 1, preset - c_coopPresetKeyboard1 + 1);
	}
	SetLine(p_panel, 0, text);

	SaveRecordList::Record* record = m_recordCursors[p_panel].GetSelectedRecord();
	if (record) {
		record->GetName(&m_lineStrings[p_panel][1]);
		m_lines[p_panel][1].SetString(&m_lineStrings[p_panel][1], 0);
	}

	// [library:input] LegoRacers4K: the hints under the racer ("TO JOIN, PRESS ^", "< CHOOSE RACER >",
	// "^ READY", "v LEAVE") are drawn in Draw() with real arrow shapes (the font has no arrows).
	SetLine(p_panel, 2, "");
	SetLine(p_panel, 3, "");
	SetLine(p_panel, 4, "");
}

namespace
{
enum {
	c_hintArrowLeft = 0,
	c_hintArrowRight,
	c_hintArrowUp,
	c_hintArrowDown,
	c_hintArrowNone,
};

// A solid triangle pointing p_dir, p_size units tall/wide, centred on (p_cx, p_cy), made of thin
// strips (MiniwinStill_Fill only fills rectangles).
void FillArrow(LegoFloat p_cx, LegoFloat p_cy, LegoFloat p_size, LegoS32 p_dir, LegoU32 p_color)
{
	const LegoS32 c_steps = 16;
	LegoFloat half = p_size * 0.5f;
	LegoFloat depth = p_size * 0.86f; // equilateral-ish
	for (LegoS32 i = 0; i < c_steps; i++) {
		LegoFloat f0 = static_cast<LegoFloat>(i) / c_steps;
		LegoFloat f1 = static_cast<LegoFloat>(i + 1) / c_steps;
		LegoFloat spread = half * (1.0f - (f0 + f1) * 0.5f); // wide at the base, a point at the tip
		LegoFloat a0 = -depth * 0.5f + depth * f0;           // from the base towards the tip
		LegoFloat a1 = -depth * 0.5f + depth * f1;
		switch (p_dir) {
		case c_hintArrowRight:
			MiniwinStill_Fill(p_cx + a0, p_cy - spread, p_cx + a1, p_cy + spread, p_color);
			break;
		case c_hintArrowLeft:
			MiniwinStill_Fill(p_cx - a1, p_cy - spread, p_cx - a0, p_cy + spread, p_color);
			break;
		case c_hintArrowDown:
			MiniwinStill_Fill(p_cx - spread, p_cy + a0, p_cx + spread, p_cy + a1, p_color);
			break;
		case c_hintArrowUp:
			MiniwinStill_Fill(p_cx - spread, p_cy - a1, p_cx + spread, p_cy - a0, p_color);
			break;
		}
	}
}
} // namespace

// [library:input] LegoRacers4K: one hint row centred in a text line: optional arrow, words,
// optional arrow ("< CHOOSE RACER >", "^ READY", "TO JOIN, PRESS ^").
void CoopPickScreen::DrawHint(LegoS32 p_panel, LegoS32 p_row, LegoS32 p_before, const char* p_text, LegoS32 p_after)
{
	GolFont* font = m_renderer ? m_renderer->FindFontByName("font_ths") : NULL;
	if (!font) {
		return;
	}
	LegoS32 rawWidth = 0;
	LegoS32 rawHeight = 0;
	font->MeasureString(p_text, &rawWidth, &rawHeight);
	if (rawHeight <= 0) {
		return;
	}
	// Text c_hintHeight units tall (the panel's other lines are about that size).
	const LegoFloat c_hintHeight = 13.0f;
	LegoFloat scale = c_hintHeight / static_cast<LegoFloat>(rawHeight);
	LegoFloat width = static_cast<LegoFloat>(rawWidth) * scale;
	LegoFloat height = c_hintHeight;
	// Rows 0-2 under the racer's name, 16 units apart, clear of the panel's bottom edge.
	const Rect* rect = m_lines[p_panel][2].GetRect();
	LegoFloat size = height * 0.62f;
	LegoFloat gap = size * 0.7f;
	LegoFloat total = width;
	total += p_before != c_hintArrowNone ? size + gap : 0.0f;
	total += p_after != c_hintArrowNone ? size + gap : 0.0f;
	LegoFloat x = static_cast<LegoFloat>(rect->m_left + rect->m_right) * 0.5f - total * 0.5f;
	LegoFloat middle = static_cast<LegoFloat>(rect->m_top) + 6.0f + 16.0f * static_cast<LegoFloat>(p_row);
	const LegoU32 c_white = 0xffffffff;
	if (p_before != c_hintArrowNone) {
		FillArrow(x + size * 0.5f, middle, size, p_before, c_white);
		x += size + gap;
	}
	font->SetColor(c_white);
	m_renderer->DrawCString(
		p_text,
		font,
		static_cast<LegoS32>(x + 0.5f),
		static_cast<LegoS32>(middle - height * 0.5f + 0.5f),
		scale,
		scale,
		NULL,
		0
	);
	x += width + gap;
	if (p_after != c_hintArrowNone) {
		FillArrow(x + size * 0.5f, middle, size, p_after, c_white);
	}
}

LegoBool32 CoopPickScreen::Draw(Rect* p_arg1, Rect* p_arg2)
{
	LegoBool32 result = RacerModelScreenBase::Draw(p_arg1, p_arg2);
	for (LegoS32 panel = 0; panel < m_modelSlotCount && panel < c_panelCount; panel++) {
		if (m_panelPresets[panel] == c_coopPresetNone) {
			DrawHint(panel, 1, c_hintArrowNone, "TO JOIN, PRESS", c_hintArrowUp);
		}
		else if (m_panelReady[panel]) {
			DrawHint(panel, 1, c_hintArrowNone, "READY!", c_hintArrowNone);
			DrawHint(panel, 2, c_hintArrowDown, "NOT READY", c_hintArrowNone);
		}
		else {
			DrawHint(panel, 0, c_hintArrowLeft, "CHOOSE RACER", c_hintArrowRight);
			DrawHint(panel, 1, c_hintArrowUp, "READY", c_hintArrowNone);
			DrawHint(panel, 2, c_hintArrowDown, "LEAVE", c_hintArrowNone);
		}
	}
	return result;
}

void CoopPickScreen::SetSlotDimmed(LegoS32 p_panel, LegoBool32 p_dimmed)
{
	if (m_panelDimmed[p_panel] == p_dimmed) {
		return;
	}
	m_panelDimmed[p_panel] = p_dimmed;

	GolWorldDatabase** database = m_sceneViews[p_panel].GetWorldAddress();
	GolRenderDevice::MaterialColor* materialColor = (*database)->GetAmbientMaterial();
	GolRenderDevice::Light* light = (*database)->GetLight();

	ColorRGBA color = materialColor->GetColor();
	ColorRGBA lightColor = light->GetColor();
	if (p_dimmed) {
		color.m_red >>= 1;
		color.m_grn >>= 1;
		color.m_blu >>= 1;
		lightColor.m_red >>= 1;
		lightColor.m_grn >>= 1;
		lightColor.m_blu >>= 1;
	}
	else {
		color.m_red <<= 1;
		color.m_grn <<= 1;
		color.m_blu <<= 1;
		lightColor.m_red <<= 1;
		lightColor.m_grn <<= 1;
		lightColor.m_blu <<= 1;
	}
	materialColor->SetColor(color);
	light->SetColor(lightColor);
}

void CoopPickScreen::ChangeRacer(LegoS32 p_panel, LegoBool32 p_next)
{
	m_context->m_modelBuilder.RefreshMenuResources();
	if (p_next) {
		SelectNextRecord(p_panel);
	}
	else {
		SelectPreviousRecord(p_panel);
	}

	// Rebuilding menu resources invalidates the other panels' models.
	for (LegoS32 j = 0; j < m_modelSlotCount; j++) {
		if (j != p_panel) {
			SwapSlotModel(j);
		}
	}
	RefreshPanel(p_panel);
}

// LegoRacers4K: whoever joins first is player 1, the next player 2, and so on (keyboard or
// pad alike; Master, 2026-11-30). -1 = all panels taken.
LegoS32 CoopPickScreen::JoinPanel(LegoS32)
{
	for (LegoS32 i = 0; i < m_modelSlotCount; i++) {
		if (m_panelPresets[i] == c_coopPresetNone) {
			return i;
		}
	}
	return -1;
}

LegoS32 CoopPickScreen::PresetForEvent(InputEventQueue::Event* p_event, LegoS32* p_action)
{
	InputManager* inputManager = m_context->m_context->m_golApp->GetInputManager();
	LegoU32 code = p_event->m_keyCode;
	*p_action = -1;

	if (p_event->m_device == inputManager->GetKeyboard()) {
		// Presets already in use win when two sets share a key.
		for (LegoS32 pass = 0; pass < 2; pass++) {
			for (LegoS32 preset = c_coopPresetKeyboard1; preset < c_coopPresetCount; preset++) {
				LegoBool32 joined = FALSE;
				for (LegoS32 i = 0; i < m_modelSlotCount; i++) {
					joined |= m_panelPresets[i] == preset;
				}
				if (joined != (pass == 0)) {
					continue;
				}
				for (LegoS32 action = 0; action < c_coopActionCount; action++) {
					if (m_presetEvents[preset][action] == code) {
						*p_action = action;
						return preset;
					}
				}
			}
		}
		return c_coopPresetNone;
	}

	for (LegoS32 slot = 0; slot < c_coopMaxPlayers; slot++) {
		if (p_event->m_device != inputManager->FindJoystickByDeviceId(slot)) {
			continue;
		}
		// Up on the stick or D-pad joins and readies too, like the keyboard sets' go keys.
		if (code == c_padA || code == c_padStart || code == (InputDevice::c_sourceJoystickAxisButton | 3)) {
			*p_action = c_coopActionAccelerate;
		}
		else if (code == c_padB || code == (InputDevice::c_sourceJoystickAxisButton | 2)) {
			*p_action = c_coopActionBrake;
		}
		else {
			for (LegoS32 action = 0; action < c_coopActionCount; action++) {
				if (m_presetEvents[slot][action] == code) {
					*p_action = action;
					break;
				}
			}
		}
		return slot;
	}

	return c_coopPresetNone;
}

LegoBool32 CoopPickScreen::HandleKeyDown(MenuWidget* p_source, InputEventQueue::Event* p_event, undefined4, undefined4)
{
	if (m_navPending) {
		return TRUE;
	}

	if (p_source != GetRootIcon()) {
		return FALSE;
	}

	if (p_event->m_keyCode == c_keyEscape || p_event->m_keyCode == (InputDevice::c_sourceJoystickButton | 4)) {
		m_nextMenuId = 0x3f;
		m_navPending = TRUE;
		return TRUE;
	}

	LegoS32 action;
	LegoS32 preset = PresetForEvent(p_event, &action);
	if (preset == c_coopPresetNone || action < 0) {
		return FALSE;
	}
	// A held join key (Up, A, ...) must not join and then ready on its key repeat.
	if (p_event->m_isRepeat && action == c_coopActionAccelerate) {
		return TRUE;
	}

	LegoS32 panel = -1;
	for (LegoS32 i = 0; i < m_modelSlotCount; i++) {
		if (m_panelPresets[i] == preset) {
			panel = i;
		}
	}

	ActiveRecordBuffer& selected = m_context->m_saveSystem.GetActiveRecord();

	if (panel < 0) {
		if (action != c_coopActionAccelerate) {
			return FALSE;
		}
		LegoS32 freePanel = JoinPanel(preset);
		if (freePanel >= 0) {
			m_panelPresets[freePanel] = preset;
			RefreshPanel(freePanel);
		}
		return TRUE;
	}

	switch (action) {
	case c_coopActionAccelerate:
		if (!m_panelReady[panel]) {
			m_panelReady[panel] = TRUE;
			selected.SetSelectedRecord(panel, m_recordCursors[panel].GetSelectedRecord());
			SetSlotDimmed(panel, TRUE);
			PlayRandomNamedAnimation(panel);
			RefreshPanel(panel);
		}
		break;
	case c_coopActionBrake:
		if (m_panelReady[panel]) {
			m_panelReady[panel] = FALSE;
			selected.SetSelectedRecord(panel, NULL);
			SetSlotDimmed(panel, FALSE);
		}
		else {
			m_panelPresets[panel] = c_coopPresetNone;
		}
		RefreshPanel(panel);
		break;
	case c_coopActionLeft:
	case c_coopActionRight:
		if (!m_panelReady[panel]) {
			ChangeRacer(panel, action == c_coopActionRight);
		}
		break;
	default:
		return FALSE;
	}

	LegoBool32 allReady = TRUE;
	for (LegoS32 i = 0; i < m_modelSlotCount; i++) {
		allReady &= m_panelReady[i];
	}
	if (allReady) {
		m_nextMenuId = 0x41;
		m_navPending = TRUE;
	}

	return TRUE;
}

void CoopPickScreen::Navigate()
{
	LegoRacers::Context* context = m_context->m_context;

	switch (m_nextMenuId) {
	case 0x3f:
		m_context->m_menuStack.Pop();
		break;
	case 0x41: {
		CoopVersusSettings* settings = CoopVersus_GetSettings();
		m_context->m_saveSystem.GetActiveRecord().SetSelectedRecordCount(m_modelSlotCount);
		for (LegoS32 i = 0; i < c_coopMaxPlayers; i++) {
			CoopControls_SetSessionPreset(i, i < m_modelSlotCount ? m_panelPresets[i] : c_coopPresetNone);
		}
		context->m_lapCount = settings->m_lapCount;

		if (settings->m_grandPrix) {
			// LegoRacers4K: Multiplayer circuits go straight into the first race; the champion's
			// pre-circuit cutscene (CircuitSelectScreen, c_menuCircuit1 + index) only plays in
			// single player. Its Navigate would just reset the stack here, as the single race does.
			context->m_raceMode = LegoRacers::Context::c_raceModeCircuit;
			context->m_racerCount = c_gridSlotCount;
			m_context->m_menuStack.ResetSize();
		}
		else {
			// LegoRacers4K: a versus race fills the six-car grid like a circuit, each human taking
			// a CPU's place (2 players = 4 CPUs, 3 = 3, 4 = 2).
			context->m_raceMode = LegoRacers::Context::c_raceModeSingle;
			context->m_racerCount = c_gridSlotCount;
			m_context->m_menuStack.ResetSize();
		}

		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowVersus
		);
		m_navPending = TRUE;
		break;
	}
	}

	CommitRecordSelections();
}

LegoBool32 CoopPickScreen::Update(undefined4 p_elapsed)
{
	return RacerModelScreenBase::Update(p_elapsed);
}

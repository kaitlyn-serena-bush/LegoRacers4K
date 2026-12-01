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
#include "menu/portlayout.h"
#include "save/saverecordlist.h"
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
		g_acceptAllMapping[1] = 1; // [library:input] B goes back in the menus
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

// [library:input] LegoRacers4K: the blue preview frame of a panel (game units). Two players: the
// original 280 x 203 frames. Three or four: smaller frames (256 x 186) so the titles and the
// shared controls line at the bottom have clear space (Master, 2026-12-01).
static void PanelFrame(LegoS32 p_panel, LegoS32 p_count, LegoFloat* p_x, LegoFloat* p_y, LegoFloat* p_w, LegoFloat* p_h)
{
	if (p_count <= 2) {
		*p_x = static_cast<LegoFloat>((p_panel % 2) * 320 + 20);
		*p_y = 138.0f;
		*p_w = 280.0f;
		*p_h = 203.0f;
		return;
	}
	*p_w = 256.0f;
	*p_h = 186.0f;
	*p_x = static_cast<LegoFloat>((p_panel % 2) * 320) + (320.0f - *p_w) * 0.5f;
	*p_y = (p_panel / 2) ? 22.0f + *p_h + 32.0f : 22.0f;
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
		// The 3D view's rectangle is its blue frame plus the view's own margins (14, 14, 14, 15).
		LegoFloat fx, fy, fw, fh;
		PanelFrame(i, m_modelSlotCount, &fx, &fy, &fw, &fh);
		createParams.m_rect.m_left = static_cast<LegoS32>(fx) - 14;
		createParams.m_rect.m_top = static_cast<LegoS32>(fy) - 14;
		createParams.m_rect.m_right = static_cast<LegoS32>(fx + fw) + 14;
		createParams.m_rect.m_bottom = static_cast<LegoS32>(fy + fh) + 15;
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
	// [library:input] LegoRacers4K: everything in a panel (player, device, racer name, READY) and
	// the shared controls line are drawn in Draw(); the old text labels stay empty.
	for (LegoS32 line = 0; line < c_lineCount; line++) {
		SetLine(p_panel, line, "");
	}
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

namespace
{
const LegoU32 c_textWhite = 0xffffffff;
const LegoU32 c_textGrey = 0xff9aa4c0;
const LegoU32 c_actYellow = 0xffffd200;
const LegoU32 c_bandNavy = 0xd9000a33;
const LegoU32 c_badgeText = 0xff0a1440;
const LegoU32 c_emptyFill = 0xff000044; // the panel's own dark blue, hiding the model

// Cap height and cap top of a font cell (from the font strips: FONT_THS caps are rows 71-233
// of 288, FONTMENU rows 61-357 of 432).
void CapMetrics(LegoBool32 p_big, LegoFloat* p_capRatio, LegoFloat* p_topRatio)
{
	*p_capRatio = p_big ? 296.0f / 432.0f : 162.0f / 288.0f;
	*p_topRatio = p_big ? 61.0f / 432.0f : 71.0f / 288.0f;
}
} // namespace

// [library:input] Text with its capital letters p_cap units tall, the caps' top at p_capTop.
// p_align: 0 left edge at p_x, 1 centred on p_x, 2 right edge at p_x. Returns the text's width.
LegoFloat CoopPickScreen::DrawPanelText(
	const char* p_text,
	LegoBool32 p_big,
	LegoFloat p_x,
	LegoFloat p_capTop,
	LegoFloat p_cap,
	LegoS32 p_align,
	LegoU32 p_color,
	LegoBool32 p_measureOnly
)
{
	GolFont* font = NULL;
	if (m_renderer) {
		font = m_renderer->FindFontByName(p_big ? "fontmenu" : "font_ths");
		if (!font && p_big) {
			font = m_renderer->FindFontByName("font_ths");
			p_big = FALSE;
		}
	}
	if (!font || !p_text[0]) {
		return 0.0f;
	}
	LegoS32 rawWidth = 0;
	LegoS32 rawHeight = 0;
	font->MeasureString(p_text, &rawWidth, &rawHeight);
	if (rawHeight <= 0) {
		return 0.0f;
	}
	LegoFloat capRatio;
	LegoFloat topRatio;
	CapMetrics(p_big, &capRatio, &topRatio);
	LegoFloat scale = p_cap / (static_cast<LegoFloat>(rawHeight) * capRatio);
	LegoFloat width = static_cast<LegoFloat>(rawWidth) * scale;
	if (p_measureOnly) {
		return width;
	}
	LegoFloat x = p_align == 1 ? p_x - width * 0.5f : (p_align == 2 ? p_x - width : p_x);
	LegoFloat y = p_capTop - static_cast<LegoFloat>(rawHeight) * scale * topRatio;
	font->SetColor(p_color);
	m_renderer->DrawCString(
		p_text,
		font,
		static_cast<LegoS32>(x + 0.5f),
		static_cast<LegoS32>(y + 0.5f),
		scale,
		scale,
		NULL,
		0
	);
	return width;
}

LegoBool32 CoopPickScreen::Draw(Rect* p_arg1, Rect* p_arg2)
{
	LegoBool32 result = RacerModelScreenBase::Draw(p_arg1, p_arg2);

	// [library:input] LegoRacers4K (design review 2026-11-30): each panel shows who is in it, the
	// racer and whether they are ready; the controls are listed once, in the footer.
	for (LegoS32 panel = 0; panel < m_modelSlotCount && panel < c_panelCount; panel++) {
		// The 3D view's blue frame.
		LegoFloat fx, fy, fw, fh;
		PanelFrame(panel, m_modelSlotCount, &fx, &fy, &fw, &fh);
		LegoS32 preset = m_panelPresets[panel];

		// Title row: PLAYER n, then the device in grey; READY badge on the right.
		char title[24];
		SDL_snprintf(title, sizeof(title), "PLAYER %d", panel + 1);
		const LegoFloat c_titleCap = 13.0f;
		LegoFloat titleTop = fy - 4.0f - c_titleCap;
		LegoFloat titleWidth =
			DrawPanelText(title, FALSE, fx, titleTop, c_titleCap, 0, preset == c_coopPresetNone ? c_textGrey : c_textWhite, FALSE);
		// The device label makes room for the READY badge once the player is ready.
		if (preset != c_coopPresetNone && !m_panelReady[panel]) {
			char device[24];
			if (preset < c_coopPresetKeyboard1) {
				SDL_snprintf(device, sizeof(device), "GAMEPAD %d", preset + 1);
			}
			else {
				SDL_snprintf(device, sizeof(device), "KEYS %d", preset - c_coopPresetKeyboard1 + 1);
			}
			DrawPanelText(device, FALSE, fx + titleWidth + 8.0f, fy - 4.0f - 10.0f, 10.0f, 0, c_textGrey, FALSE);
		}
		if (preset != c_coopPresetNone && m_panelReady[panel]) {
			LegoFloat textWidth = DrawPanelText("READY", FALSE, 0.0f, 0.0f, 10.0f, 0, c_badgeText, TRUE);
			LegoFloat right = fx + fw;
			LegoFloat bottom = fy - 3.0f;
			LegoFloat left = right - textWidth - 12.0f;
			MiniwinStill_FillRounded(left, bottom - 15.0f, right, bottom, 3.0f, c_actYellow);
			DrawPanelText("READY", FALSE, (left + right) * 0.5f, bottom - 15.0f + 2.5f, 10.0f, 1, c_badgeText, FALSE);
		}

		if (preset == c_coopPresetNone) {
			// Empty slot: no racer, just how to join.
			MiniwinStill_Fill(fx + 2.0f, fy + 2.0f, fx + fw - 2.0f, fy + fh - 2.0f, c_emptyFill);
			const LegoFloat c_cap = 13.0f;
			LegoFloat cy = fy + fh * 0.5f;
			LegoFloat pressW = DrawPanelText("PRESS", FALSE, 0.0f, 0.0f, c_cap, 0, c_textWhite, TRUE);
			LegoFloat joinW = DrawPanelText("TO JOIN", FALSE, 0.0f, 0.0f, c_cap, 0, c_textWhite, TRUE);
			LegoFloat total = pressW + 6.0f + 9.0f + 6.0f + joinW;
			LegoFloat x = fx + fw * 0.5f - total * 0.5f;
			DrawPanelText("PRESS", FALSE, x, cy - c_cap * 0.5f, c_cap, 0, c_textWhite, FALSE);
			x += pressW + 6.0f;
			FillArrow(x + 4.5f, cy, 9.0f, c_hintArrowUp, c_textWhite);
			x += 9.0f + 6.0f;
			DrawPanelText("TO JOIN", FALSE, x, cy - c_cap * 0.5f, c_cap, 0, c_textWhite, FALSE);
			continue;
		}

		// Name band along the bottom of the frame.
		LegoFloat bandTop = fy + fh - 34.0f;
		LegoFloat bandBottom = fy + fh - 2.0f;
		MiniwinStill_Fill(fx + 2.0f, bandTop, fx + fw - 2.0f, bandBottom, c_bandNavy);
		SaveRecordList::Record* record = m_recordCursors[panel].GetSelectedRecord();
		if (record) {
			undefined2 nameChars[32];
			::memset(nameChars, 0, sizeof(nameChars));
			GolString nameString;
			nameString.CopyFromBufSelection(nameChars, 32); // the string writes into nameChars
			record->GetName(&nameString);
			LegoChar name[64];
			::memset(name, 0, sizeof(name));
			nameString.CopyToString(name);
			LegoFloat cap = 18.0f;
			LegoFloat width = DrawPanelText(name, TRUE, 0.0f, 0.0f, cap, 0, c_textWhite, TRUE);
			if (width > fw - 64.0f && width > 0.0f) {
				cap *= (fw - 64.0f) / width;
			}
			DrawPanelText(name, TRUE, fx + fw * 0.5f, (bandTop + bandBottom) * 0.5f - cap * 0.5f, cap, 1, c_textWhite, FALSE);
		}
		if (!m_panelReady[panel]) {
			LegoFloat cy = (bandTop + bandBottom) * 0.5f;
			FillArrow(fx + 17.0f, cy, 14.0f, c_hintArrowLeft, c_actYellow);
			FillArrow(fx + fw - 17.0f, cy, 14.0f, c_hintArrowRight, c_actYellow);
		}
	}

	// Shared footer: BACK (ESC) in the usual bottom-left corner (same font and spot as every other
	// menu), the controls in the bottom-right corner on the same line.
	LegoFloat footBottom = 480.0f - static_cast<LegoFloat>(PortLayout::c_backMargin);
	DrawPanelText("BACK (ESC)", TRUE, static_cast<LegoFloat>(PortLayout::ScreenLeft() + PortLayout::c_backMargin),
		footBottom - 14.0f, 14.0f, 0, 0xffd0d0d0, FALSE);
	const LegoFloat c_footCap = 11.0f;
	LegoFloat footTop = footBottom - c_footCap;
	struct Legend {
		LegoS32 m_arrows[2];
		const char* m_text;
	};
	const Legend c_legend[] = {
		{{c_hintArrowLeft, c_hintArrowRight}, "CHANGE RACER"},
		{{c_hintArrowUp, c_hintArrowNone}, "READY"},
		{{c_hintArrowDown, c_hintArrowNone}, "LEAVE"},
	};
	LegoFloat total = 0.0f;
	for (LegoU32 i = 0; i < sizeOfArray(c_legend); i++) {
		total += (i ? 24.0f : 0.0f) + DrawPanelText(c_legend[i].m_text, FALSE, 0.0f, 0.0f, c_footCap, 0, c_textGrey, TRUE);
		total += (c_legend[i].m_arrows[1] != c_hintArrowNone ? 2.0f * 9.0f + 3.0f : 9.0f) + 5.0f;
	}
	LegoFloat x = static_cast<LegoFloat>(640 + MiniwinGetWideExtra() - PortLayout::c_backMargin) - total;
	LegoFloat cy = footTop + c_footCap * 0.5f;
	for (LegoU32 i = 0; i < sizeOfArray(c_legend); i++) {
		if (i) {
			x += 24.0f;
		}
		for (LegoS32 a = 0; a < 2 && c_legend[i].m_arrows[a] != c_hintArrowNone; a++) {
			if (a) {
				x += 3.0f;
			}
			FillArrow(x + 4.5f, cy, 9.0f, c_legend[i].m_arrows[a], c_textWhite);
			x += 9.0f;
		}
		x += 5.0f;
		x += DrawPanelText(c_legend[i].m_text, FALSE, x, footTop, c_footCap, 0, c_textGrey, FALSE);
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

// [library:input] LegoRacers4K: is p_record the racer of another joined player?
LegoBool32 CoopPickScreen::IsRacerTaken(LegoS32 p_panel, SaveRecordList::Record* p_record)
{
	for (LegoS32 j = 0; j < m_modelSlotCount; j++) {
		if (j != p_panel && m_panelPresets[j] != c_coopPresetNone && m_recordCursors[j].GetSelectedRecord() == p_record) {
			return TRUE;
		}
	}
	return FALSE;
}

// [library:input] LegoRacers4K: moves p_panel's racer one step (p_step +1 / -1), or not at all
// (0), skipping racers other players have (no two players on one racer, Master 2026-12-01), and
// rebuilds only that panel's preview, so the other players' animations keep playing. Only when
// the menu's face texture slots run out are all previews rebuilt.
void CoopPickScreen::MoveRacer(LegoS32 p_panel, LegoS32 p_step)
{
	SaveRecordList::Record* start = m_recordCursors[p_panel].GetSelectedRecord();
	if (p_step) {
		if (p_step > 0) {
			m_recordCursors[p_panel].SelectNext();
		}
		else {
			m_recordCursors[p_panel].SelectPrevious();
		}
	}
	for (LegoS32 guard = 0; guard < 64 && IsRacerTaken(p_panel, m_recordCursors[p_panel].GetSelectedRecord()); guard++) {
		if (p_step < 0) {
			m_recordCursors[p_panel].SelectPrevious();
		}
		else {
			m_recordCursors[p_panel].SelectNext();
		}
		if (m_recordCursors[p_panel].GetSelectedRecord() == start) {
			break; // every other racer is taken
		}
	}
	if (m_recordCursors[p_panel].GetSelectedRecord() == start) {
		return;
	}

	LegoBool32 rebuildAll = !m_context->m_modelBuilder.HasRoomForFaces();
	if (rebuildAll) {
		m_context->m_modelBuilder.RefreshMenuResources();
	}
	SwapSlotModel(p_panel);
	if (rebuildAll) {
		// Refreshing the menu resources invalidated the other panels' models.
		for (LegoS32 j = 0; j < m_modelSlotCount; j++) {
			if (j != p_panel) {
				SwapSlotModel(j);
			}
		}
	}
	if (SDL_getenv("RACERS_LOG")) {
		SDL_Log("Versus pick: player %d racer %p%s", p_panel + 1, (void*) m_recordCursors[p_panel].GetSelectedRecord(),
			rebuildAll ? " (all previews rebuilt)" : "");
	}
	RefreshPanel(p_panel);
}

void CoopPickScreen::ChangeRacer(LegoS32 p_panel, LegoBool32 p_next)
{
	MoveRacer(p_panel, p_next ? 1 : -1);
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
			MoveRacer(freePanel, 0); // [library:input] off a racer someone else already has
			RefreshPanel(freePanel);
		}
		return TRUE;
	}

	switch (action) {
	case c_coopActionAccelerate:
		if (!m_panelReady[panel]) {
			m_panelReady[panel] = TRUE;
			selected.SetSelectedRecord(panel, m_recordCursors[panel].GetSelectedRecord());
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

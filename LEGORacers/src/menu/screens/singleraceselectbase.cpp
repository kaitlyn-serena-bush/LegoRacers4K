#include "menu/screens/singleraceselectbase.h"

#include "app/coopcontrols.h"
#include "core/gol.h"
#include "golanimatedentity.h"
#include "golhashtable.h"
#include "input/inputdevice.h"
#include "menu/menugamecontext.h"
#include "menu/menuinputdispatcher.h"
#include "menu/menuscreencreateparams.h"
#include "menu/widgets/visualstatecolor.h"
#include "save/savesystem.h"
#include "world/golworlddatabase.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <miniwin/miniwinapp.h>

DECOMP_SIZE_ASSERT(SingleRaceSelectBase, 0x1908)

// GLOBAL: LEGORACERS 0x004c2278
static VisualStateColor g_singleRaceVisualStates[] = {
	{{0xffadadad}},
	{{0xff00dfff}},
	{{0xffb4dce6}},
	{{0xffdf3d25}},
	{{0x1f1fdaff}},
};

// GLOBAL: LEGORACERS 0x004c228c
static LegoU8 g_singleRaceVisualStateMap[] = {
	1, 0, 3, 2, 1, 0, 3, 2, 0, 1, 2, 3, 2, 0, 3, 1, 2, 0, 3, 1, 3, 1, 2, 0, 4,
};

// FUNCTION: LEGORACERS 0x00488750
SingleRaceSelectBase::SingleRaceSelectBase()
{
	MenuGameScreen::Reset();
	m_circuitEntry = 0;
	m_driverModel = 0;
	m_driverName[0] = '\0';
}

// FUNCTION: LEGORACERS 0x00488840
SingleRaceSelectBase::~SingleRaceSelectBase()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x004888f0
LegoBool32 SingleRaceSelectBase::Destroy()
{
	MenuGameContext* context = m_context;

	if (!m_initialized) {
		return TRUE;
	}

	m_driverEntity.ResetModelState();
	if (m_driverModel) {
		m_golExport->DestroyModel(m_driverModel);
		m_driverModel = NULL;
	}

	// [library:config] Pictures still waiting to be read back would be taken from the next screen.
	if (m_gridCache) {
		for (LegoS32 i = 0; i < c_gridMax; i++) {
			if (m_gridCache->m_ids[i] && !MiniwinStill_Ready(m_gridCache->m_ids[i])) {
				MiniwinStill_Release(m_gridCache->m_ids[i]);
				m_gridCache->m_ids[i] = 0;
			}
		}
		m_gridCache = NULL;
	}
	m_gridActive = FALSE;
	m_capIndex = -1;
	if (m_capCursorHidden && m_cursor) {
		m_cursor->SetCursorEnabled(TRUE);
	}
	m_capCursorHidden = FALSE;

	ClearCosmeticTable();
	m_driverName[0] = '\0';
	m_circuitEntry = NULL;

	LegoBool32 result = MenuSceneScreen::Destroy();
	context->m_carBuildModel.AcquireBuffers();

	return result;
}

// FUNCTION: LEGORACERS 0x00488970
void SingleRaceSelectBase::CreateWidgets()
{
	LegoS32 optionCount = 3 + ((m_menuId != 0x1d) ? 4 : 0);

	CreateFrame(&m_borderFrame, 0x47, 0x47);

	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA\\SINGRACE");
	}

	CreateRegion(&m_sceneWidget, 6);
	m_sceneWidget.m_frame->SetFlags(CutsceneDefinition::Frame::c_flagLoop);

	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA");
	}

	CreateTriangle(&m_sceneOverlay, 0x5e);

	Rect rect;
	rect.m_top = 0;
	rect.m_left = 0;
	rect.m_right = m_sceneWidget.GetRect()->m_right - m_sceneWidget.GetRect()->m_left;
	rect.m_bottom = m_sceneWidget.GetRect()->m_bottom - m_sceneWidget.GetRect()->m_top;
	m_sceneOverlay.SetRect(&rect);
	m_sceneOverlay.SetAlphaOverride(200);
	m_sceneOverlay.ClearFlags(2);

	CreateCarousel(&m_trackCarousel, 0x3e, 0x3b);
	CreateSelector(&m_trackSelector, &m_trackCarousel, 0x95, 0x4d);

	for (LegoS32 i = 0; i < optionCount; i++) {
		CreateImage(&m_trackIcons[i], static_cast<undefined2>(i + 0x61), 0x9d);
		m_trackCarousel.AddItem(&m_trackIcons[i]);
	}

	m_trackCarousel.SetSelection(0);
}

// FUNCTION: LEGORACERS 0x00488ac0
LegoBool32 SingleRaceSelectBase::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	m_circuitEntry = NULL;

	p_context->m_carBuildModel.ReleaseBuffers();
	LegoBool32 result = MenuSceneScreen::Initialize(p_context, p_createParams);
	if (!result) {
		return result;
	}

	m_cursor->SetCursorEnabled(TRUE);

	if (!p_context->m_modelBuilder.HasMenuResources()) {
		LoadPartResources(m_context, 0);
	}

	LoadCosmeticTable();
	m_sceneWidget.m_skippable = FALSE;
	return TRUE;
}

// FUNCTION: LEGORACERS 0x00488b40
void SingleRaceSelectBase::SetPreviewDriver(const LegoChar* p_name)
{
	GolAnimatedEntity* modelEntity = NULL;
	LegoU32 i = 0;
	CutsceneDefinition::Frame* frame = m_sceneWidget.m_frame;

	while (!modelEntity) {
		if (i >= m_sceneWidget.m_definition.GetWorldDatabaseCount()) {
			break;
		}

		GolWorldDatabase* worldDatabase = m_sceneWidget.m_definition.GetWorldDatabase(i);
		if (!modelEntity && worldDatabase->GetAnimatedEntityEntries()) {
			modelEntity = worldDatabase->GetAnimatedEntityByName("guy1");
		}

		i++;
	}

	LegoChar* name = m_driverName;
	if (::strncmp(name, p_name, sizeof(m_driverName)) != 0) {
		::strncpy(name, p_name, sizeof(m_driverName));

		if (m_driverEntity.HasModel()) {
			m_driverEntity.ResetModelState();
			m_context->m_modelBuilder.RefreshMenuResources();
		}

		if (m_driverModel) {
			m_golExport->DestroyModel(m_driverModel);
			m_driverModel = NULL;
		}

		DriverCosmetics cosmetics;
		m_context->m_cosmeticTable.CopyCosmetics(name, &cosmetics);
		m_driverModel = m_context->m_modelBuilder.BuildDriverModel(&cosmetics, NULL, 0);
		m_driverEntity.SetModel(
			m_driverModel,
			modelEntity->GetSceneNode(0),
			modelEntity->GetModelPart(),
			modelEntity->GetModelDistance(0)
		);
	}

	if (m_driverEntity.HasModel()) {
		for (LegoU32 i = 0; i < frame->GetModelEventCount(); i++) {
			CutsceneDefinition::Frame::ModelEvent* model = frame->GetModel(i);
			if (model->GetEntity() == modelEntity) {
				model->SetEntity(&m_driverEntity);
			}
		}
	}
}

// FUNCTION: LEGORACERS 0x00488cb0
void SingleRaceSelectBase::ApplyThemeColor(LegoS32 p_index)
{
	m_themeIndex = p_index; // [library:input]
	m_borderFrame.SetBorderColors(&g_singleRaceVisualStates[g_singleRaceVisualStateMap[p_index]]);
}

// [library:config] The Single Player / Multiplayer mode picker (see the header). Created by the
// circuit and race screens.
static void SetAscii(GolString* p_string, undefined2* p_buffer, const char* p_text)
{
	LegoS32 length = 0;
	for (; p_text[length]; length++) {
		p_buffer[length] = static_cast<LegoU8>(p_text[length]);
	}
	p_buffer[length] = 0;
	p_string->CopyFromBufSelection(p_buffer, static_cast<undefined2>(length + 1));
}

static void MoveWidget(MenuWidget* p_widget, LegoS32 p_left, LegoS32 p_top)
{
	Rect rect = *p_widget->GetRect();
	rect.m_right += p_left - rect.m_left;
	rect.m_bottom += p_top - rect.m_top;
	rect.m_left = p_left;
	rect.m_top = p_top;
	p_widget->SetRect(&rect);
}

void SingleRaceSelectBase::CreateModeSelector()
{
	CreateCarousel(&m_modeCarousel, 0x3e, 0x3b);
	CreateSelector(&m_modeSelector, &m_modeCarousel, 0x95, 0x4d);
	static const undefined2 c_titles[3] = {0x0d, 0x0e, 0x0f};
	for (LegoS32 i = 0; i < 3; i++) {
		CreateTextLabel(&m_modeLabels[i], 0x3a, 0x3a, c_titles[i]);
	}

	// Multiplayer: number of players (2-4) and laps (1-5), shown only in the Versus flow.
	static const char* const c_counts[c_versusTextCount] =
		{"2 PLAYERS", "3 PLAYERS", "4 PLAYERS", "1 LAP", "2 LAPS", "3 LAPS", "4 LAPS", "5 LAPS"};
	CreateCarousel(&m_playersCarousel, 0x3e, 0x3b);
	CreateSelector(&m_playersSelector, &m_playersCarousel, 0x95, 0x4d);
	CreateCarousel(&m_lapsCarousel, 0x3e, 0x3b);
	CreateSelector(&m_lapsSelector, &m_lapsCarousel, 0x95, 0x4d);
	for (LegoS32 i = 0; i < c_versusTextCount; i++) {
		MenuTextLabel* label = i < 3 ? &m_playersLabels[i] : &m_lapsLabels[i - 3];
		CreateTextLabel(label, 0x3a, 0x37, 0x0d);
		SetAscii(&m_versusStrings[i], m_versusBuffers[i], c_counts[i]);
		label->SetString(&m_versusStrings[i], TRUE);
		(i < 3 ? &m_playersCarousel : &m_lapsCarousel)->AddItem(label);
	}
	m_playersSelector.ClearFlags(2);
	m_lapsSelector.ClearFlags(2);

	// [library:input] The preview's lit edge (see UpdateFocusLook), beside the frame.
	for (LegoS32 i = 0; i < 4; i++) {
		if (CreateTriangle(&m_previewEdges[i], 0x5e)) {
			m_previewEdges[i].SetParent(m_borderFrame.GetParent());
			m_previewEdges[i].SetAlphaOverride(0);
			m_previewEdges[i].ClearFlags(2);
		}
	}
	CreateGridWidgets(); // [library:config]
}

// A compact picker: small arrows either side of a fixed-width value.
static const LegoS32 c_smallValueWidth = 156;
static void LayoutSmallSelector(
	MenuSelector* p_selector,
	MenuCarouselNavigator* p_carousel,
	LegoS32 p_center,
	LegoS32 p_top,
	LegoS32 p_valueWidth = c_smallValueWidth
)
{
	const LegoS32 arrowSize = 32;
	const LegoS32 valueWidth = p_valueWidth;
	LegoS32 width = valueWidth + 2 * arrowSize;
	LegoS32 carouselHeight = p_carousel->GetRect()->m_bottom - p_carousel->GetRect()->m_top;
	LegoS32 height = carouselHeight > arrowSize ? carouselHeight : arrowSize;
	Rect rect;
	rect.m_left = p_center - (width >> 1);
	rect.m_right = rect.m_left + width;
	rect.m_top = p_top - ((height - arrowSize) >> 1); // p_top is the arrows' top
	rect.m_bottom = rect.m_top + height;
	p_selector->SetRect(&rect);
	Rect arrow;
	arrow.m_left = 0;
	arrow.m_top = (height - arrowSize) >> 1;
	arrow.m_right = arrowSize;
	arrow.m_bottom = arrow.m_top + arrowSize;
	p_selector->GetPrevButton().SetRect(&arrow);
	arrow.m_left = width - arrowSize;
	arrow.m_right = width;
	p_selector->GetNextButton().SetRect(&arrow);
	Rect value;
	value.m_left = arrowSize;
	value.m_right = arrowSize + valueWidth;
	// The value's text sits low in its box: a taller box, raised, lines it up with the arrows.
	value.m_top = arrow.m_top - 20;
	value.m_bottom = arrow.m_bottom + 4;
	p_carousel->SetRect(&value);
	// [library:config] The items were laid out for the carousel's created width (one page each):
	// lay them out again for the new width, or the snap and scroll positions miss the items.
	for (MenuWidget* item = p_carousel->GetFirstChild(); item; item = item->GetNextSibling()) {
		p_carousel->LayoutItem(item);
	}
	p_carousel->SnapToSelection();
	p_selector->SetAcceptUnfocusedInput(1);
	p_selector->Enable(5);
	p_selector->SetFlags(2);
}

static GolString s_versusTitles[2];
static const LegoS32 c_maxModeTitleWidth = 460;
static undefined2 s_versusTitleBuffers[2][32];

void SingleRaceSelectBase::LayoutModeSelector(MenuWidget* p_title, LegoS32 p_mode)
{
	SetAscii(&s_versusTitles[0], s_versusTitleBuffers[0], "MULTIPLAYER SINGLE");
	SetAscii(&s_versusTitles[1], s_versusTitleBuffers[1], "MULTIPLAYER CIRCUIT");
	m_modeVersus = (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowVersus) != 0;
	m_modeSelectorActive = TRUE;
	m_modeTitle = p_title; // [library:input]
	LegoS32 modeCount = 3;

	if (m_modeVersus) {
		// Multiplayer: MULTIPLAYER SINGLE <-> MULTIPLAYER CIRCUIT (menus 6 and 5); the
		// circuit screen runs every race of the circuit.
		GolString* s_titles = s_versusTitles;
		modeCount = 2;
		p_mode = p_mode == 0 ? 1 : 0;
		for (LegoS32 i = 0; i < 2; i++) {
			m_modeLabels[i].SetString(&s_titles[i], 0);
		}
		// The third label is not in the carousel, so it would draw on its own over the title.
		m_modeLabels[2].ClearFlags(2);
		MenuTextLabel* title = static_cast<MenuTextLabel*>(p_title);
		title->SetString(&s_titles[p_mode], TRUE);
		// The multiplayer titles are long: they are drawn smaller, to fit between the arrows.
		Rect titleRect = *title->GetRect();
		LegoS32 titleWidth = titleRect.m_right - titleRect.m_left;
		LegoS32 titleHeight = titleRect.m_bottom - titleRect.m_top;
		if (titleWidth > c_maxModeTitleWidth) {
			LegoFloat scale = static_cast<LegoFloat>(c_maxModeTitleWidth) / static_cast<LegoFloat>(titleWidth);
			title->SetTextScale(scale);
			LegoS32 height = static_cast<LegoS32>(static_cast<LegoFloat>(titleHeight) * scale);
			titleRect.m_top += (titleHeight - height) >> 1;
			titleRect.m_bottom = titleRect.m_top + height;
			titleWidth = c_maxModeTitleWidth;
		}
		titleRect.m_left = 320 - (titleWidth >> 1);
		titleRect.m_right = titleRect.m_left + titleWidth;
		title->SetRect(&titleRect);

		CoopVersusSettings* settings = CoopVersus_GetSettings();
		settings->m_grandPrix = p_mode == 1;
		if (settings->m_playerCount < 2 || settings->m_playerCount > 4) {
			settings->m_playerCount = 2;
		}
		if (settings->m_lapCount < 1 || settings->m_lapCount > 5) {
			settings->m_lapCount = 3;
		}
		m_playersCarousel.SetSelection(settings->m_playerCount - 2);
		m_lapsCarousel.SetSelection(settings->m_lapCount - 1);
		// Centred under the preview: players, then laps below.
		// On a 4:3 screen both move right, clear of BACK (ESC) in the corner.
		LegoS32 row = m_borderFrame.GetRect()->m_bottom - 8;
		const LegoS32 pickerHalfWidth = (c_smallValueWidth + 2 * 32) >> 1;
		LegoS32 backRight = 252 - MiniwinGetWideExtra();
		LegoS32 center = backRight + 8 + pickerHalfWidth > 320 ? backRight + 8 + pickerHalfWidth : 320;
		LayoutSmallSelector(&m_playersSelector, &m_playersCarousel, center, row);
		LayoutSmallSelector(&m_lapsSelector, &m_lapsCarousel, center, row + 34);
	}
	else {
		// English: the third mode is TIME TRIAL.
		const undefined2* language =
			m_menuTextStrings->GetStringBuffer(static_cast<LegoU16>(0x9d + m_context->m_saveSystem.GetLanguageIndex()));
		static const char c_english[] = "ENGLISH";
		LegoBool32 english = language != NULL;
		for (LegoS32 i = 0; english && c_english[i]; i++) {
			LegoU16 c = language[i];
			if (c >= 'a' && c <= 'z') {
				c -= 'a' - 'A';
			}
			english = c == static_cast<LegoU8>(c_english[i]);
		}
		if (english) {
			static GolString s_title;
			static undefined2 s_titleBuffer[16];
			SetAscii(&s_title, s_titleBuffer, "TIME TRIAL");
			m_modeLabels[2].SetString(&s_title, 0);
		}
	}

	m_modeCarousel.RemoveAllItems();
	for (LegoS32 i = 0; i < modeCount; i++) {
		m_modeCarousel.AddItem(&m_modeLabels[i]);
	}
	m_modeCarousel.SetSelection(p_mode);
	m_modeCurrent = p_mode;
	// Clicks need this (hovering an arrow does not select the picker). Keyboard left/right still
	// reach the race pickers first: they were created earlier.
	m_modeSelector.SetAcceptUnfocusedInput(1);
	m_modeSelector.Enable(5);

	// An arrow either side of the title; the title itself names the mode (the picker's own
	// carousel only holds the selection and is not shown).
	m_modeCarousel.ClearFlags(2);
	// The arrows stay in one place on every mode screen (single player and multiplayer): they
	// sit outside the widest of all the mode titles, centred on the screen.
	LegoS32 widest = 0;
	{
		MenuTextLabel* probe = &m_modeLabels[2];
		GolString saved;
		saved.CopyFromGolString(probe->GetString());
		GolString* titles[5] =
			{m_modeLabels[0].GetString(), m_modeLabels[1].GetString(), &saved, &s_versusTitles[0], &s_versusTitles[1]};
		for (LegoS32 i = 0; i < 5; i++) {
			GolString copy;
			copy.CopyFromGolString(titles[i]);
			probe->SetString(&copy, TRUE);
			LegoS32 width = probe->GetRect()->m_right - probe->GetRect()->m_left;
			if (width > c_maxModeTitleWidth) {
				width = c_maxModeTitleWidth;
			}
			if (width > widest) {
				widest = width;
			}
		}
		probe->SetString(&saved, TRUE);
	}
	// Every language: a title wider than the arrows allow is drawn smaller, as the multiplayer
	// titles are, so it never runs into the arrows.
	if (!m_modeVersus) {
		Rect titleRect = *p_title->GetRect();
		LegoS32 titleWidth = titleRect.m_right - titleRect.m_left;
		LegoS32 titleHeight = titleRect.m_bottom - titleRect.m_top;
		if (titleWidth > c_maxModeTitleWidth) {
			LegoFloat scale = static_cast<LegoFloat>(c_maxModeTitleWidth) / static_cast<LegoFloat>(titleWidth);
			p_title->SetTextScale(scale);
			LegoS32 height = static_cast<LegoS32>(static_cast<LegoFloat>(titleHeight) * scale);
			titleRect.m_top += (titleHeight - height) >> 1;
			titleRect.m_bottom = titleRect.m_top + height;
			titleRect.m_left = 320 - (c_maxModeTitleWidth >> 1);
			titleRect.m_right = titleRect.m_left + c_maxModeTitleWidth;
			p_title->SetRect(&titleRect);
		}
	}
	const Rect* title = p_title->GetRect();
	const LegoS32 arrowSize = 40;
	const LegoS32 gap = 16;
	LegoS32 titleHeight = title->m_bottom - title->m_top;
	LegoS32 left = 320 - (widest >> 1) - gap - arrowSize;
	LegoS32 width = 2 * (320 - left);
	Rect rect;
	rect.m_left = left;
	rect.m_right = left + width;
	rect.m_top = title->m_top + (titleHeight >> 1) - (arrowSize >> 1);
	rect.m_bottom = rect.m_top + arrowSize;
	m_modeSelector.SetRect(&rect);
	Rect arrow;
	arrow.m_left = 0;
	arrow.m_top = 0;
	arrow.m_right = arrowSize;
	arrow.m_bottom = arrowSize;
	m_modeSelector.GetPrevButton().SetRect(&arrow);
	arrow.m_left = width - arrowSize;
	arrow.m_right = width;
	m_modeSelector.GetNextButton().SetRect(&arrow);
}

LegoBool32 SingleRaceSelectBase::HandleModeChanged(MenuWidget* p_source)
{
	if (p_source == &m_playersSelector || p_source == &m_lapsSelector) {
		CoopVersusSettings* settings = CoopVersus_GetSettings();
		settings->m_playerCount = m_playersCarousel.GetSelectedIndex() + 2;
		settings->m_lapCount = static_cast<LegoU8>(m_lapsCarousel.GetSelectedIndex() + 1);
		m_context->m_saveSystem.GetGameState().SetLapCount(settings->m_lapCount);
		m_context->m_context->m_lapCount = settings->m_lapCount;
		return TRUE;
	}
	if (p_source != &m_modeSelector) {
		return FALSE;
	}
	static const LegoU16 c_menus[3] = {5, 6, 0x1d};
	static const LegoU16 c_versusMenus[2] = {6, 5};
	LegoU32 index = m_modeCarousel.GetSelectedIndex();
	LegoU32 count = m_modeVersus ? 2 : 3;
	if (index < count && static_cast<LegoS32>(index) != m_modeCurrent) {
		LegoU16 menu = m_modeVersus ? c_versusMenus[index] : c_menus[index];
		if (m_modeVersus) {
			CoopVersus_GetSettings()->m_grandPrix = menu == 5;
		}
		m_modeSwitchMenuId = menu;
		m_nextMenuId = menu;
		// The picker's own (hidden) carousel never finishes animating, so do not wait on it.
		m_clickedWidget = NULL;
		m_navPending = TRUE;
	}
	return TRUE;
}

LegoBool32 SingleRaceSelectBase::NavigateModeSwitch()
{
	if (!m_modeSwitchMenuId) {
		return FALSE;
	}
	LegoU16 menu = m_modeSwitchMenuId;
	m_modeSwitchMenuId = 0;
	m_context->m_menuStack.Pop();
	m_context->m_menuStack.Push(menu);
	return TRUE;
}

// [library:input] LegoRacers4K: the race screens have no OK button. Enter, keypad Enter or gamepad A
// starts from any focus, and so does a click on the preview. Like the menu buttons, it acts on the
// release, so the release does not reach the next screen.
LegoBool32 SingleRaceSelectBase::HandleKeyDown(
	MenuWidget* p_root,
	InputEventQueue::Event* p_event,
	undefined4 p_x,
	undefined4 p_y
)
{
	MenuTextButton* start = m_previewStartButton;
	LegoU32 navKey = p_event->m_keyCode;
	if (!m_navPending && m_modeSelectorActive && (navKey & InputDevice::c_sourceMask) != InputDevice::c_sourceMouse) {
		LegoBool32 up = navKey == MenuInputDispatcher::c_keyboardUp ||
						navKey == MenuInputDispatcher::c_joystickButton6 ||
						navKey == MenuInputDispatcher::c_joystickAxisButton3;
		LegoBool32 down = navKey == MenuInputDispatcher::c_keyboardDown ||
						  navKey == MenuInputDispatcher::c_joystickButton8 ||
						  navKey == MenuInputDispatcher::c_joystickAxisButton2;
		LegoBool32 gridFocused =
			m_gridActive && start && (start->GetStateFlags() & MenuIcon::c_flagSelected); // [library:config]
		if (up || down) {
			if (gridFocused) {
				if (!p_event->m_isRepeat) {
					MoveGridFocus(0, down ? 1 : -1);
				}
				return TRUE;
			}
			StepFocus(down ? 1 : -1);
			return TRUE;
		}

		// Left/right go to the focused row (title, players, laps); on the preview or with
		// nothing focused they fall through to the race/circuit picker.
		MenuIcon* row = GetFocusedRow();
		LegoBool32 sideways =
			m_modeSelector.TranslateNavigationEvent(navKey) != (InputDevice::c_sourceJoystickButton | 0x1);
		if (row && sideways) {
			static_cast<MenuSelector*>(row)->OnKeyDown(p_event, 0, 0);
			return TRUE;
		}
		// [library:config] The grid: left/right move the light (and give the grid the focus).
		if (m_gridActive && sideways &&
			!(m_focusBackButton && (m_focusBackButton->GetStateFlags() & MenuIcon::c_flagSelected))) {
			if (!p_event->m_isRepeat) {
				LegoBool32 right =
					m_modeSelector.TranslateNavigationEvent(navKey) == (InputDevice::c_sourceJoystickButton | 0xa);
				MoveGridFocus(gridFocused ? (right ? 1 : -1) : 0, 0);
			}
			return TRUE;
		}
		// On the preview they step the race/circuit and the preview keeps the focus (and its
		// highlight).
		if (sideways && m_previewArrows && start && (start->GetStateFlags() & MenuIcon::c_flagSelected)) {
			m_previewArrows->OnKeyDown(p_event, 0, 0);
			if (!(start->GetStateFlags() & MenuIcon::c_flagSelected)) {
				start->Select(4);
			}
			return TRUE;
		}
	}
	if (!m_navPending && start && !p_event->m_isRepeat && (start->GetStateFlags() & MenuIcon::c_flagEnabled)) {
		LegoU32 key = p_event->m_keyCode;
		LegoBool32 go = key == (InputDevice::c_sourceKeyboard | 0x1c) ||
						key == (InputDevice::c_sourceKeyboard | 0x9c) ||
						key == (InputDevice::c_sourceJoystickButton | 0);
		if (go && m_focusBackButton && (m_focusBackButton->GetStateFlags() & MenuIcon::c_flagSelected)) {
			go = FALSE; // BACK is focused: Enter / A press it
		}
		else if (go && GetFocusedRow() == &m_modeSelector) {
			return TRUE; // the title does nothing
		}
		if (key == InputDevice::c_sourceMouse && m_gridActive) {
			// [library:config] A click on a cell picks it.
			LegoS32 cell = GridCellAt(static_cast<LegoS32>(p_x), static_cast<LegoS32>(p_y));
			go = cell >= 0;
			if (go) {
				m_gridSelected = cell;
			}
		}
		else if (key == InputDevice::c_sourceMouse) {
			const Rect* frame = m_borderFrame.GetGlobalRect();
			LegoS32 x = static_cast<LegoS32>(p_x);
			LegoS32 y = static_cast<LegoS32>(p_y);
			go = x >= frame->m_left && x < frame->m_right && y >= frame->m_top && y < frame->m_bottom;
		}
		if (go) {
			m_previewStartKey = key;
			return TRUE;
		}
	}
	return MenuSceneScreen::HandleKeyDown(p_root, p_event, p_x, p_y);
}

LegoBool32 SingleRaceSelectBase::HandleKeyUp(
	MenuWidget* p_root,
	InputEventQueue::Event* p_event,
	undefined4 p_x,
	undefined4 p_y
)
{
	if (m_previewStartKey && p_event->m_keyCode == m_previewStartKey) {
		m_previewStartKey = 0;
		if (!m_navPending && m_gridActive) {
			PickGridCell(m_gridSelected); // [library:config]
		}
		else if (!m_navPending && m_previewStartButton) {
			OnIconUnfocused(m_previewStartButton);
		}
		return TRUE;
	}
	return MenuSceneScreen::HandleKeyUp(p_root, p_event, p_x, p_y);
}

MenuIcon* SingleRaceSelectBase::GetFocusedRow()
{
	MenuIcon* row = NULL;
	if (m_modeSelector.GetStateFlags() & MenuIcon::c_flagSelected) {
		row = &m_modeSelector;
	}
	else if (m_modeVersus && (m_playersSelector.GetStateFlags() & MenuIcon::c_flagSelected)) {
		row = &m_playersSelector;
	}
	else if (m_modeVersus && (m_lapsSelector.GetStateFlags() & MenuIcon::c_flagSelected)) {
		row = &m_lapsSelector;
	}
	return row;
}

void SingleRaceSelectBase::StepFocus(LegoS32 p_direction)
{
	// [library:input] The focus rows in order; rows not shown on this page are left out.
	MenuIcon* rows[5];
	LegoS32 count = 0;
	rows[count++] = &m_modeSelector;
	if (m_previewStartButton) {
		rows[count++] = m_previewStartButton;
	}
	if (m_modeVersus) {
		rows[count++] = &m_playersSelector;
		rows[count++] = &m_lapsSelector;
	}
	if (m_focusBackButton) {
		rows[count++] = m_focusBackButton;
	}
	LegoS32 current = -1;
	for (LegoS32 i = 0; i < count; i++) {
		if (rows[i]->GetStateFlags() & MenuIcon::c_flagSelected) {
			current = i;
		}
	}
	LegoS32 next = current;
	for (LegoS32 tries = 0; tries < count; tries++) {
		next = next < 0 ? (p_direction > 0 ? 0 : count - 1) : (next + p_direction + count) % count;
		if (next != current && rows[next]->IsEnabled()) {
			rows[next]->Select(0);
			return;
		}
	}
}

void SingleRaceSelectBase::SelectInitialFocus()
{
	if (m_modeSelector.IsEnabled()) {
		m_modeSelector.Select(4);
	}
}

// [library:input] The preview gets a white, thicker border while it is focused or hovered (white
// strips touch the frame's outside edge). The title keeps its colour.
// The arrows beside the preview light up only while the cursor is on that arrow.
void SingleRaceSelectBase::UpdateFocusLook()
{
	if (m_gridActive) {
		UpdateGridLook(); // [library:config]
		return;
	}
	static VisualStateColor s_white = {{0xffffffff}};
	LegoS32 x = m_cursor ? m_cursor->m_originX + m_cursor->m_cursorX : -1;
	LegoS32 y = m_cursor ? m_cursor->m_originY + m_cursor->m_cursorY : -1;
	const Rect* frame = m_borderFrame.GetGlobalRect();
	LegoBool32 hovered = m_cursor && m_cursor->m_isCursorVisible && x >= frame->m_left && x < frame->m_right &&
						 y >= frame->m_top && y < frame->m_bottom;
	LegoBool32 preview =
		hovered || (m_previewStartButton && (m_previewStartButton->GetStateFlags() & MenuIcon::c_flagSelected));
	if (preview != m_previewLit) {
		if (preview) {
			m_borderFrame.SetBorderColors(&s_white);
		}
		else {
			ApplyThemeColor(m_themeIndex);
		}
		m_previewLit = preview;
	}
	if (m_previewLit) {
		m_borderFrame.SetBorderColors(&s_white); // a race change re-applies the theme colour
	}
	// The thicker look: white strips touching the frame's outside edge.
	// Solid white strips over the 2 px border and 2 px beyond, touching the preview picture
	// (the frame's own rect has a margin, so measure from the picture).
	const Rect* f = &m_sceneWidget.m_viewportRect;
	const LegoS32 band = 4;
	Rect edges[4] = {
		{f->m_left - band, f->m_top - band, f->m_left, f->m_bottom + band},
		{f->m_right, f->m_top - band, f->m_right + band, f->m_bottom + band},
		{f->m_left, f->m_top - band, f->m_right, f->m_top},
		{f->m_left, f->m_bottom, f->m_right, f->m_bottom + band}
	};
	for (LegoS32 i = 0; i < 4; i++) {
		if (!(m_previewEdges[i].GetFlags() & 1)) {
			continue; // not created
		}
		if (m_previewLit) {
			m_previewEdges[i].SetRect(&edges[i]);
			m_previewEdges[i].SetColor(&s_white);
			m_previewEdges[i].SetFlags(2);
		}
		else {
			m_previewEdges[i].ClearFlags(2);
		}
	}

	if (m_previewArrows) {
		MenuButton* buttons[2] = {&m_previewArrows->GetPrevButton(), &m_previewArrows->GetNextButton()};
		for (LegoS32 i = 0; i < 2; i++) {
			const Rect* r = buttons[i]->GetGlobalRect();
			LegoBool32 over = m_cursor && m_cursor->m_isCursorVisible && x >= r->m_left && x < r->m_right &&
							  y >= r->m_top && y < r->m_bottom;
			LegoBool32 lit = (buttons[i]->GetStateFlags() & MenuIcon::c_flagSelected) != 0;
			if (over && !lit) {
				buttons[i]->Select(2 | 4);
			}
			else if (!over && lit) {
				buttons[i]->Deselect(2);
			}
		}
	}
}

// [library:config] LegoRacers4K click grid (see the header).

// Where a preview starts playing: just after its champion steps into the scene (p_staggerMs later,
// as long as the champion is still on screen 1.5 s after that).
LegoS32 SingleRaceSelectBase::ChampionStartMs(
	CutsceneDefinition::Frame* p_frame,
	GolWorldEntity* p_driver,
	LegoS32 p_staggerMs
)
{
	LegoU32 rate = p_frame->GetPlaybackRate();
	if (!rate) {
		return 0;
	}

	LegoU32 start = 0;
	LegoU32 end = 0;
	LegoBool32 found = FALSE;
	for (LegoU32 i = 0; i < p_frame->GetModelEventCount(); i++) {
		CutsceneDefinition::Frame::ModelEvent* model = p_frame->GetModel(i);
		if (model->GetEntity() == p_driver) {
			if (!found || model->m_startFrame < start) {
				start = model->m_startFrame;
			}
			if (!found || model->m_endFrame > end) {
				end = model->m_endFrame;
			}
			found = TRUE;
		}
	}
	if (!found) {
		return 0;
	}

	LegoS32 startMs = static_cast<LegoS32>(start * 1000 / rate) + 40;
	LegoS32 endMs = static_cast<LegoS32>(end * 1000 / rate);
	LegoS32 stagger = p_staggerMs;
	if (startMs + stagger > endMs - 1500) {
		stagger = endMs - 1500 - startMs;
	}
	if (stagger < 0) {
		stagger = 0;
	}
	return startMs + stagger;
}

// Text sizes are given as cap heights (logical pixels, as in the mock-ups). A label's natural box
// is taller than its capitals: these say how much (measured on the race name font).
static const LegoFloat c_capPerBox = 0.62f;
static const LegoFloat c_capTopInBox = 0.2f;
// The label font is wide; drawn a little narrower it reads like the mock-ups' thin font.
static const LegoFloat c_condense = 0.8f;
static const LegoS32 c_gridNameGap = 8;    // preview bottom to the name's capitals
static const LegoS32 c_gridTimeCap = 7;    // Time Trial's LAP / TOTAL line
static const LegoS32 c_gridTimeAbove = 12; // its capitals' top above the preview
static const LegoS32 c_pickerTop = 408;    // multiplayer Players row (Laps one step below)
static const LegoS32 c_pickerStep = 34;
static const LegoU32 c_gridGrey = 0xff9a9a9a;
static const LegoU32 c_gridBorderGrey = 0xff6e6e6e;

// Sets a label's text and returns its natural (unscaled) size.
static void SetLabelText(MenuTextLabel* p_label, GolString* p_string, LegoS32* p_width, LegoS32* p_height)
{
	p_label->SetTextScale(1.0f);
	p_label->SetString(p_string, TRUE);
	const Rect* r = p_label->GetRect();
	*p_width = r->m_right - r->m_left;
	*p_height = r->m_bottom - r->m_top;
}

// Sizes a label so its capitals are p_cap high (smaller if wider than p_maxWidth), centred on p_cx
// with the capitals' top at p_capTop.
static void FitLabel(
	MenuTextLabel* p_label,
	LegoS32 p_width,
	LegoS32 p_height,
	LegoFloat p_cap,
	LegoS32 p_maxWidth,
	LegoS32 p_cx,
	LegoS32 p_capTop
)
{
	if (p_height <= 0 || p_width <= 0) {
		return;
	}
	LegoFloat scale = p_cap / (static_cast<LegoFloat>(p_height) * c_capPerBox);
	if (p_width * scale * c_condense > p_maxWidth) {
		scale = static_cast<LegoFloat>(p_maxWidth) / (static_cast<LegoFloat>(p_width) * c_condense);
	}
	LegoS32 width = static_cast<LegoS32>(p_width * scale * c_condense + 0.5f);
	LegoS32 height = static_cast<LegoS32>(p_height * scale + 0.5f);
	p_label->SetTextScale(scale);
	Rect rect;
	rect.m_left = p_cx - (width >> 1);
	rect.m_right = rect.m_left + width;
	rect.m_top = p_capTop - static_cast<LegoS32>(p_height * scale * c_capTopInBox + 0.5f);
	rect.m_bottom = rect.m_top + height;
	p_label->SetRect(&rect);
}

static void SetLabelColor(MenuTextLabel* p_label, LegoU32 p_color)
{
	VisualStateColor color = {{p_color}};
	p_label->SetColor(&color);
}

void SingleRaceSelectBase::CreateGridWidgets()
{
	for (LegoS32 i = 0; i < c_gridMax; i++) {
		for (LegoS32 line = 0; line < c_gridNameLines; line++) {
			if (CreateTextLabel(&m_gridNames[i][line], 0x3a, 0x37, 0x70)) {
				m_gridNames[i][line].ClearFlags(2);
			}
		}
		if (CreateTextLabel(&m_gridTimes[i], 0x3a, 0x37, 0x70)) {
			m_gridTimes[i].ClearFlags(2);
		}
		m_gridNameLineCount[i] = 0;
	}
}

// Cell sizes: as many cells as fit across the screen (7 races or 4 circuits a row), previews 5:4.
void SingleRaceSelectBase::BeginGrid(LegoS32 p_count, LegoBool32 p_circuits, LegoBool32 p_timeLines)
{
	m_gridActive = TRUE;
	m_gridCircuits = p_circuits;
	m_gridTimeLines = p_timeLines;
	m_gridCount = p_count < c_gridMax ? p_count : c_gridMax;
	LegoS32 perRow = p_circuits ? 4 : 7;
	m_gridFirstRow = m_gridCount < perRow ? m_gridCount : perRow;
	if (p_circuits && m_gridCount > perRow) {
		m_gridFirstRow = (m_gridCount + 1) >> 1; // 7 circuits: 4 + 3, 6 (Multiplayer): 3 + 3
	}
	m_gridGap = p_circuits ? 14 : 10;
	m_gridNameCap = p_circuits ? 8 : 7;
	LegoS32 screenWidth = 640 + 2 * MiniwinGetWideExtra();
	LegoS32 cell = (screenWidth - 32 - (perRow - 1) * m_gridGap) / perRow;
	LegoS32 maxCell = p_circuits ? (screenWidth < 700 ? 128 : 172) : 150;
	if (cell > maxCell) {
		cell = maxCell;
	}
	m_gridCellW = cell;
	m_gridCellH = (cell * 4 + 2) / 5;
	// Smaller cells until the grid fits between the title and BACK (ESC) / the multiplayer pickers,
	// centred on the screen (race names may take two lines).
	LegoS32 lines = p_circuits ? 1 : 2;
	while (m_gridCellW > 64) {
		LegoS32 half = (GridSpan(lines) + 1) >> 1;
		if (240 - half >= GridTopLimit() && 240 + half <= GridBottomLimit()) {
			break;
		}
		m_gridCellW -= 2;
		m_gridCellH = (m_gridCellW * 4 + 2) / 5;
	}
	for (LegoS32 i = 0; i < c_gridMax; i++) {
		m_gridNameLineCount[i] = 0;
		for (LegoS32 line = 0; line < c_gridNameLines; line++) {
			m_gridNames[i][line].ClearFlags(2);
		}
		m_gridTimes[i].ClearFlags(2);
	}
	if (m_gridSelected >= m_gridCount) {
		m_gridSelected = 0;
	}
}

// The name under a preview: one line, or two if it does not fit (broken at a hyphen inside a long
// word, else between words).
void SingleRaceSelectBase::SetGridName(LegoS32 p_index, const LegoChar* p_name)
{
	if (p_index < 0 || p_index >= m_gridCount) {
		return;
	}
	MenuTextLabel* probe = &m_gridNames[p_index][0];
	LegoS32 maxWidth = m_gridCellW + m_gridGap - 2;
	LegoFloat scale = 0.0f;

	// Width of some text at the name size.
	struct Measure {
		SingleRaceSelectBase* m_screen;
		MenuTextLabel* m_probe;
		LegoFloat* m_scale;
		LegoS32 m_cap;
		LegoS32 Width(const LegoChar* p_text, LegoS32 p_length)
		{
			undefined2* buffer = m_screen->m_gridProbeBuffer;
			LegoS32 n = p_length < 63 ? p_length : 63;
			for (LegoS32 i = 0; i < n; i++) {
				buffer[i] = static_cast<LegoU8>(p_text[i]);
			}
			buffer[n] = 0;
			m_screen->m_gridProbeString.CopyFromBufSelection(buffer, static_cast<undefined2>(n + 1));
			LegoS32 width;
			LegoS32 height;
			SetLabelText(m_probe, &m_screen->m_gridProbeString, &width, &height);
			if (*m_scale == 0.0f && height > 0) {
				*m_scale = m_cap / (static_cast<LegoFloat>(height) * c_capPerBox);
			}
			return static_cast<LegoS32>(width * *m_scale * c_condense);
		}
	} measure = {this, probe, &scale, m_gridNameCap};

	LegoChar lines[c_gridNameLines][48];
	LegoS32 lineCount = 1;
	LegoS32 length = static_cast<LegoS32>(::strlen(p_name));
	if (length > 46) {
		length = 46;
	}
	::memcpy(lines[0], p_name, length);
	lines[0][length] = '\0';
	if (measure.Width(p_name, length) > maxWidth) {
		// Break points: after a hyphen in a word too long for the line, or at a space.
		LegoS32 best = -1;
		LegoS32 bestWidth = 0;
		for (LegoS32 i = 1; i < length; i++) {
			LegoBool32 space = p_name[i] == ' ';
			LegoBool32 hyphen = p_name[i - 1] == '-';
			if (!space && !hyphen) {
				continue;
			}
			if (hyphen) {
				LegoS32 wordStart = i - 1;
				while (wordStart > 0 && p_name[wordStart - 1] != ' ') {
					wordStart--;
				}
				LegoS32 wordEnd = i;
				while (wordEnd < length && p_name[wordEnd] != ' ') {
					wordEnd++;
				}
				if (measure.Width(p_name + wordStart, wordEnd - wordStart) <= maxWidth) {
					continue; // the word fits: keep it whole
				}
			}
			// The break that makes the longer line shortest.
			LegoS32 tail = i;
			while (tail < length && p_name[tail] == ' ') {
				tail++;
			}
			LegoS32 head = measure.Width(p_name, i);
			LegoS32 rest = measure.Width(p_name + tail, length - tail);
			LegoS32 longer = head > rest ? head : rest;
			if (best < 0 || longer < bestWidth) {
				best = i;
				bestWidth = longer;
			}
		}
		if (best > 0) {
			LegoS32 headLength = best;
			while (headLength > 0 && p_name[headLength - 1] == ' ') {
				headLength--;
			}
			LegoS32 tail = best;
			while (tail < length && p_name[tail] == ' ') {
				tail++;
			}
			::memcpy(lines[0], p_name, headLength);
			lines[0][headLength] = '\0';
			::memcpy(lines[1], p_name + tail, length - tail);
			lines[1][length - tail] = '\0';
			lineCount = 2;
		}
	}

	m_gridNameLineCount[p_index] = lineCount;
	for (LegoS32 line = 0; line < c_gridNameLines; line++) {
		MenuTextLabel* label = &m_gridNames[p_index][line];
		if (line >= lineCount) {
			label->ClearFlags(2);
			continue;
		}
		undefined2* buffer = m_gridNameBuffers[p_index][line];
		LegoS32 n = static_cast<LegoS32>(::strlen(lines[line]));
		for (LegoS32 i = 0; i < n; i++) {
			buffer[i] = static_cast<LegoU8>(lines[line][i]);
		}
		buffer[n] = 0;
		m_gridNameStrings[p_index][line].CopyFromBufSelection(buffer, static_cast<undefined2>(n + 1));
		label->SetFlags(2);
	}
}

void SingleRaceSelectBase::SetGridTimeLine(LegoS32 p_index, const LegoChar* p_text)
{
	if (p_index < 0 || p_index >= m_gridCount) {
		return;
	}
	undefined2* buffer = m_gridTimeBuffers[p_index];
	LegoS32 n = static_cast<LegoS32>(::strlen(p_text));
	if (n > 46) {
		n = 46;
	}
	for (LegoS32 i = 0; i < n; i++) {
		buffer[i] = static_cast<LegoU8>(p_text[i]);
	}
	buffer[n] = 0;
	m_gridTimeStrings[p_index].CopyFromBufSelection(buffer, static_cast<undefined2>(n + 1));
	m_gridTimes[p_index].SetFlags(2);
}

// Places the cells: each row centred across the screen, and the span from the top of the first
// row's previews to the bottom of the last row's names centred on the screen.
void SingleRaceSelectBase::PlaceGrid()
{
	LegoS32 rows = m_gridCount > m_gridFirstRow ? 2 : 1;
	LegoS32 timeSpace = m_gridTimeLines ? 11 : 0;
	LegoS32 nameStep = (m_gridNameCap * 29 + 10) / 20; // 1.45 x the cap height
	LegoS32 rowStep = m_gridCircuits ? m_gridCellH + 36 + 18 : m_gridCellH + timeSpace + 32 + 16; // as in the mock-ups
	LegoS32 lastLines = 1;
	for (LegoS32 i = rows == 2 ? m_gridFirstRow : 0; i < m_gridCount; i++) {
		if (m_gridNameLineCount[i] > lastLines) {
			lastLines = m_gridNameLineCount[i];
		}
	}
	LegoS32 span = GridSpan(lastLines);
	LegoS32 top = 240 - (span >> 1);
	if (top + span > GridBottomLimit()) {
		top = GridBottomLimit() - span;
	}
	if (top < GridTopLimit()) {
		top = GridTopLimit();
	}

	Rect area = {0x7fffffff, 0x7fffffff, -0x7fffffff, -0x7fffffff};
	for (LegoS32 i = 0; i < m_gridCount; i++) {
		LegoS32 row = i < m_gridFirstRow ? 0 : 1;
		LegoS32 column = row ? i - m_gridFirstRow : i;
		LegoS32 inRow = row ? m_gridCount - m_gridFirstRow : m_gridFirstRow;
		LegoS32 total = inRow * m_gridCellW + (inRow - 1) * m_gridGap;
		Rect* preview = &m_gridPreview[i];
		preview->m_left = 320 - (total >> 1) + column * (m_gridCellW + m_gridGap);
		preview->m_right = preview->m_left + m_gridCellW;
		preview->m_top = top + row * rowStep;
		preview->m_bottom = preview->m_top + m_gridCellH;
		area.m_left = preview->m_left < area.m_left ? preview->m_left : area.m_left;
		area.m_top = preview->m_top < area.m_top ? preview->m_top : area.m_top;
		area.m_right = preview->m_right > area.m_right ? preview->m_right : area.m_right;
		area.m_bottom = preview->m_bottom > area.m_bottom ? preview->m_bottom : area.m_bottom;

		LegoS32 cx = (preview->m_left + preview->m_right) >> 1;
		LegoS32 maxWidth = m_gridCellW + m_gridGap - 2;
		for (LegoS32 line = 0; line < m_gridNameLineCount[i]; line++) {
			MenuTextLabel* label = &m_gridNames[i][line];
			LegoS32 width;
			LegoS32 height;
			SetLabelText(label, &m_gridNameStrings[i][line], &width, &height);
			FitLabel(
				label,
				width,
				height,
				static_cast<LegoFloat>(m_gridNameCap),
				maxWidth,
				cx,
				preview->m_bottom + c_gridNameGap + line * nameStep
			);
		}
		if (m_gridTimeLines && (m_gridTimes[i].GetFlags() & 2)) {
			LegoS32 width;
			LegoS32 height;
			SetLabelText(&m_gridTimes[i], &m_gridTimeStrings[i], &width, &height);
			FitLabel(
				&m_gridTimes[i],
				width,
				height,
				static_cast<LegoFloat>(c_gridTimeCap),
				maxWidth,
				cx,
				preview->m_top - c_gridTimeAbove
			);
		}
	}

	// The start button covers the grid, so the menu's own hover and focus treat it as the preview.
	if (m_previewStartButton && m_gridCount) {
		m_previewStartButton->SetRect(&area);
	}
	m_gridLit = -2; // recolour the names
	UpdateGridLook();
}

// From the top of the first row's previews to the bottom of the last row's names.
LegoS32 SingleRaceSelectBase::GridSpan(LegoS32 p_lastLines)
{
	LegoS32 rows = m_gridCount > m_gridFirstRow ? 2 : 1;
	LegoS32 timeSpace = m_gridTimeLines ? 11 : 0;
	LegoS32 nameStep = (m_gridNameCap * 29 + 10) / 20;
	LegoS32 rowStep = m_gridCircuits ? m_gridCellH + 36 + 18 : m_gridCellH + timeSpace + 32 + 16;
	return (rows - 1) * rowStep + m_gridCellH + c_gridNameGap + (p_lastLines - 1) * nameStep + m_gridNameCap;
}

// The highest a preview may start: clear of the page title (and Time Trial's line above it).
LegoS32 SingleRaceSelectBase::GridTopLimit()
{
	return 80 + (m_gridTimeLines ? c_gridTimeAbove : 0);
}

// The lowest a name may end: clear of BACK (ESC), or of the stacked multiplayer pickers.
LegoS32 SingleRaceSelectBase::GridBottomLimit()
{
	return m_modeVersus ? c_pickerTop - 10 : 438;
}

// The title a little lower than the original layout, and BACK (ESC) a little lower too.
void SingleRaceSelectBase::PlaceTitleAndBack(MenuWidget* p_title)
{
	if (p_title) {
		MoveWidget(p_title, p_title->GetRect()->m_left, p_title->GetRect()->m_top + 8);
	}
	if (m_focusBackButton) {
		MoveWidget(m_focusBackButton, 3 - MiniwinGetWideExtra(), 446);
	}
}

// Multiplayer: Players and Laps stacked under the grid, centred on the screen.
void SingleRaceSelectBase::LayoutBottomRow()
{
	if (!m_modeVersus) {
		return;
	}
	const LegoS32 valueWidth = 150;
	LayoutSmallSelector(&m_playersSelector, &m_playersCarousel, 320, c_pickerTop, valueWidth);
	LayoutSmallSelector(&m_lapsSelector, &m_lapsCarousel, 320, c_pickerTop + c_pickerStep, valueWidth);
}

LegoS32 SingleRaceSelectBase::GridCellAt(LegoS32 p_x, LegoS32 p_y)
{
	for (LegoS32 i = 0; i < m_gridCount; i++) {
		const Rect* r = &m_gridPreview[i];
		if (p_x >= r->m_left - 3 && p_x < r->m_right + 3 && p_y >= r->m_top - 3 && p_y < r->m_bottom + 3) {
			return i;
		}
	}
	return -1;
}

// Left/right step through the cells in order; up/down change rows (keeping the column as near as
// possible), and leave the grid for the title above or the rows below.
void SingleRaceSelectBase::MoveGridFocus(LegoS32 p_dx, LegoS32 p_dy)
{
	MenuTextButton* start = m_previewStartButton;
	LegoBool32 focused = start && (start->GetStateFlags() & MenuIcon::c_flagSelected);
	if (!m_gridCount) {
		return;
	}
	if (focused) {
		LegoS32 current = m_gridSelected;
		if (p_dx) {
			LegoS32 next = current + p_dx;
			if (next >= 0 && next < m_gridCount) {
				m_gridSelected = next;
			}
		}
		else if (p_dy) {
			LegoS32 row = current < m_gridFirstRow ? 0 : 1;
			LegoS32 target = row + p_dy;
			if (target < 0 || target > 1 || (target == 1 && m_gridCount <= m_gridFirstRow)) {
				StepFocus(p_dy);
				return;
			}
			LegoS32 cx = (m_gridPreview[current].m_left + m_gridPreview[current].m_right) >> 1;
			LegoS32 from = target ? m_gridFirstRow : 0;
			LegoS32 to = target ? m_gridCount : m_gridFirstRow;
			LegoS32 best = from;
			LegoS32 bestDistance = 0x7fffffff;
			for (LegoS32 i = from; i < to; i++) {
				LegoS32 distance = ((m_gridPreview[i].m_left + m_gridPreview[i].m_right) >> 1) - cx;
				distance = distance < 0 ? -distance : distance;
				if (distance < bestDistance) {
					bestDistance = distance;
					best = i;
				}
			}
			m_gridSelected = best;
		}
	}
	if (start && !(start->GetStateFlags() & MenuIcon::c_flagSelected)) {
		start->Select(4);
	}
}

// The lit cell: the one under the cursor, else the keyboard's while the grid has the focus.
void SingleRaceSelectBase::UpdateGridLook()
{
	// The preview scene never finishes (a finished scene closes the screen).
	if (m_sceneWidget.m_frame) {
		m_sceneWidget.m_frame->SetFlags(CutsceneDefinition::Frame::c_flagLoop);
	}
	m_sceneWidget.m_finished = FALSE;
	// Once a cell is picked the pictures stop: taking the next one (or starting a live preview)
	// moves the carousel, and the screen would start that cell's circuit or race instead.
	if (!m_navPending) {
		UpdateGridCapture();
		UpdateGridLive();
	}
	LegoS32 x = m_cursor ? m_cursor->m_originX + m_cursor->m_cursorX : -1;
	LegoS32 y = m_cursor ? m_cursor->m_originY + m_cursor->m_cursorY : -1;
	LegoS32 hover = m_cursor && m_cursor->m_isCursorVisible ? GridCellAt(x, y) : -1;
	MenuTextButton* start = m_previewStartButton;
	if (hover != m_gridHover) {
		m_gridHover = hover;
		if (hover >= 0) {
			m_gridSelected = hover;
			if (start && !(start->GetStateFlags() & MenuIcon::c_flagSelected)) {
				start->Select(4);
			}
		}
	}
	LegoS32 lit = start && (start->GetStateFlags() & MenuIcon::c_flagSelected) ? m_gridSelected : -1;
	if (lit != m_gridLit) {
		m_liveDelay = 6; // about 0.1 s: sweeping across the grid does not load every scene
	}
	if (lit == m_gridLit) {
		return;
	}
	m_gridLit = lit;
	for (LegoS32 i = 0; i < m_gridCount; i++) {
		LegoU32 color = i == lit ? 0xffffffff : c_gridGrey;
		for (LegoS32 line = 0; line < c_gridNameLines; line++) {
			SetLabelColor(&m_gridNames[i][line], color);
		}
		SetLabelColor(&m_gridTimes[i], color);
	}
}

// The pictures: each preview is rendered once in its cell (PrepareGridCapture), read back when that
// frame is shown and kept (in p_cache, between visits, until the window size changes).
void SingleRaceSelectBase::StartGridCapture(GridStillCache* p_cache)
{
	m_gridCache = p_cache;
	if (p_cache->m_width != m_gridCellW || p_cache->m_height != m_gridCellH) {
		for (LegoS32 i = 0; i < c_gridMax; i++) {
			if (p_cache->m_ids[i]) {
				MiniwinStill_Release(p_cache->m_ids[i]);
				p_cache->m_ids[i] = 0;
			}
		}
		p_cache->m_width = m_gridCellW;
		p_cache->m_height = m_gridCellH;
	}
	m_capIndex = -1;
	m_capPending = FALSE;
	m_liveCell = -1;
	Uint64 start = SDL_GetTicksNS();
	AdvanceGridCapture(0);
	SDL_Log(
		"Stills: %s screen opened in %.1f ms (%s)",
		p_cache->m_name ? p_cache->m_name : "grid",
		(double) (SDL_GetTicksNS() - start) / 1e6,
		m_capIndex < 0 ? "all pictures ready" : "taking pictures"
	);
}

void SingleRaceSelectBase::GridStillName(LegoS32 p_index, LegoChar* p_out, LegoS32 p_size)
{
	SDL_snprintf(
		p_out,
		p_size,
		"%s%d",
		m_gridCache && m_gridCache->m_name ? m_gridCache->m_name : "grid",
		static_cast<int>(p_index)
	);
}

void SingleRaceSelectBase::AdvanceGridCapture(LegoS32 p_from)
{
	for (LegoS32 i = p_from; m_gridCache && i < m_gridCount; i++) {
		LegoS32* id = &m_gridCache->m_ids[i];
		if (*id && MiniwinStill_Ready(*id)) {
			continue;
		}
		if (*id) {
			MiniwinStill_Release(*id);
			*id = 0;
		}
		// A picture kept on disk from an earlier visit (or run) shows at once.
		LegoChar name[32];
		GridStillName(i, name, sizeof(name));
		const Rect* r = &m_gridPreview[i];
		*id = MiniwinStill_Load(
			name,
			static_cast<LegoFloat>(r->m_right - r->m_left),
			static_cast<LegoFloat>(r->m_bottom - r->m_top)
		);
		if (*id && MiniwinStill_Ready(*id)) {
			continue;
		}
		if (*id) {
			MiniwinStill_Release(*id);
			*id = 0;
		}
		m_capIndex = i;
		m_capWait = 2; // let the scene settle (and its textures arrive) before reading it back
		m_capTries = 0;
		m_capPending = FALSE;
		PrepareGridCapture(i);
		return;
	}
	if (m_capIndex >= 0 || p_from == 0) {
		m_capIndex = -1;
		FinishGridCapture();
	}
}

void SingleRaceSelectBase::UpdateGridCapture()
{
	if (m_capCursorHidden) {
		if (m_cursor) {
			m_cursor->SetCursorEnabled(TRUE);
		}
		m_capCursorHidden = FALSE;
	}
	if (m_capIndex < 0 || !m_gridCache) {
		return;
	}
	LegoS32 i = m_capIndex;
	LegoS32* id = &m_gridCache->m_ids[i];
	if (!m_capPending) {
		if (m_capWait > 0) {
			m_capWait--;
			return;
		}
		const Rect* r = &m_gridPreview[i];
		LegoChar name[32];
		GridStillName(i, name, sizeof(name));
		*id = MiniwinStill_CaptureNamed(
			name,
			static_cast<LegoFloat>(r->m_left),
			static_cast<LegoFloat>(r->m_top),
			static_cast<LegoFloat>(r->m_right - r->m_left),
			static_cast<LegoFloat>(r->m_bottom - r->m_top)
		);
		m_capPending = TRUE;
		// Keep the mouse pointer out of the picture.
		if (m_cursor && m_cursor->IsCursorEnabled()) {
			LegoS32 x = m_cursor->m_cursorX;
			LegoS32 y = m_cursor->m_cursorY;
			if (x >= r->m_left - 40 && x < r->m_right && y >= r->m_top - 40 && y < r->m_bottom) {
				m_cursor->SetCursorEnabled(FALSE);
				m_capCursorHidden = TRUE;
			}
		}
		return;
	}
	if (MiniwinStill_Ready(*id)) {
		AdvanceGridCapture(i + 1);
	}
	else if (++m_capTries > 30) {
		MiniwinStill_Release(*id);
		*id = 0;
		AdvanceGridCapture(i + 1);
	}
}

// The borders and pictures go over the screen's own widgets (the names are widgets).
LegoBool32 SingleRaceSelectBase::Draw(Rect* p_arg1, Rect* p_arg2)
{
	LegoBool32 result = MenuSceneScreen::Draw(p_arg1, p_arg2);
	if (!m_gridActive) {
		return result;
	}
	for (LegoS32 i = 0; i < m_gridCount; i++) {
		const Rect* r = &m_gridPreview[i];
		LegoFloat left = static_cast<LegoFloat>(r->m_left);
		LegoFloat top = static_cast<LegoFloat>(r->m_top);
		LegoFloat right = static_cast<LegoFloat>(r->m_right);
		LegoFloat bottom = static_cast<LegoFloat>(r->m_bottom);
		LegoBool32 lit = i == m_gridLit;
		LegoFloat t = lit ? 3.0f : 1.5f;
		LegoU32 color = lit ? 0xffffffff : c_gridBorderGrey;
		MiniwinStill_Fill(left - t, top - t, right + t, top, color);
		MiniwinStill_Fill(left - t, bottom, right + t, bottom + t, color);
		MiniwinStill_Fill(left - t, top, left, bottom, color);
		MiniwinStill_Fill(right, top, right + t, bottom, color);
		LegoS32 id = m_gridCache ? m_gridCache->m_ids[i] : 0;
		if (i == m_capIndex) {
			continue; // the scene is being rendered there for its picture
		}
		if (i != m_liveCell) {
			if (id && MiniwinStill_Ready(id)) {
				MiniwinStill_Draw(id, left, top, right, bottom, false);
			}
			else {
				MiniwinStill_Fill(left, top, right, bottom, 0xff000000);
			}
		}
		DrawGridCellOver(i, r);
	}
	return result;
}

// Once every picture is taken, the lit cell plays its preview live (PrepareGridCapture puts the
// scene in its rect); the others stay pictures.
void SingleRaceSelectBase::UpdateGridLive()
{
	if (m_capIndex >= 0 || !m_gridCache) {
		return;
	}
	LegoS32 target = m_gridLit >= 0 && m_gridLit < m_gridCount ? m_gridLit : -1;
	if (target == m_liveCell) {
		return;
	}
	if (target < 0) {
		m_liveCell = -1;
		FinishGridCapture();
		return;
	}
	if (m_liveDelay > 0) {
		m_liveDelay--;
		return;
	}
	m_liveCell = target;
	Uint64 start = SDL_GetTicksNS();
	PrepareGridCapture(target);
	Uint64 took = SDL_GetTicksNS() - start;
	if (took > 20000000) {
		SDL_Log("Stills: live preview %d took %.1f ms", (int) target, (double) took / 1e6);
	}
}

#include "menu/screens/circuitracescreen.h"

#include "camera/golcamera.h"
#include "core/gol.h"
#include "golanimatedentity.h"
#include "golhashtable.h"
#include "golname.h"
#include "golstring.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreencreateparams.h"
#include "menu/portlayout.h"
#include "race/data/racenameentry.h"
#include "world/golworlddatabase.h"

#include <miniwin/miniwinapp.h>
#include <string.h>

DECOMP_SIZE_ASSERT(CircuitRaceScreen, 0x2228)

// [library:config] The circuits' names (the champion's circuit names, in English).
static const char* const c_circuitNames[7] = {
	"CAPTAIN REDBEARD'S RAMPAGE",
	"KING KAHUKA'S CLASH",
	"BASIL'S BATTY BRICK BASH",
	"JOHNNY THUNDER'S JUNGLE JAUNT",
	"BARON'S BATTLEFIELD BLITZ",
	"GYPSY MOTH'S MOONLIT MARATHON",
	"ROCKET RACER'S RALLY"
};

// FUNCTION: LEGORACERS 0x00479d70
CircuitRaceScreen::CircuitRaceScreen()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x00479e70
CircuitRaceScreen::~CircuitRaceScreen()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x00479f50
void CircuitRaceScreen::Reset()
{
	m_transition = NULL;
	m_previewTimerMs = 0;
	m_previewRaceIndex = 0;
	m_previewChanged = FALSE;
	m_quadActive = FALSE; // [library:3d]
	MenuGameScreen::Reset();
}

// FUNCTION: LEGORACERS 0x00479f70
void CircuitRaceScreen::CreateWidgets()
{
	CreateImage(&m_photoImage, 0x49, 0x49);
	SingleRaceSelectBase::CreateWidgets();

	CreateTextLabel(&m_infoLabel, 0x3a, 0x3a, 0x0d);
	m_infoLabel.WrapText(0x14);
	CreateTextLabel(&m_circuitCaptionLabel, 0x5b, 0x37, 0x4a);
	CreateTextLabel(&m_circuitNameLabel, 0x5c, 0x37, 0x4c);
	CreateTextLabel(&m_raceNameLabel, 0x5d, 0x37, 0x4a);
	CreateTextLabel(&m_trackCaptionLabel, 0x5f, 0x37, 0x4b);
	CreateTextLabel(&m_circuitDescLabel, 0x60, 0x37, 0x60);
	CreateTextButton(&m_startButton, 0x40, 0x46, 0x72);
	CreateTextButton(&m_backButton, 0x3f, 0x43, 2);
	CreateQuadWidgets();  // [library:3d]
	CreateModeSelector(); // [library:config]
}

// [library:config] LegoRacers4K layout, like Race Select: title centred, the preview with the circuit
// arrows on either side, the circuit name below it, OK bottom-right and MAIN MENU bottom-left. The
// circuit number and the hosting champion are gone.
void CircuitRaceScreen::LayoutCentered()
{
	PortLayout::MoveTo(&m_infoLabel, PortLayout::CenterLeft(&m_infoLabel), m_infoLabel.GetRect()->m_top);

	const LegoS32 frameTop = 118; // the circuit name sits above the preview
	LegoS32 frameLeft = PortLayout::CenterLeft(&m_borderFrame);
	LegoS32 dx = frameLeft - m_borderFrame.GetRect()->m_left;
	LegoS32 dy = frameTop - m_borderFrame.GetRect()->m_top;
	LegoS32 frameWidth = m_borderFrame.GetRect()->m_right - m_borderFrame.GetRect()->m_left;
	LegoS32 frameHeight = m_borderFrame.GetRect()->m_bottom - m_borderFrame.GetRect()->m_top;
	PortLayout::MoveTo(&m_borderFrame, frameLeft, frameTop);
	PortLayout::MoveTo(&m_sceneWidget, m_sceneWidget.GetRect()->m_left + dx, m_sceneWidget.GetRect()->m_top + dy);
	m_sceneWidget.ComputeViewportRect();
	if (m_sceneWidget.m_frame) {
		m_sceneWidget.m_frame->SetViewportRect(&m_sceneWidget.m_viewportRect);
	}

	// Circuit selector: big arrows touching the preview on either side, level with its middle;
	// its own picture carousel is not shown.
	const LegoS32 arrowSize = 64;
	const LegoS32 arrowInset = 6; // the arrow art has a margin: overlap it so the arrows touch
	LegoS32 selectorWidth = frameWidth + 2 * (arrowSize - arrowInset);
	LegoS32 selectorTop = frameTop + (frameHeight >> 1) - (arrowSize >> 1);
	Rect selector = *m_trackSelector.GetRect();
	selector.m_left = 320 - (selectorWidth >> 1);
	selector.m_right = selector.m_left + selectorWidth;
	selector.m_top = selectorTop;
	selector.m_bottom = selectorTop + arrowSize;
	m_trackSelector.SetRect(&selector);
	m_previewArrows = &m_trackSelector; // [library:input]
	Rect arrow;
	arrow.m_left = 0;
	arrow.m_top = 0;
	arrow.m_right = arrowSize;
	arrow.m_bottom = arrowSize;
	m_trackSelector.GetPrevButton().SetRect(&arrow);
	arrow.m_left = selectorWidth - arrowSize;
	arrow.m_right = selectorWidth;
	m_trackSelector.GetNextButton().SetRect(&arrow);
	PortLayout::MoveTo(&m_trackCarousel, (selectorWidth - arrowSize) >> 1, 0);
	m_trackCarousel.ClearFlags(2);

	// Circuit name (the race name label) above the preview, under the title (as on the race pages).
	Rect name = *m_raceNameLabel.GetRect();
	LegoS32 nameHeight = name.m_bottom - name.m_top;
	name.m_left = 320 - 190;
	name.m_right = 320 + 190;
	name.m_top = 80;
	name.m_bottom = name.m_top + nameHeight;
	m_raceNameLabel.SetRect(&name);

	m_circuitCaptionLabel.ClearFlags(2);
	m_circuitNameLabel.ClearFlags(2);
	m_trackCaptionLabel.ClearFlags(2);
	m_circuitDescLabel.ClearFlags(2);

	// No OK button: the start button is an invisible area over the preview, so clicking the
	// picture or pressing Enter starts. MAIN MENU sits bottom-left, as on every screen.
	static GolString s_empty;
	static undefined2 s_emptyBuffer[1] = {0};
	s_empty.CopyFromBufSelection(s_emptyBuffer, 1);
	m_startButton.SetText(&s_empty);
	m_startButton.HideImage();
	Rect start = *m_borderFrame.GetRect();
	m_startButton.SetRect(&start);
	m_previewStartButton = &m_startButton;                             // [library:input]
	m_focusBackButton = &m_backButton;                                 // [library:input]
	PortLayout::MoveTo(&m_backButton, 3 - MiniwinGetWideExtra(), 418); // the screen's real left edge
	PlaceTitleAndBack(&m_infoLabel);
	LayoutModeSelector(&m_infoLabel, 0);
	ShowAllRaces();
}

// FUNCTION: LEGORACERS 0x0047a040
LegoBool32 CircuitRaceScreen::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	// [library:3d] LegoRacers4K: this screen builds four drivers (the preview plus the three
	// quadrants). Start from an empty face texture list, or coming back from Racer Select (which
	// built its own drivers) overflows it and crashes.
	if (p_context->m_modelBuilder.HasMenuResources()) {
		p_context->m_modelBuilder.RefreshMenuResources();
	}
	if (!SingleRaceSelectBase::Initialize(p_context, p_createParams)) {
		return FALSE;
	}

	OnWidgetValueChanged(&m_trackSelector);
	m_startButton.Select(0);
	LayoutCentered();
	SetupGrid();          // [library:config]
	LayoutBottomRow();    // [library:config]
	SelectInitialFocus(); // [library:input]
	return TRUE;
}

// [library:config] LegoRacers4K: every circuit in a click grid, 4 on top and 3 below, each picture
// its races 2 x 2 (see SingleRaceSelectBase). Single player and Multiplayer keep their pictures
// apart: their cells differ in size (Multiplayer's sit above the player pickers), and one shared
// set was thrown away and taken again on every switch between the two.
static SingleRaceSelectBase::GridStillCache s_circuitStills[2] = {
	{{0}, 0, 0, "circuit"},
	{{0}, 0, 0, "circuit"}
}; // single player, Multiplayer

void CircuitRaceScreen::SetupGrid()
{
	LegoS32 count = static_cast<LegoS32>(m_context->m_circuitList.GetEntryCount());
	if (count > 7) {
		count = 7;
	}
	// Multiplayer lists only the six real circuits: Rocket Racer's Rally (the last entry) is a
	// single race against Rocket Racer, so it stays a Single Player circuit only.
	if ((m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowVersus) && count > 6) {
		count = 6;
	}
	if (static_cast<LegoS32>(m_trackCarousel.GetSelectedIndex()) >= count) {
		m_trackCarousel.SetSelection(0);
		OnWidgetValueChanged(&m_trackSelector);
		m_previewChanged = FALSE;
	}
	m_gridSelected = static_cast<LegoS32>(m_trackCarousel.GetSelectedIndex());
	BeginGrid(count, TRUE, FALSE);
	for (LegoS32 i = 0; i < m_gridCount; i++) {
		SetGridName(i, c_circuitNames[i]);
	}
	PlaceGrid();

	m_borderFrame.ClearFlags(2);
	m_sceneOverlay.ClearFlags(2);
	m_raceNameLabel.ClearFlags(2);
	m_trackSelector.ClearFlags(2);
	m_trackSelector.SetAcceptUnfocusedInput(0);
	m_previewArrows = NULL;
	FinishGridCapture();
	StartGridCapture(&s_circuitStills[m_modeVersus ? 1 : 0]);
}

void CircuitRaceScreen::PrepareGridCapture(LegoS32 p_index)
{
	Rect rect = m_gridPreview[p_index];
	m_sceneWidget.m_viewportRect = rect;
	m_trackCarousel.SetSelection(p_index);
	OnWidgetValueChanged(&m_trackSelector); // the four races in the cell (ShowAllRaces)
	m_previewChanged = FALSE;
	CutsceneDefinition::Frame* frame = m_sceneWidget.m_frame;
	if (!m_quadActive && frame) {
		frame->SetViewportRect(&rect);
		frame->Rewind();
		frame->Play();
		m_sceneWidget.m_player.StopAll();
		frame->Update(ChampionStartMs(frame, &m_driverEntity, 1200));
	}
	m_sceneWidget.m_finished = FALSE;
	m_sceneWidget.SetFlags(2);
}

// The lines between a circuit's four races: always the same dark blue, on the picture and the live
// scenes alike (the 2 px gaps UpdateRacePreview leaves between the quadrants).
void CircuitRaceScreen::DrawGridCellOver(LegoS32 p_index, const Rect* p_rect)
{
	if (p_index == 6) {
		return; // Rocket Racer's Rally: one race, one scene
	}
	static const LegoU32 c_separatorBlue = 0xff0b1430;
	const LegoS32 gap = 2;
	LegoS32 width = p_rect->m_right - p_rect->m_left;
	LegoS32 height = p_rect->m_bottom - p_rect->m_top;
	LegoFloat left = static_cast<LegoFloat>(p_rect->m_left);
	LegoFloat top = static_cast<LegoFloat>(p_rect->m_top);
	LegoFloat x0 = left + static_cast<LegoFloat>((width - gap) >> 1);
	LegoFloat x1 = left + static_cast<LegoFloat>((width + gap) >> 1);
	LegoFloat y0 = top + static_cast<LegoFloat>((height - gap) >> 1);
	LegoFloat y1 = top + static_cast<LegoFloat>((height + gap) >> 1);
	MiniwinStill_Fill(x0, top, x1, static_cast<LegoFloat>(p_rect->m_bottom), c_separatorBlue);
	MiniwinStill_Fill(left, y0, static_cast<LegoFloat>(p_rect->m_right), y1, c_separatorBlue);
}

void CircuitRaceScreen::FinishGridCapture()
{
	m_sceneWidget.ClearFlags(2);
	for (LegoS32 i = 0; i < 3; i++) {
		m_quadWidgets[i].ClearFlags(2);
	}
}

void CircuitRaceScreen::PickGridCell(LegoS32 p_index)
{
	if (p_index < 0 || p_index >= m_gridCount) {
		return;
	}
	m_trackCarousel.SetSelection(p_index);
	OnWidgetValueChanged(&m_trackSelector);
	m_previewChanged = FALSE;
	FinishGridCapture();
	m_startButton.PlayPressSound(); // [library:audio] a press without the button's own release
	OnIconUnfocused(&m_startButton);
}

// FUNCTION: LEGORACERS 0x0047a090
void CircuitRaceScreen::OnIconUnfocused(MenuWidget* p_source)
{
	if (p_source == &m_startButton) {
		m_nextMenuId = 0x1e;
	}
	else if (p_source == &m_backButton) {
		m_nextMenuId = 2;
	}

	if (m_nextMenuId != 0xffff) {
		m_navPending = TRUE;
	}

	m_clickedWidget = p_source;
}

// FUNCTION: LEGORACERS 0x0047a0e0
void CircuitRaceScreen::OnWidgetValueChanged(MenuWidget* p_source)
{
	if (HandleModeChanged(p_source)) { // [library:config]
		return;
	}
	m_context->m_context->m_raceMode = LegoRacers::Context::c_raceModeCircuit;

	m_circuitIndex = m_trackCarousel.GetSelectedIndex();
	m_circuitNameLabel.SetStringByIndex(static_cast<undefined2>(m_circuitIndex + 0x4c), 0);
	m_circuitDescLabel.SetStringByIndex(static_cast<undefined2>(m_circuitIndex + 0x61), 0);

	if (m_circuitIndex < m_context->m_circuitList.GetEntryCount()) {
		m_circuitEntry = &m_context->m_circuitList.GetEntries()[m_circuitIndex];
		LegoRacers::Context* context = m_context->m_context;
		::memcpy(context->m_circuitName, m_circuitEntry->GetName(), sizeof(GolName));

		LegoU8 mask = static_cast<LegoU8>(1 << m_context->m_circuitList.GetEntryIndex(m_circuitEntry));
		for (LegoU32 i = 0; i < sizeOfArray(context->m_raceSlots); i++) {
			LegoRacers::RaceSlot* slot = &context->m_raceSlots[i];
			RaceNameEntry* raceNameEntry = m_circuitEntry->GetRaceNameEntry(i);
			if (raceNameEntry) {
				::memcpy(slot->m_raceName, raceNameEntry->GetName(), sizeof(GolName));
				::memcpy(slot->m_folderName, raceNameEntry->GetFolderName(), sizeof(GolName));
				slot->m_enabled = TRUE;
				slot->m_mirror = raceNameEntry->GetMirror();
			}
			else {
				slot->m_raceName[0] = '\0';
				slot->m_folderName[0] = '\0';
				slot->m_enabled = FALSE;
				slot->m_mirror = 0;
			}
		}

		if (m_context->m_saveSystem.GetGameState().GetUnlockedCircuits() & mask) {
			m_startButton.Enable(5);
			m_sceneOverlay.ClearFlags(2);
		}
		else {
			m_startButton.Disable(5);
			m_backButton.Select(0);
			m_sceneOverlay.SetFlags(2);
		}

		m_previewTimerMs = 0;
		m_previewRaceIndex = 0;
		UpdateRacePreview();
	}
}

// FUNCTION: LEGORACERS 0x0047a250
void CircuitRaceScreen::Navigate()
{
	if (m_transition && m_transition->IsActive()) {
		m_context->m_menuAnimations.Deactivate(m_transition);
		m_transition = NULL;
	}

	if (NavigateModeSwitch()) { // [library:config]
		return;
	}

	if (m_nextMenuId == 2) {
		// [library:config] LegoRacers4K: MULTIPLAYER CIRCUIT RACE returns to the main menu too.
		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowVersus
		);
		m_context->m_menuStack.Pop();
		return;
	}

	// [library:input] LegoRacers4K: in Multiplayer, every player picks at once and the circuit's
	// races run back to back (the race slots were filled when the circuit was picked).
	if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowVersus) {
		m_context->m_context->m_raceMode = LegoRacers::Context::c_raceModeSingle;
		m_context->m_menuStack.Push(0x1e);
		return;
	}

	m_context->m_menuStack.Push(0x13);
}

// FUNCTION: LEGORACERS 0x0047a2b0
void CircuitRaceScreen::UpdateRacePreview()
{
	GolString string;
	GolName frameName;
	GolName driverName;
	driverName[0] = '\0';

	RaceNameEntry* raceNameEntry = m_circuitEntry->GetRaceNameEntry(m_previewRaceIndex);
	if (raceNameEntry) {
		::memcpy(frameName, raceNameEntry->GetThemeName(), sizeof(GolName));
		::memcpy(driverName, raceNameEntry->GetMascotName(), sizeof(GolName));

		GolNameTable* frameNames = &m_sceneWidget.m_definition;
		CutsceneDefinition::Frame* frame;
		if (!frameNames->GetNameEntries()) {
			frame = NULL;
		}
		else {
			frame = static_cast<CutsceneDefinition::Frame*>(frameNames->GetName(frameName));
		}

		if (frame && frame != m_sceneWidget.m_frame) {
			m_sceneWidget.SetFrame(frame);
			m_sceneWidget.m_frame->SetFlags(CutsceneDefinition::Frame::c_flagLoop);
			m_previewTimerMs = 2000;
			ApplyThemeColor(m_previewRaceIndex + m_circuitIndex * 4);
			raceNameEntry->CopyDisplayString(&string);
			m_raceNameLabel.SetString(&string, 0);
		}
	}
	else {
		m_previewTimerMs = 2000;
	}

	if (driverName[0]) {
		SetPreviewDriver(driverName);
	}

	ShowAllRaces();
	m_previewChanged = TRUE;
}

// [library:3d] LegoRacers4K: all of a circuit's races are previewed at once in a 2x2 grid, under
// the champion's circuit name.
void CircuitRaceScreen::ShowAllRaces()
{
	const char* const* c_names = c_circuitNames;
	static GolString s_strings[7];
	static undefined2 s_buffers[7][48];

	if (m_circuitIndex < 7) {
		LegoU32 length = 0;
		for (; c_names[m_circuitIndex][length]; length++) {
			s_buffers[m_circuitIndex][length] = static_cast<LegoU8>(c_names[m_circuitIndex][length]);
		}
		s_buffers[m_circuitIndex][length] = 0;
		s_strings[m_circuitIndex].CopyFromBufSelection(s_buffers[m_circuitIndex], static_cast<undefined2>(length + 1));
		m_raceNameLabel.SetString(&s_strings[m_circuitIndex], 0);
	}

	// Four independent scenes: the main widget plus three more, each with its own cutscene data,
	// champion and animation clock.
	LegoS32 raceCount = 0;
	for (LegoU32 i = 0; i < 4; i++) {
		if (m_circuitEntry->GetRaceNameEntry(i)) {
			raceCount++;
		}
	}

	m_quadActive = m_circuitIndex != 6 && raceCount >= 2 && m_sceneWidget.m_frame;
	for (LegoS32 i = 0; i < 3; i++) {
		if (m_quadActive) {
			m_quadWidgets[i].SetFlags(2);
		}
		else {
			m_quadWidgets[i].ClearFlags(2);
		}
	}

	if (!m_quadActive) {
		return;
	}

	const Rect full = m_sceneWidget.m_viewportRect;
	LegoS32 width = full.m_right - full.m_left;
	LegoS32 height = full.m_bottom - full.m_top;
	const LegoS32 gap = 2;
	for (LegoS32 i = 0; i < 4; i++) {
		RaceNameEntry* entry = m_circuitEntry->GetRaceNameEntry(i);
		MenuSceneScreen::SceneWidget* widget = i == 0 ? &m_sceneWidget : &m_quadWidgets[i - 1];
		if (!entry || !widget->m_frame) {
			continue;
		}

		Rect cell;
		cell.m_left = full.m_left + (i & 1) * ((width + gap) >> 1);
		cell.m_right = cell.m_left + ((width - gap) >> 1);
		cell.m_top = full.m_top + (i >> 1) * ((height + gap) >> 1);
		cell.m_bottom = cell.m_top + ((height - gap) >> 1);

		GolName frameName;
		::memcpy(frameName, entry->GetThemeName(), sizeof(GolName));
		GolNameTable* frameNames = &widget->m_definition;
		CutsceneDefinition::Frame* frame = NULL;
		if (frameNames->GetNameEntries()) {
			frame = static_cast<CutsceneDefinition::Frame*>(frameNames->GetName(frameName));
		}

		if (frame && (i > 0 || frame != widget->m_frame)) {
			widget->SetFrame(frame);
		}
		// Each preview plays its animation through once and then starts again from the top.
		widget->m_frame->ClearFlags(CutsceneDefinition::Frame::c_flagLoop);
		widget->m_frame->SetViewportRect(&cell);
		// Start each preview at a different point of its loop (revisited circuits begin from a clean state).
		widget->m_finished = FALSE;
		widget->m_frame->Rewind();
		widget->m_frame->Play();
		widget->m_player.StopAll();
		if (i > 0) {
			SetQuadDriver(i - 1, entry->GetMascotName());
		}
		widget->m_frame->Update(ChampionStartMs(widget->m_frame, QuadDriver(i), i * 700));
	}
}

// [library:3d] The champion of one of the extra preview scenes (same recipe as SetPreviewDriver).
void CircuitRaceScreen::SetQuadDriver(LegoS32 p_index, const LegoChar* p_name)
{
	MenuSceneScreen::SceneWidget* widget = &m_quadWidgets[p_index];
	GolAnimatedEntity* modelEntity = NULL;
	for (LegoU32 i = 0; !modelEntity && i < widget->m_definition.GetWorldDatabaseCount(); i++) {
		GolWorldDatabase* worldDatabase = widget->m_definition.GetWorldDatabase(i);
		if (worldDatabase->GetAnimatedEntityEntries()) {
			modelEntity = worldDatabase->GetAnimatedEntityByName("guy1");
		}
	}
	if (!modelEntity || !p_name[0]) {
		return;
	}

	GolAnimatedEntity* driver = &m_quadDrivers[p_index];
	LegoChar* name = m_quadNames[p_index];
	if (::strncmp(name, p_name, sizeof(m_quadNames[p_index])) != 0 || !driver->HasModel()) {
		::strncpy(name, p_name, sizeof(m_quadNames[p_index]));

		if (driver->HasModel()) {
			driver->ResetModelState();
			m_context->m_modelBuilder.RefreshMenuResources();
		}
		if (m_quadModels[p_index]) {
			m_golExport->DestroyModel(m_quadModels[p_index]);
			m_quadModels[p_index] = NULL;
		}

		DriverCosmetics cosmetics;
		m_context->m_cosmeticTable.CopyCosmetics(name, &cosmetics);
		m_quadModels[p_index] = m_context->m_modelBuilder.BuildDriverModel(&cosmetics, NULL, 0);
		driver->SetModel(
			m_quadModels[p_index],
			modelEntity->GetSceneNode(0),
			modelEntity->GetModelPart(),
			modelEntity->GetModelDistance(0)
		);
	}

	CutsceneDefinition::Frame* frame = widget->m_frame;
	for (LegoU32 i = 0; i < frame->GetModelEventCount(); i++) {
		CutsceneDefinition::Frame::ModelEvent* model = frame->GetModel(i);
		if (model->GetEntity() == modelEntity) {
			model->SetEntity(driver);
		}
	}
}

// [library:3d] The extra preview scenes and their champions.
void CircuitRaceScreen::CreateQuadWidgets()
{
	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA\\SINGRACE");
	}
	for (LegoS32 i = 0; i < 3; i++) {
		CreateRegion(&m_quadWidgets[i], 6);
		m_quadWidgets[i].m_skippable = FALSE;
		m_quadNames[i][0] = '\0';
		m_quadModels[i] = NULL;
	}
	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA");
	}
}

LegoBool32 CircuitRaceScreen::Destroy()
{
	if (m_initialized) {
		for (LegoS32 i = 0; i < 3; i++) {
			m_quadDrivers[i].ResetModelState();
			if (m_quadModels[i]) {
				m_golExport->DestroyModel(m_quadModels[i]);
				m_quadModels[i] = NULL;
			}
			m_quadNames[i][0] = '\0';
			m_quadWidgets[i].Destroy();
		}
	}

	return SingleRaceSelectBase::Destroy();
}

// FUNCTION: LEGORACERS 0x0047a3f0
LegoBool32 CircuitRaceScreen::Update(undefined4 p_elapsed)
{
	// [library:config] LegoRacers4K: a mode arrow switches screens at once (hover focus clears
	// m_navPending before the base Update sees it).
	if (m_modeSwitchMenuId) {
		Navigate();
		return FALSE;
	}
	UpdateFocusLook(); // [library:input]
	if (m_gridActive) {
		// [library:config] The grid shows still pictures and the lit circuit live: no preview
		// cycling or transitions; the live races start again when they end.
		m_previewChanged = FALSE;
		if (m_liveCell >= 0 && m_quadActive) {
			for (LegoS32 i = 0; i < 4; i++) {
				MenuSceneScreen::SceneWidget* widget = i == 0 ? &m_sceneWidget : &m_quadWidgets[i - 1];
				if (widget->m_frame &&
					(widget->m_finished || (widget->m_frame->GetFlags() & CutsceneDefinition::Frame::c_flagComplete))) {
					widget->m_finished = FALSE;
					widget->m_frame->Rewind();
					widget->m_frame->Play();
					widget->m_frame->Update(ChampionStartMs(widget->m_frame, QuadDriver(i), 0));
					widget->m_player.StopAll();
				}
			}
		}
		return MenuSceneScreen::Update(p_elapsed);
	}

	if (m_transition && !m_transition->IsActive()) {
		m_transition = NULL;
	}

	if (p_elapsed > m_previewTimerMs && m_circuitIndex != 6 && !m_quadActive) {
		m_previewRaceIndex = (m_previewRaceIndex + 1) & 3;
		UpdateRacePreview();
	}
	else {
		m_previewTimerMs -= p_elapsed;
	}

	if (m_previewTimerMs < 250 && !m_context->m_menuAnimations.HasActive() && m_circuitIndex != 6 && !m_quadActive) {
		if (m_transition && m_transition->IsActive()) {
			m_context->m_menuAnimations.Deactivate(m_transition);
			m_transition = NULL;
		}

		GolCamera* rectSource = m_sceneWidget.m_frame->GetActiveCamera();
		m_transition = m_context->m_menuAnimations.Activate(250, FALSE, NULL, rectSource);
	}

	if (m_quadActive) {
		for (LegoS32 i = 0; i < 4; i++) {
			MenuSceneScreen::SceneWidget* widget = i == 0 ? &m_sceneWidget : &m_quadWidgets[i - 1];
			if (widget->m_frame &&
				(widget->m_finished || (widget->m_frame->GetFlags() & CutsceneDefinition::Frame::c_flagComplete))) {
				widget->m_finished = FALSE;
				widget->m_frame->Rewind();
				widget->m_frame->Play();
				widget->m_frame->Update(ChampionStartMs(widget->m_frame, QuadDriver(i), 0));
				widget->m_player.StopAll();
			}
		}
	}

	LegoBool32 result = MenuSceneScreen::Update(p_elapsed);
	if (m_previewChanged && m_quadActive) {
		m_previewChanged = FALSE;
	}
	if (m_previewChanged) {
		if (m_transition && m_transition->IsActive()) {
			m_context->m_menuAnimations.Deactivate(m_transition);
			m_transition = NULL;
		}

		m_sceneWidget.m_frame->Update(0);
		GolCamera* rectSource = m_sceneWidget.m_frame->GetActiveCamera();
		m_transition = m_context->m_menuAnimations.Activate(250, TRUE, NULL, rectSource);
		m_previewChanged = FALSE;
	}

	return result;
}

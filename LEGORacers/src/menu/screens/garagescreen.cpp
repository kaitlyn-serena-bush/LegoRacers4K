#include "menu/screens/garagescreen.h"

#include "audio/soundgroupbinding.h"
#include "camera/golcamera.h"
#include "camera/goltransform.h"
#include "font/golfont.h"
#include "input/inputdevice.h"
#include "menu/menudialog.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreenid.h"
#include "menu/portlayout.h"
#include "menu/screens/carbuildscreen.h"
#include "racer/drivercosmetics.h"
#include "render/gold3drenderdevice.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <miniwin/miniwinapp.h>
#include <string.h>

// [library:config] LegoRacers4K: short names for the Build menu's five options in every language
// (NEW RACER, EDIT RACER, COPY RACER, DELETE RACER, TEST DRIVE), short enough to fit the English
// column at the English text size (Master, 11-30). Latin-1, by save-system language index.
static const char* const c_buildMenuNames[9][5] = {
	{NULL, NULL, NULL, NULL, NULL},
	{"NUEVO", "EDITAR", "COPIAR", "BORRAR", "PRUEBA"},
	{"NOUVEAU", "MODIFIER", "COPIER", "SUPPRIMER", "ESSAI"},
	{"NEU", "BEARBEITEN", "KOPIEREN", "L\xd6SCHEN", "TESTFAHRT"},
	{"NUOVO", "MODIFICA", "COPIA", "CANCELLA", "PROVA"},
	{"NY", "REDIGER", "KOPIER", "SLET", "PR\xd8VEK\xd8R"},
	{"NY", "REDIGERA", "KOPIERA", "RADERA", "PROVK\xd6R"},
	{"NY", "REDIGER", "KOPIER", "SLETT", "PR\xd8VETUR"},
	{"NIEUW", "BEWERKEN", "KOPI\xcbREN", "WISSEN", "TESTRIT"},
};

DECOMP_SIZE_ASSERT(GarageScreen, 0x6410)

// FUNCTION: LEGORACERS 0x0047e2b0
GarageScreen::GarageScreen()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x0047e400
GarageScreen::~GarageScreen()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x0047e530
void GarageScreen::Reset()
{
	m_nextPage = 0;
	m_page = 0;
	m_portCount = 0; // [library:config]
	m_portSelected = 0;
	m_portPage = 0;
	m_portHoverCard = -1;
	m_portHoverPage = -1;
	m_portCapIndex = -1;
	m_portCapWait = 0;
	m_portCapTries = 0;
	m_portCapPending = FALSE;
	m_portLastClickMs = 0;
	m_portLastClickCard = -1;
	m_portScale = 1.0f;
	m_portReady = FALSE;
	for (LegoS32 i = 0; i < c_portMaxRacers; i++) {
		m_portRecords[i] = NULL;
		m_portStills[i] = 0;
	}
	RacerPickScreenBase::Reset();
}

// [library:config] LegoRacers4K: the title is centred, as on the other menus.
static void CenterTitle(MenuWidget* p_title)
{
	Rect rect = *p_title->GetRect();
	LegoS32 width = rect.m_right - rect.m_left;
	rect.m_left = 320 - (width >> 1);
	rect.m_right = rect.m_left + width;
	p_title->SetRect(&rect);
}

// FUNCTION: LEGORACERS 0x0047e550
void GarageScreen::CreateMainButtons()
{
	CreateTextButton(&m_newRacerButton, 0x90, 0x42, 0x28);
	CreateTextButton(&m_editButton, 0x91, 0x42, 0x29);
	CreateTextButton(&m_loadButton, 0x92, 0x42, 0x2a);
	CreateTextButton(&m_deleteButton, 0x93, 0x42, 0x2c);
	CreateTextButton(&m_testDriveButton, 0x94, 0x42, 0x2d);
	CreateTextButton(&m_backButton, 0x3f, 0x43, 3);
	CreateTextLabel(&m_infoLabel, 0x3a, 0x3a, 3);
	m_infoLabel.WrapText(0x14);
}

// FUNCTION: LEGORACERS 0x0047e600
void GarageScreen::CreateEditButtons()
{
	CreateTextButton(&m_editDriverButton, 0x0f, 0x42, 9);
	CreateTextButton(&m_licenseButton, 0x98, 0x42, 0x0a);
	CreateTextButton(&m_editCarButton, 0x11, 0x42, 0x0b);
	HideEditButtons();
}

// FUNCTION: LEGORACERS 0x0047e650
void GarageScreen::CreateWidgets()
{
	CreateImage(&m_photoImage, 0x49, 0x49);
	RacerPickScreenBase::CreateWidgets();
	CreateMainButtons();
	CreateEditButtons();
}

// FUNCTION: LEGORACERS 0x0047e680
LegoBool32 GarageScreen::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	if (!IsMenuMusicPlaying(p_context)) {
		StartMenuMusic(p_context, TRUE, TRUE);
	}

	if (p_context->m_menuStack.GetSize() == 1) {
		p_context->m_menuStack.ResetSize();
		p_context->m_menuStack.Push(c_menuMainMenu);
		p_context->m_menuStack.Push(c_menuGarage);
	}

	undefined4 menuFlowFlags = p_context->m_modelBuilder.GetMenuFlowFlags() &
							   ~(DriverModelBuilder::c_menuFlowNewRacer | DriverModelBuilder::c_menuFlowLoadRacer);
	LegoRacers::Context* context = p_context->m_context;

	undefined4 params[3];
	params[0] = 1;
	params[1] = 1;
	params[2] = 0xffff2;

	p_context->m_modelBuilder.SetMenuFlowFlags(menuFlowFlags);
	context->m_flags &= ~LegoRacers::Context::c_flagReturnToGarage;
	p_context->m_saveSystem.GetActiveRecord().SetSelectedRecord(NULL);

	if (!RacerPickScreenBase::Initialize(p_context, p_createParams, params)) {
		return FALSE;
	}

	// [library:config] LegoRacers4K: a TEST DRIVE from Build Car comes back to Build Car for the
	// racer that drove, found by its name and car (its save slot can move when it is saved).
	if (g_portTestDriveRecord.m_pending) {
		g_portTestDriveRecord.m_pending = FALSE;
		SaveRecordCursor* cursor = &m_recordCursors[0];
		LegoU32 count = cursor->CountRecords(cursor->GetSourceMask());
		SaveRecordList::Record* found = NULL;
		SaveRecordList::Record* sameName = NULL;
		SaveRecordList::Record* record = count ? cursor->Begin(cursor->GetSourceMask()) : NULL;
		for (LegoU32 i = 0; record && i < count; i++) {
			LegoChar name[24];
			::memset(name, 0, sizeof(name));
			record->GetName(name);
			if (::strcmp(name, g_portTestDriveRecord.m_name) == 0) {
				sameName = sameName ? sameName : record;
				if (PortRecordCarHash(record) == g_portTestDriveRecord.m_carHash) {
					found = record;
				}
			}
			record = cursor->SelectNext();
		}
		found = found ? found : sameName;
		if (found) {
			cursor->SeekTo(found);
			SDL_Log("Build menu: back to Build Car for '%s' after the test drive", g_portTestDriveRecord.m_name);
			m_nextMenuId = c_menuCarBuild;
			m_navPending = TRUE;
		}
	}

	SetupLighting();

	// [library:config] LegoRacers4K: the options are centred between the screen edge and the preview, and BACK (ESC)
	// is bottom-left as on every screen.
	{
		MenuTextButton* buttons[] = {
			&m_newRacerButton,
			&m_editButton,
			&m_loadButton,
			&m_deleteButton,
			&m_testDriveButton,
			&m_editDriverButton,
			&m_licenseButton,
			&m_editCarButton
		};
		LegoU32 language = p_context->m_saveSystem.GetLanguageIndex();
		if (language > 0 && language < 9) {
			static GolString s_names[5];
			static undefined2 s_nameBuffers[5][32];
			for (LegoS32 i = 0; i < 5; i++) {
				PortLayout::SetAscii(&s_names[i], s_nameBuffers[i], c_buildMenuNames[language][i]);
				buttons[i]->SetText(&s_names[i]);
			}
		}
		// The option column is centred between the real left screen edge and the preview window.
		LegoS32 columnLeft = 0x7fffffff;
		LegoS32 columnRight = -0x7fffffff;
		for (LegoS32 i = 0; i < 5; i++) { // the main page's five options
			const Rect* r = buttons[i]->GetRect();
			LegoS32 textLeft = r->m_left + buttons[i]->GetImageWidth(); // the text starts after the blank icon
			columnLeft = textLeft < columnLeft ? textLeft : columnLeft;
			columnRight = r->m_right > columnRight ? r->m_right : columnRight;
		}
		LegoS32 space = (-MiniwinGetWideExtra() + m_sceneViews[0].GetFrame()->GetRect()->m_left + 14) /
						2; // 14: the frame art's margin
		// Every language uses the English column: it starts where the English one does, and a
		// longer column is drawn smaller (all options at one size) to end where the English one ends.
		const LegoS32 c_englishHalfWidth = 126; // half the English option column (DELETE RACER)
		LegoS32 shift = space - c_englishHalfWidth - columnLeft;
		// Each page (the main page's first five options, the edit page's last three) gets its own
		// size, so a long name on the hidden page never shrinks the shown one.
		LegoFloat scale[2] = {1.0f, 1.0f};
		for (LegoS32 i = 0; i < 8; i++) {
			PortLayout::MoveBy(buttons[i], shift, 0);
			LegoFloat fit = buttons[i]->FitScaleRight(space + c_englishHalfWidth);
			LegoS32 page = i < 5 ? 0 : 1;
			scale[page] = fit < scale[page] ? fit : scale[page];
		}
		for (LegoS32 i = 0; i < 8; i++) {
			LegoFloat pageScale = scale[i < 5 ? 0 : 1];
			if (pageScale < 1.0f) {
				buttons[i]->SetTextScaleCentered(pageScale, 1.0f);
			}
		}
		Rect rect = *m_backButton.GetRect();
		LegoS32 left = 3 - MiniwinGetWideExtra(); // the screen's real left edge
		rect.m_right += left - rect.m_left;
		rect.m_bottom += 418 - rect.m_top;
		rect.m_left = left;
		rect.m_top = 418;
		m_backButton.SetRect(&rect);
	}
	ShowMainButtons();
	PortArrange(); // [library:config]
	return TRUE;
}

// FUNCTION: LEGORACERS 0x0047e740
void GarageScreen::ShowMainButtons()
{
	m_newRacerButton.SetFlags(2);
	m_editButton.SetFlags(2);
	m_loadButton.SetFlags(2);
	m_deleteButton.SetFlags(2);
	m_testDriveButton.SetFlags(2);
	ActivateNameSelectors(0);
	m_backButton.SetTextByIndex(2);
	m_infoLabel.SetStringByIndex(3, TRUE);
	m_infoLabel.WrapText(0x14);
	CenterTitle(&m_infoLabel); // [library:config]

	if (m_recordCounts[0]) {
		m_editButton.Enable(5);
		m_deleteButton.Enable(5);
		m_testDriveButton.Enable(5);

		if (m_recordCounts[0] == 0xd1) {
			m_newRacerButton.Disable(5);
			m_loadButton.Disable(5);
			m_editButton.Select(4);
		}
		else {
			m_newRacerButton.Enable(5);
			m_loadButton.Enable(5);
			m_newRacerButton.Select(4);
		}

		if (static_cast<LegoS32>(m_recordCounts[0]) > 1) {
			EnableNameSelectors(0);
			SwapSlotModel(0);
			RebuildNameCarousel(0);
		}
		else {
			DisableNameSelectors(0);
			SwapSlotModel(0);
			RebuildNameCarousel(0);
		}
	}
	else {
		m_newRacerButton.Enable(5);
		m_editButton.Disable(5);
		m_loadButton.Disable(5);
		m_deleteButton.Disable(5);
		m_testDriveButton.Disable(5);
		m_newRacerButton.Select(5);
		DisableNameSelectors(0);
		DetachSlotWidgets(0);
		RebuildNameCarousel(0);
	}
	PortShowPage(); // [library:config]
}

// FUNCTION: LEGORACERS 0x0047e900
void GarageScreen::HideMainButtons()
{
	m_newRacerButton.ClearFlags(2);
	m_editButton.ClearFlags(2);
	m_loadButton.ClearFlags(2);
	m_deleteButton.ClearFlags(2);
	m_testDriveButton.ClearFlags(2);
	DisableNameSelectors(0);
}

// FUNCTION: LEGORACERS 0x0047e950
void GarageScreen::ShowEditButtons()
{
	m_editCarButton.SetFlags(2);
	m_editDriverButton.SetFlags(2);
	m_licenseButton.SetFlags(2);
	m_licenseButton.ClearFlags(2); // [library:config] LegoRacers4K: no licence screen (named on the car screen)
	m_editDriverButton.Select(5);
	m_backButton.SetTextByIndex(3);
	m_infoLabel.SetStringByIndex(4, TRUE);
	m_infoLabel.WrapText(0x14);
	CenterTitle(&m_infoLabel); // [library:config]
}

// FUNCTION: LEGORACERS 0x0047e9c0
void GarageScreen::HideEditButtons()
{
	m_editCarButton.ClearFlags(2);
	m_editDriverButton.ClearFlags(2);
	m_licenseButton.ClearFlags(2);
}

// FUNCTION: LEGORACERS 0x0047e9f0
void GarageScreen::RefreshRecordAvailability(MenuGameContext* p_context)
{
	SaveRecordCursor modelState;

	modelState.SetSaveSystem(&p_context->m_saveSystem);
	modelState.Begin(0xffff2);
	m_recordCounts[0] = modelState.CountRecords(0xffff2);
	modelState.Close();
}

// FUNCTION: LEGORACERS 0x0047ea50
void GarageScreen::DeleteSelectedRecord()
{
	SaveRecordList* records = NULL;
	SaveRecordCursor* modelState = &m_recordCursors[0];
	SaveRecordList::Record* record = modelState->GetSelectedRecord();
	SaveRecordList::Record* nextRecord = modelState->SelectNext();

	switch (record->m_recordSource) {
	case 1:
		records = &m_context->m_saveSystem.GetSessionSave();
		break;
	case 2:
		records = &m_context->m_saveSystem.GetMemoryCardSaves()[record->m_saveIndex];
		break;
	}

	records->RemoveRecord(record);
	m_navPending = TRUE;
	m_nextMenuId = c_menuGarage;
	modelState->Begin(modelState->GetSourceMask());

	if (nextRecord != NULL && nextRecord != record) {
		modelState->SeekTo(nextRecord);
	}

	RefreshRecordAvailability(m_context);
	ShowMainButtons();

	if (m_recordCounts[0]) {
		m_deleteButton.Select(5);
	}
}

// FUNCTION: LEGORACERS 0x0047eb20
void GarageScreen::StartTestDrive()
{
	LegoRacers::Context* context = m_context->m_context;
	GolName name;
	::strcpy(name, "test");

	GolNameTable* raceNames = &m_context->m_raceNames;
	RaceNameEntry* raceName = static_cast<RaceNameEntry*>(raceNames->GetName(name));

	context->m_circuitName[0] = '\0';
	context->m_raceMode = LegoRacers::Context::c_raceModeSingle;
	::memcpy(context->m_raceSlots[0].m_folderName, raceName->GetFolderName(), sizeof(GolName));
	::memcpy(context->m_raceSlots[0].m_raceName, raceName->GetName(), sizeof(GolName));
	context->m_raceSlots[0].m_enabled = TRUE;
	context->m_raceSlots[0].m_mirror = raceName->GetMirror();
	context->m_racerCount = 1;
	context->m_flags |= LegoRacers::Context::c_flagReturnToGarage;

	m_context->m_saveSystem.GetActiveRecord().SetSelectedRecordCount(1);
	undefined4 flags = m_context->m_modelBuilder.GetMenuFlowFlags();
	flags &= 0xfffffffd;
	m_context->m_modelBuilder.SetMenuFlowFlags(flags);
	SaveRecordList::Record* record = m_recordCursors[0].GetSelectedRecord();
	m_context->m_saveSystem.GetActiveRecord().SetSelectedRecord(record);
	m_nextMenuId = 0x41;
}

// FUNCTION: LEGORACERS 0x0047ec00
void GarageScreen::Navigate()
{
	switch (m_nextMenuId) {
	case c_menuGarage:
		m_context->m_menuStack.Push(c_menuSaveAll);
		return;
	case c_menuMainMenu:
		m_context->m_saveSystem.GetActiveRecord().SetSelectedRecord(0, NULL);
		m_context->m_saveSystem.GetActiveRecord().SetSelectedRecord(1, NULL);
		m_context->m_menuStack.Pop();
		StopMenuMusic(m_context);
		CommitRecordSelections();
		return;
	case c_menuNewRacer:
		m_context->m_menuStack.Push(c_menuPickMem);
		m_context->m_saveSystem.GetActiveRecord().Initialize(4, 0, 0, NULL);
		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() | DriverModelBuilder::c_menuFlowNewRacer
		);
		CommitRecordSelections();
		return;
	case c_menuEditDriver:
	case c_menuDriverLicense:
	case c_menuEditCar: {
		{
			SaveRecordCursor* modelState = &m_recordCursors[0];
			SaveRecordList::Record* record = modelState->GetSelectedRecord();
			m_context->m_saveSystem.GetActiveRecord().SetSelectedRecord(0, record);
			m_context->m_saveSystem.GetActiveRecord().CopyFrom(modelState->GetSelectedRecord());
			// [library:config] LegoRacers4K: the car is built in one screen (Build Car); the
			// chassis screen before it is skipped.
			m_context->m_menuStack.Push(m_nextMenuId == c_menuEditCar ? c_menuCarBuild : m_nextMenuId);
		}
		break;
	}
	case c_menuCarBuild: { // [library:config] back to Build Car after a test drive from it
		SaveRecordList::Record* record = m_recordCursors[0].GetSelectedRecord();
		if (record) {
			m_context->m_saveSystem.GetActiveRecord().SetSelectedRecord(0, record);
			m_context->m_saveSystem.GetActiveRecord().CopyFrom(record);
			m_context->m_menuStack.Push(c_menuCarBuild);
		}
		return;
	}
	case 0x41:
		m_context->m_menuStack.ResetSize();
		CommitRecordSelections();
		return;
	case c_menuPickMem: {
		m_context->m_menuStack.Push(c_menuPickMem);
		SaveRecordList::Record* record = m_recordCursors[0].GetSelectedRecord();
		m_context->m_saveSystem.GetActiveRecord().SetSelectedRecord(0, record);
		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() | DriverModelBuilder::c_menuFlowLoadRacer
		);
		CommitRecordSelections();
		return;
	}
	default:
		m_context->m_menuStack.Push(m_nextMenuId);
		break;
	}

	CommitRecordSelections();
}

// FUNCTION: LEGORACERS 0x0047ee50
void GarageScreen::OnIconUnfocused(MenuWidget* p_source)
{
	if (p_source == &m_backButton) {
		if (!m_page) {
			m_nextMenuId = c_menuMainMenu;
		}
		else {
			m_nextPage = 0;
		}
	}
	else {
		switch (m_page) {
		case 1:
			if (p_source == &m_editCarButton) {
				m_nextMenuId = c_menuEditCar;
			}
			else if (p_source == &m_editDriverButton) {
				m_nextMenuId = c_menuEditDriver;
			}
			else if (p_source == &m_licenseButton) {
				m_nextMenuId = c_menuDriverLicense;
			}
			break;
		case 0:
			if (p_source == &m_newRacerButton) {
				m_nextMenuId = c_menuNewRacer;
			}
			else if (p_source == &m_editButton) {
				m_nextPage = 1;
			}
			else if (p_source == &m_loadButton) {
				PortCopyRacer(); // [library:config] COPY: a copy of the racer at once (was: from a memory card)
			}
			else if (p_source == &m_editCarButton) {
				m_nextMenuId = c_menuEditCar; // [library:config] the Edit Racer page's choices are here
			}
			else if (p_source == &m_editDriverButton) {
				m_nextMenuId = c_menuEditDriver;
			}
			else if (p_source == &m_deleteButton) {
				CreateTextButton(&m_confirmYesButton, 0x99, 0x46, 0x73);
				CreateTextButton(&m_confirmNoButton, 0x99, 0x45, 0x74);
				// [library:config] DELETE / KEEP, KEEP picked first (a stray Enter keeps the racer).
				static GolString s_deleteText;
				static undefined2 s_deleteBuffer[16];
				static GolString s_keepText;
				static undefined2 s_keepBuffer[16];
				if (m_context->m_saveSystem.GetLanguageIndex() == 0) {
					PortLayout::SetAscii(&s_deleteText, s_deleteBuffer, "DELETE");
					PortLayout::SetAscii(&s_keepText, s_keepBuffer, "KEEP");
					m_confirmYesButton.SetText(&s_deleteText);
					m_confirmNoButton.SetText(&s_keepText);
				}
				ShowConfirmDialog(&m_confirmYesButton, &m_confirmNoButton, 0x76);
				m_confirmNoButton.Select(4);
			}
			else if (p_source == &m_testDriveButton) {
				StartTestDrive();
			}
			else if (p_source == &m_confirmYesButton) {
				DeleteSelectedRecord();
				m_dialog->DismissTop();
			}
			else if (p_source == &m_confirmNoButton) {
				m_dialog->DismissTop();
			}
			break;
		}
	}

	if (m_nextMenuId != 0xffff) {
		m_navPending = TRUE;
		m_driverEntities[0].SetFlags(m_driverEntities[0].GetFlags() & ~0x10000);
	}

	m_clickedWidget = p_source;
}

// FUNCTION: LEGORACERS 0x0047efe0
void GarageScreen::ApplyPageChange()
{
	switch (m_page) {
	case 0:
		HideMainButtons();
		break;
	case 1:
		HideEditButtons();
		break;
	}

	m_page = m_nextPage;

	switch (m_page) {
	case 1:
		ShowEditButtons();
		break;
	case 0:
		ShowMainButtons();
		break;
	}
}

// FUNCTION: LEGORACERS 0x0047f030
LegoBool32 GarageScreen::Update(undefined4 p_elapsed)
{
	if (m_nextPage != m_page && !(m_clickedWidget->GetAnimFlags() & 1)) {
		ApplyPageChange();
	}

	// [library:config] LegoRacers4K: COPY keeps its own label (it used to switch between load and
	// copy by the racer's memory card); the card pictures are taken a racer at a time.
	PortUpdateCapture();

	return RacerModelScreenBase::Update(p_elapsed);
}

// [library:config] LegoRacers4K: the Build Menu's racer grid (see garagescreen.h). Layout in the
// 852 x 480 mock-up's units (narrower screens scale it down).
namespace
{
const LegoU32 c_grey = 0xff9a9a9a;
const LegoU32 c_white = 0xffffffff;
const LegoU32 c_cellFill = 0x59000028;
const LegoS32 c_cardLeft = 24;
const LegoS32 c_cardTop = 70;
const LegoS32 c_cardW = 118;
const LegoS32 c_cardH = 84;
const LegoS32 c_cardGapX = 10;
const LegoS32 c_cardGapY = 30; // room for the name under each card

LegoBool32 Inside(const Rect& p_rect, LegoS32 p_x, LegoS32 p_y)
{
	return p_x >= p_rect.m_left && p_x < p_rect.m_right && p_y >= p_rect.m_top && p_y < p_rect.m_bottom;
}

void Fill(const Rect& p_rect, LegoU32 p_color)
{
	MiniwinStill_Fill(
		static_cast<LegoFloat>(p_rect.m_left),
		static_cast<LegoFloat>(p_rect.m_top),
		static_cast<LegoFloat>(p_rect.m_right),
		static_cast<LegoFloat>(p_rect.m_bottom),
		p_color
	);
}

void Frame(const Rect& p_rect, LegoFloat p_width, LegoU32 p_color)
{
	LegoFloat l = static_cast<LegoFloat>(p_rect.m_left);
	LegoFloat t = static_cast<LegoFloat>(p_rect.m_top);
	LegoFloat r = static_cast<LegoFloat>(p_rect.m_right);
	LegoFloat b = static_cast<LegoFloat>(p_rect.m_bottom);
	MiniwinStill_Fill(l, t, r, t + p_width, p_color);
	MiniwinStill_Fill(l, b - p_width, r, b, p_color);
	MiniwinStill_Fill(l, t + p_width, l + p_width, b - p_width, p_color);
	MiniwinStill_Fill(r - p_width, t + p_width, r, b - p_width, p_color);
}

void Arrow(const Rect& p_rect, LegoS32 p_dir, LegoU32 p_color)
{
	LegoFloat cx = static_cast<LegoFloat>(p_rect.m_left + p_rect.m_right) * 0.5f;
	LegoFloat cy = static_cast<LegoFloat>(p_rect.m_top + p_rect.m_bottom) * 0.5f;
	LegoFloat h = static_cast<LegoFloat>(p_rect.m_bottom - p_rect.m_top) * 0.3f;
	LegoFloat w = h * 0.85f;
	const LegoS32 c_steps = 12;
	for (LegoS32 i = 0; i < c_steps; i++) {
		LegoFloat f0 = static_cast<LegoFloat>(i) / c_steps;
		LegoFloat f1 = static_cast<LegoFloat>(i + 1) / c_steps;
		LegoFloat half = h * (1.0f - (f0 + f1) * 0.5f);
		LegoFloat x0 = p_dir > 0 ? cx - w + 2.0f * w * f0 : cx + w - 2.0f * w * f1;
		LegoFloat x1 = p_dir > 0 ? cx - w + 2.0f * w * f1 : cx + w - 2.0f * w * f0;
		MiniwinStill_Fill(x0, cy - half, x1, cy + half, p_color);
	}
}

// Centres a text button's words on p_centerX with their middle at p_middleY.
void PlaceWord(MenuTextButton* p_button, LegoS32 p_centerX, LegoS32 p_middleY)
{
	const Rect* r = p_button->GetRect();
	const Rect* label = p_button->GetLabelRect();
	LegoS32 textLeft = r->m_left + label->m_left;
	LegoS32 textRight = r->m_left + label->m_right;
	LegoS32 middle = (r->m_top + r->m_bottom) >> 1;
	PortLayout::MoveBy(p_button, p_centerX - ((textLeft + textRight) >> 1), p_middleY - middle);
}
} // namespace

void GarageScreen::PortArrange()
{
	LegoS32 extra = MiniwinGetWideExtra();
	LegoS32 left = -extra; // [library:config] wider than the 852-wide layout (21:9): centred below
	LegoFloat s = static_cast<LegoFloat>(640 + 2 * extra) / 852.0f;
	if (s > 1.0f) {
		s = 1.0f;
	}
	m_portScale = s;
	LegoFloat top = (480.0f - 480.0f * s) * 0.5f;
	// Ultrawide: the layout keeps its size and is centred; BACK (ESC) stays in the real corner.
	left += static_cast<LegoS32>((static_cast<LegoFloat>(640 + 2 * extra) - 852.0f * s) * 0.5f) & ~1;
	auto X = [left, s](LegoFloat p_x) { return left + static_cast<LegoS32>(p_x * s + 0.5f); };
	auto Y = [top, s](LegoFloat p_y) { return static_cast<LegoS32>(top + p_y * s + 0.5f); };
	auto R = [&](LegoFloat p_l, LegoFloat p_t, LegoFloat p_w, LegoFloat p_h) {
		Rect rect;
		rect.m_left = X(p_l);
		rect.m_top = Y(p_t);
		rect.m_right = X(p_l + p_w);
		rect.m_bottom = Y(p_t + p_h);
		return rect;
	};
	for (LegoS32 i = 0; i < c_portCards; i++) {
		m_portCards[i] =
			R(static_cast<LegoFloat>(c_cardLeft + (i % 3) * (c_cardW + c_cardGapX)),
			  static_cast<LegoFloat>(c_cardTop + (i / 3) * (c_cardH + c_cardGapY)),
			  c_cardW,
			  c_cardH);
	}
	LegoFloat gridMiddle = c_cardLeft + (3 * c_cardW + 2 * c_cardGapX) * 0.5f;
	LegoFloat gridBottom = static_cast<LegoFloat>(c_cardTop + 3 * (c_cardH + c_cardGapY) - 6);
	m_portPageRects[0] = R(gridMiddle - 62, gridBottom, 28, 28);
	m_portPageRects[1] = R(gridMiddle + 34, gridBottom, 28, 28);

	// The preview, right of the grid, its name over it (drawn) and its actions under it.
	MenuFramedSceneView* view = &m_sceneViews[0];
	MenuWidget* frame = view->GetFrame();
	Rect frameRect = *frame->GetGlobalRect();
	Rect viewRect = *view->GetGlobalRect();
	LegoFloat oldAspect = view->GetCamera() ? view->GetCamera()->m_aspectRatio : 1.0f;
	LegoS32 borderW = (frameRect.m_right - frameRect.m_left) - (viewRect.m_right - viewRect.m_left);
	LegoS32 borderH = (frameRect.m_bottom - frameRect.m_top) - (viewRect.m_bottom - viewRect.m_top);
	LegoS32 viewW = X(806) - X(474) - borderW;
	LegoS32 viewH = Y(340) - Y(104) - borderH;
	Rect newFrame = *frame->GetRect();
	newFrame.m_right = newFrame.m_left + viewW + borderW;
	newFrame.m_bottom = newFrame.m_top + viewH + borderH;
	frame->SetRect(&newFrame);
	PortLayout::MoveBy(frame, X(474) - newFrame.m_left, Y(104) - newFrame.m_top);
	Rect sceneRect = *view->GetRect();
	sceneRect.m_right = sceneRect.m_left + viewW;
	sceneRect.m_bottom = sceneRect.m_top + viewH;
	view->SetRect(&sceneRect);
	PortLayout::FitCamera(view); // the whole frame, widescreen sides too
	// The racer and car sat right of centre (the hand and light reached the frame's edge): the
	// camera moves sideways to centre them.
	if (GolCamera* camera = view->GetCamera()) {
		GolTransformBase* transform = camera->m_transform;
		GolVec3 side;
		GolVec3 position;
		transform->GetUp(&side);
		transform->GetPosition(&position);
		const LegoFloat d = 1.0f; // measured: car and racer centred
		position.m_x += side.m_x * d;
		position.m_y += side.m_y * d;
		position.m_z += side.m_z * d;
		transform->SetPosition(&position);
		camera->m_flags |= GolCamera::c_flagViewDirty;
	}
	(void) oldAspect;

	// The words: the picked racer's actions under the preview; NEW RACER inside the first card.
	static GolString s_texts[3];
	static undefined2 s_buffers[3][24];
	if (m_context->m_saveSystem.GetLanguageIndex() == 0) {
		PortLayout::SetAscii(&s_texts[0], s_buffers[0], "COPY");
		PortLayout::SetAscii(&s_texts[1], s_buffers[1], "DELETE");
		m_loadButton.SetText(&s_texts[0]);
		m_deleteButton.SetText(&s_texts[1]);
	}
	// Two rows under the preview, each centred on it with even gaps: BUILD DRIVER, BUILD CAR; then
	// TEST DRIVE, COPY, DELETE.
	MenuTextButton* rows[2][3] = {
		{&m_editDriverButton, &m_editCarButton, NULL},
		{&m_testDriveButton, &m_loadButton, &m_deleteButton}
	};
	const Rect* previewFrame = frame->GetGlobalRect();
	LegoS32 centre = (previewFrame->m_left + previewFrame->m_right) >> 1;
	LegoS32 rowGap = X(30) - X(0);
	for (LegoS32 r = 0; r < 2; r++) {
		LegoS32 total = 0;
		LegoS32 n = 0;
		for (LegoS32 i = 0; i < 3 && rows[r][i]; i++, n++) {
			rows[r][i]->SetTextScaleCentered(0.6f * s / 0.75f > 0.7f ? 0.7f : 0.6f * s / 0.75f, 1.0f);
			const Rect* label = rows[r][i]->GetLabelRect();
			total += label->m_right - label->m_left;
		}
		total += rowGap * (n - 1);
		LegoS32 x = centre - total / 2;
		LegoS32 y = previewFrame->m_bottom + Y(26) - Y(0) + r * (Y(32) - Y(0));
		for (LegoS32 i = 0; i < n; i++) {
			const Rect* label = rows[r][i]->GetLabelRect();
			LegoS32 w = label->m_right - label->m_left;
			PlaceWord(rows[r][i], x + w / 2, y);
			x += w + rowGap;
		}
	}
	m_newRacerButton.SetTextScaleCentered(0.55f * s, 1.0f);
	const Rect& first = m_portCards[0];
	PlaceWord(&m_newRacerButton, (first.m_left + first.m_right) >> 1, (first.m_top + first.m_bottom) >> 1);
	m_portReady = TRUE;
	PortBuildList();
	PortShowPage();
}

// Every racer, in the order the old ◀ ▶ picker stepped through them; the picked one stays picked.
void GarageScreen::PortBuildList()
{
	SaveRecordCursor* cursor = &m_recordCursors[0];
	SaveRecordList::Record* current = cursor->GetSelectedRecord();
	m_portCount = 0;
	LegoU32 count = cursor->CountRecords(cursor->GetSourceMask());
	SaveRecordList::Record* record = count ? cursor->Begin(cursor->GetSourceMask()) : NULL;
	for (LegoU32 i = 0; record && i < count && m_portCount < c_portMaxRacers; i++) {
		LegoBool32 seen = FALSE;
		for (LegoS32 k = 0; k < m_portCount; k++) {
			seen = seen || m_portRecords[k] == record;
		}
		if (seen) {
			break;
		}
		if (m_portStills[m_portCount]) {
			MiniwinStill_Release(m_portStills[m_portCount]);
			m_portStills[m_portCount] = 0;
		}
		m_portRecords[m_portCount++] = record;
		record = cursor->SelectNext();
	}
	m_portSelected = 0;
	for (LegoS32 k = 0; k < m_portCount; k++) {
		if (m_portRecords[k] == current) {
			m_portSelected = k;
		}
	}
	if (current) {
		cursor->SeekTo(current);
	}
	m_portPage = m_portSelected / c_portRacersPerPage;
	m_portCapIndex = -1;
	m_portCapPending = FALSE;
	SDL_Log("Build menu: %d racers", static_cast<int>(m_portCount));
}

// The grid's look: the Edit Racer page and the ◀ name ▶ picker are not used.
void GarageScreen::PortShowPage()
{
	if (!m_portReady) {
		return;
	}
	m_editButton.ClearFlags(2);
	m_editButton.Disable(5); // not in the keys' focus order either
	m_licenseButton.ClearFlags(2);
	m_licenseButton.Disable(5);
	m_nameCarousels[0].ClearFlags(2);
	m_nameSelectors[0].ClearFlags(2);
	MenuTextButton* words[7] = {
		&m_newRacerButton,
		&m_editDriverButton,
		&m_editCarButton,
		&m_testDriveButton,
		&m_loadButton,
		&m_deleteButton,
		&m_backButton
	};
	for (LegoS32 i = 1; i < 7; i++) {
		if (words[i]->GetStateFlags() & MenuIcon::c_flagSelected) {
			words[i]->Deselect(4);
		}
	}
	m_newRacerButton.Select(4); // NEW RACER has the keys first
	MenuTextButton* actions[5] =
		{&m_editDriverButton, &m_editCarButton, &m_testDriveButton, &m_loadButton, &m_deleteButton};
	for (LegoS32 i = 0; i < 5; i++) {
		if (m_recordCounts[0]) {
			actions[i]->SetFlags(2);
			actions[i]->Enable(5);
		}
		else {
			actions[i]->ClearFlags(2);
		}
	}
}

void GarageScreen::PortSelectRacer(LegoS32 p_index)
{
	if (p_index < 0 || p_index >= m_portCount) {
		return;
	}
	m_portSelected = p_index;
	m_portPage = p_index / c_portRacersPerPage;
	if (m_portCapIndex < 0) {
		m_recordCursors[0].SeekTo(m_portRecords[p_index]);
		SwapSlotModel(0);
	}
	m_soundGroupBinding->PlaySoundByIndex(0x10);
}

// COPY: the racer again in the same save, named "NAME 2" (or 3...), picked at once.
void GarageScreen::PortCopyRacer()
{
	SaveRecordList::Record* record = m_recordCursors[0].GetSelectedRecord();
	if (!record) {
		return;
	}
	SaveRecordList* records = NULL;
	switch (record->m_recordSource) {
	case 1:
		records = &m_context->m_saveSystem.GetSessionSave();
		break;
	case 2:
		records = &m_context->m_saveSystem.GetMemoryCardSaves()[record->m_saveIndex];
		break;
	}
	if (!records || records->GetAvailableRecordCount() <= 0) {
		m_soundGroupBinding->PlaySoundByIndex(18);
		return;
	}
	SaveRecordList::Record* copy = records->AllocateRecordCopy(record);
	if (!copy) {
		m_soundGroupBinding->PlaySoundByIndex(18);
		return;
	}
	LegoChar name[24];
	::memset(name, 0, sizeof(name));
	record->GetName(name);
	LegoS32 length = static_cast<LegoS32>(::strlen(name));
	// "ZOOM" becomes "ZOOM 2"; "ZOOM 2" becomes "ZOOM 3".
	LegoS32 number = 2;
	if (length >= 2 && name[length - 2] == ' ' && name[length - 1] >= '2' && name[length - 1] <= '8') {
		number = name[length - 1] - '0' + 1;
		length -= 2;
	}
	if (length > 12) {
		length = 12;
	}
	name[length] = '\0';
	LegoChar copyName[24];
	SDL_snprintf(copyName, sizeof(copyName), "%s %d", name, static_cast<int>(number));
	static GolString s_copyName;
	static undefined2 s_copyBuffer[24];
	PortLayout::SetAscii(&s_copyName, s_copyBuffer, copyName);
	copy->SetName(&s_copyName);
	copy->MarkDirty();
	SDL_Log("Build menu: copied %s as %s", name, copyName);

	// As after DELETE: the screen comes back (saving on the way) with the copy picked.
	m_recordCursors[0].Begin(m_recordCursors[0].GetSourceMask());
	m_recordCursors[0].SeekTo(copy);
	RefreshRecordAvailability(m_context);
	m_nextMenuId = c_menuGarage;
	m_navPending = TRUE;
}

void GarageScreen::PortStillName(LegoS32 p_index, LegoChar* p_out, LegoS32 p_size)
{
	// The racer's look (car, chassis, driver) names the picture, so a changed racer gets a new one.
	SaveRecordList::Record* record = m_portRecords[p_index];
	LegoU8 car[0x202];
	::memset(car, 0, sizeof(car));
	record->CopyCarData(car);
	DriverCosmetics cosmetics;
	record->GetCosmetics(&cosmetics);
	GolName chassis;
	record->GetChassisName(chassis);
	LegoU32 hash = 2166136261u;
	auto mix = [&hash](const void* p_data, LegoS32 p_size) {
		const LegoU8* bytes = static_cast<const LegoU8*>(p_data);
		for (LegoS32 i = 0; i < p_size; i++) {
			hash = (hash ^ bytes[i]) * 16777619u;
		}
	};
	mix(car, sizeof(car));
	mix(&cosmetics, sizeof(cosmetics));
	mix(chassis, sizeof(chassis));
	SDL_snprintf(p_out, p_size, "racerd%08x", static_cast<unsigned int>(hash));
}

// One racer's picture at a time: it is put in the preview, the preview is read back after a few
// frames, and the picked racer comes back when all are done.
void GarageScreen::PortUpdateCapture()
{
	if (!m_portReady || m_navPending || m_dialog->GetOpenCount() > 0) {
		return;
	}
	const Rect* view = m_sceneViews[0].GetGlobalRect();
	if (m_portCapIndex >= 0) {
		LegoS32* id = &m_portStills[m_portCapIndex];
		if (!m_portCapPending) {
			if (m_portCapWait-- > 0) {
				return;
			}
			LegoChar name[32];
			PortStillName(m_portCapIndex, name, sizeof(name));
			*id = MiniwinStill_CaptureNamed(
				name,
				static_cast<LegoFloat>(view->m_left),
				static_cast<LegoFloat>(view->m_top),
				static_cast<LegoFloat>(view->m_right - view->m_left),
				static_cast<LegoFloat>(view->m_bottom - view->m_top)
			);
			m_portCapPending = TRUE;
			m_portCapTries = 0;
			return;
		}
		if (!MiniwinStill_Ready(*id) && ++m_portCapTries <= 30) {
			return;
		}
		m_portCapIndex = -1;
		m_portCapPending = FALSE;
	}
	for (LegoS32 i = 0; i < m_portCount; i++) {
		LegoS32* id = &m_portStills[i];
		if (*id && MiniwinStill_Ready(*id)) {
			continue;
		}
		if (*id) {
			MiniwinStill_Release(*id);
			*id = 0;
		}
		LegoChar name[32];
		PortStillName(i, name, sizeof(name));
		*id = MiniwinStill_Load(
			name,
			static_cast<LegoFloat>(m_portCards[1].m_right - m_portCards[1].m_left),
			static_cast<LegoFloat>(m_portCards[1].m_bottom - m_portCards[1].m_top)
		);
		if (*id && MiniwinStill_Ready(*id)) {
			continue;
		}
		if (*id) {
			MiniwinStill_Release(*id);
			*id = 0;
		}
		m_portCapIndex = i;
		m_portCapWait = 8; // the racer's models and textures arrive and its animation starts
		m_portCapPending = FALSE;
		m_recordCursors[0].SeekTo(m_portRecords[i]);
		SwapSlotModel(0);
		return;
	}
	// All pictures there: the picked racer back in the preview.
	if (m_portCount > 0 && m_recordCursors[0].GetSelectedRecord() != m_portRecords[m_portSelected]) {
		m_recordCursors[0].SeekTo(m_portRecords[m_portSelected]);
		SwapSlotModel(0);
	}
}

LegoS32 GarageScreen::PortCardAt(LegoS32 p_x, LegoS32 p_y)
{
	for (LegoS32 i = 0; i < c_portCards; i++) {
		if (Inside(m_portCards[i], p_x, p_y)) {
			if (i == 0) {
				return 0;
			}
			LegoS32 racer = m_portPage * c_portRacersPerPage + i - 1;
			return racer < m_portCount ? i : -1;
		}
	}
	return -1;
}

// Clicks on the cards and page arrows; left / right step through the racers.
LegoBool32 GarageScreen::HandleKeyDown(
	MenuWidget* p_source,
	InputEventQueue::Event* p_event,
	undefined4 p_x,
	undefined4 p_y
)
{
	if (m_portReady && !m_navPending && m_page == 0 && m_dialog->GetOpenCount() == 0 && !p_event->m_isRepeat) {
		LegoU32 key = p_event->m_keyCode;
		if (key == InputDevice::c_sourceMouse) {
			LegoS32 x = static_cast<LegoS32>(p_x);
			LegoS32 y = static_cast<LegoS32>(p_y);
			LegoS32 card = PortCardAt(x, y);
			if (card > 0) {
				LegoS32 racer = m_portPage * c_portRacersPerPage + card - 1;
				LegoU32 now = static_cast<LegoU32>(SDL_GetTicks());
				LegoBool32 twice = card == m_portLastClickCard && now - m_portLastClickMs < 400;
				m_portLastClickCard = card;
				m_portLastClickMs = now;
				PortSelectRacer(racer);
				if (twice) {
					m_editCarButton.PlayPressSound();  // [library:audio] a press without the button's own release
					OnIconUnfocused(&m_editCarButton); // a double click opens Build Car
				}
				return TRUE;
			}
			LegoS32 pages = (m_portCount + c_portRacersPerPage - 1) / c_portRacersPerPage;
			for (LegoS32 i = 0; i < 2 && pages > 1; i++) {
				if (Inside(m_portPageRects[i], x, y)) {
					m_portPage = (m_portPage + (i ? 1 : pages - 1)) % pages;
					// [library:audio] Master, 12-01: no camera sound in the garage.
					return TRUE;
				}
			}
		}
		// Up / down: through the words in reading order (NEW RACER, the actions, BACK).
		LegoS32 move = 0;
		switch (key) {
		case InputDevice::c_sourceKeyboard | 0xd0:
		case InputDevice::c_sourceJoystickButton | 0x8:
		case InputDevice::c_sourceJoystickAxisButton | 0x2:
			move = 1;
			break;
		case InputDevice::c_sourceKeyboard | 0xc8:
		case InputDevice::c_sourceJoystickButton | 0x6:
		case InputDevice::c_sourceJoystickAxisButton | 0x3:
			move = -1;
			break;
		}
		if (move) {
			MenuTextButton* order[7] = {
				&m_newRacerButton,
				&m_editDriverButton,
				&m_editCarButton,
				&m_testDriveButton,
				&m_loadButton,
				&m_deleteButton,
				&m_backButton
			};
			LegoS32 count = m_portCount > 0 ? 7 : 1;
			LegoS32 current = -1;
			for (LegoS32 i = 0; i < 7; i++) {
				if (order[i]->GetStateFlags() & MenuIcon::c_flagSelected) {
					current = i;
				}
			}
			LegoS32 next = current < 0 ? 0 : current + move;
			if (count == 1) {
				next = current == 0 ? 6 : 0; // NEW RACER and BACK only
			}
			else {
				next = (next + 7) % 7;
			}
			if (current >= 0) {
				order[current]->Deselect(4);
			}
			order[next]->Select(4);
			// [library:audio] Master, 12-01: no camera sound in the garage.
			return TRUE;
		}

		LegoS32 step = 0;
		switch (key) {
		case InputDevice::c_sourceKeyboard | 0xcd:
		case InputDevice::c_sourceJoystickButton | 0x7:
		case InputDevice::c_sourceJoystickButton | 0xa:
		case InputDevice::c_sourceJoystickAxisButton | 0x0:
			step = 1;
			break;
		case InputDevice::c_sourceKeyboard | 0xcb:
		case InputDevice::c_sourceJoystickButton | 0x9:
		case InputDevice::c_sourceJoystickButton | 0xb:
		case InputDevice::c_sourceJoystickAxisButton | 0x1:
			step = -1;
			break;
		}
		if (step && m_portCount > 0) {
			PortSelectRacer((m_portSelected + step + m_portCount) % m_portCount);
			return TRUE;
		}
	}
	return RacerPickScreenBase::HandleKeyDown(p_source, p_event, p_x, p_y);
}

LegoBool32 GarageScreen::Draw(Rect* p_arg1, Rect* p_arg2)
{
	LegoBool32 result = RacerPickScreenBase::Draw(p_arg1, p_arg2);
	if (!m_initialized || !m_portReady || m_page != 0) {
		return result;
	}
	LegoFloat s = m_portScale;
	m_portHoverCard = -1;
	m_portHoverPage = -1;
	if (m_cursor && m_cursor->IsCursorEnabled()) {
		LegoS32 x = m_cursor->m_cursorX + m_cursor->m_originX;
		LegoS32 y = m_cursor->m_cursorY + m_cursor->m_originY;
		m_portHoverCard = PortCardAt(x, y);
		for (LegoS32 i = 0; i < 2; i++) {
			if (Inside(m_portPageRects[i], x, y)) {
				m_portHoverPage = i;
			}
		}
	}
	GolFont* font = m_renderer->FindFontByName("font_ths");
	auto text = [&](const LegoChar* p_text, LegoS32 p_centerX, LegoS32 p_middleY, LegoFloat p_size, LegoU32 p_color) {
		if (!font) {
			return;
		}
		LegoS32 width;
		LegoS32 height;
		font->MeasureString(p_text, &width, &height);
		if (height <= 0) {
			return;
		}
		LegoFloat scale = p_size * s / static_cast<LegoFloat>(height);
		LegoS32 x = p_centerX - static_cast<LegoS32>(static_cast<LegoFloat>(width) * scale * 0.5f);
		LegoS32 y = p_middleY - static_cast<LegoS32>(static_cast<LegoFloat>(height) * scale * 0.5f);
		font->SetColor(p_color);
		m_renderer->DrawCString(p_text, font, x, y, scale, scale, NULL, 0);
	};

	// NEW RACER: its words are a button inside the first card.
	Frame(m_portCards[0], (m_portHoverCard == 0 ? 2.0f : 1.2f) * s, m_portHoverCard == 0 ? c_white : c_grey);
	for (LegoS32 i = 1; i < c_portCards; i++) {
		LegoS32 racer = m_portPage * c_portRacersPerPage + i - 1;
		if (racer >= m_portCount) {
			continue;
		}
		const Rect& rect = m_portCards[i];
		LegoBool32 on = racer == m_portSelected;
		LegoBool32 hover = i == m_portHoverCard;
		Fill(rect, c_cellFill);
		LegoS32 id = m_portStills[racer];
		if (id && MiniwinStill_Ready(id)) {
			MiniwinStill_Draw(
				id,
				static_cast<LegoFloat>(rect.m_left),
				static_cast<LegoFloat>(rect.m_top),
				static_cast<LegoFloat>(rect.m_right),
				static_cast<LegoFloat>(rect.m_bottom),
				false
			);
		}
		Frame(rect, on ? 3.0f * s : (hover ? 2.0f * s : 1.2f * s), on || hover ? c_white : c_grey);
		LegoChar name[24];
		::memset(name, 0, sizeof(name));
		m_portRecords[racer]->GetName(name);
		text(
			name,
			(rect.m_left + rect.m_right) >> 1,
			rect.m_bottom + static_cast<LegoS32>(13.0f * s),
			13.0f,
			on || hover ? c_white : c_grey
		);
	}
	LegoS32 pages = (m_portCount + c_portRacersPerPage - 1) / c_portRacersPerPage;
	if (pages > 1) {
		Arrow(m_portPageRects[0], -1, m_portHoverPage == 0 ? c_white : c_grey);
		Arrow(m_portPageRects[1], 1, m_portHoverPage == 1 ? c_white : c_grey);
		LegoChar label[16];
		SDL_snprintf(label, sizeof(label), "%d / %d", static_cast<int>(m_portPage + 1), static_cast<int>(pages));
		const Rect& a = m_portPageRects[0];
		const Rect& b = m_portPageRects[1];
		text(label, (a.m_right + b.m_left) >> 1, (a.m_top + a.m_bottom) >> 1, 15.0f, c_white);
	}

	// The picked racer's name over the preview.
	if (m_portCount > 0 && m_portSelected < m_portCount) {
		LegoChar name[24];
		::memset(name, 0, sizeof(name));
		m_portRecords[m_portSelected]->GetName(name);
		const Rect* frame = m_sceneViews[0].GetFrame()->GetGlobalRect();
		text(
			name,
			(frame->m_left + frame->m_right) >> 1,
			frame->m_top - static_cast<LegoS32>(16.0f * s),
			22.0f,
			c_white
		);
	}
	return result;
}

LegoBool32 GarageScreen::Destroy()
{
	for (LegoS32 i = 0; i < c_portMaxRacers; i++) {
		if (m_portStills[i]) {
			MiniwinStill_Release(m_portStills[i]);
			m_portStills[i] = 0;
		}
	}
	m_portReady = FALSE;
	return RacerPickScreenBase::Destroy();
}

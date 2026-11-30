#include "menu/screens/mainmenuscreen.h"

#include "app/coopcontrols.h"
#include "audio/soundgroupbinding.h"
#include "input/inputmanager.h"
#include "menu/menudialog.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreencreateparams.h"

#include <miniwin/hdtexture.h>
#include <miniwin/miniwinapp.h>
#include <string.h>

DECOMP_SIZE_ASSERT(MainMenuScreen, 0x2450)

// GLOBAL: LEGORACERS 0x004c214c
// [library:config] LegoRacers4K: short one-line names for the five main menu entries in every
// language (BUILD, SINGLE PLAYER, MULTIPLAYER, OPTIONS, QUIT), short enough to fit at the English
// text size, so every language keeps the English layout (Master, 11-30). Latin-1, by save-system
// language index (0 English is set below).
static const char* const c_mainMenuNames[9][5] = {
	{NULL, NULL, NULL, NULL, NULL},
	{"MONTAJE", "UN JUGADOR", "MULTIJUGADOR", "OPCIONES", "SALIR"},
	{"CONSTRUIRE", "UN JOUEUR", "MULTIJOUEUR", "OPTIONS", "QUITTER"},
	{"BAUEN", "EIN SPIELER", "MEHRSPIELER", "OPTIONEN", "BEENDEN"},
	{"COSTRUISCI", "UN GIOCATORE", "MULTIPLAYER", "OPZIONI", "ESCI"},
	{"BYG", "EN SPILLER", "FLERSPILLER", "VALG", "AFSLUT"},
	{"BYGG", "EN SPELARE", "FLERSPELARE", "ALTERNATIV", "AVSLUTA"},
	{"BYGG", "EN SPILLER", "FLERSPILLER", "VALG", "AVSLUTT"},
	{"BOUWEN", "EEN SPELER", "MULTIPLAYER", "OPTIES", "AFSLUITEN"},
};

static void SetLatin1Text(MenuTextButton* p_button, GolString* p_string, undefined2* p_buffer, const char* p_text)
{
	LegoS32 length = 0;
	for (; p_text[length] && length < 31; length++) {
		p_buffer[length] = static_cast<LegoU8>(p_text[length]);
	}
	p_buffer[length] = 0;
	p_string->CopyFromBufSelection(p_buffer, static_cast<undefined2>(length + 1));
	p_button->SetText(p_string);
}

static LegoU8 g_menuDriverCosmeticIds[] = {0x13, 0x12, 0x16, 0x15, 0x14, 0x17, 0, 0};

// FUNCTION: LEGORACERS 0x00480b70
MainMenuScreen::MainMenuScreen()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x00480cd0
MainMenuScreen::~MainMenuScreen()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x00480e10
void MainMenuScreen::Reset()
{
	m_idleTimeoutMs = 60000;
	m_idleAnimTimerMs = 30000;
	m_cheatKeyMask = 0;
	m_driverEntity = NULL;
	MenuGameScreen::Reset();
}

// FUNCTION: LEGORACERS 0x00480e40
void MainMenuScreen::CreateDriverScene()
{
	MainMenuModelSlot::CreateParams params;
	GolVec3 vector0;
	GolVec3 vector1;
	GolD3DRenderDevice* renderer;

	CreateSceneView(&m_sceneView, 0, 0xd0);

	renderer = m_renderer;
	::memset(&params, 0, sizeof(params));
	params.m_golExport = m_golExport;
	params.m_modelBuilder = &m_context->m_modelBuilder;
	params.m_sceneView = &m_sceneView;
	params.m_renderer = renderer;
	params.m_position.m_x = 18.18122864f;
	params.m_position.m_y = -10.62275887f;
	params.m_position.m_z = 0.025708f;
	m_modelSlot.Create(&params);
	m_sceneView.AddElement(&m_modelSlot);

	vector1.m_x = 0.97237003f;
	vector1.m_y = -0.233445f;
	vector1.m_z = 0.0f;
	vector0.m_x = 0.0f;
	vector0.m_y = 0.0f;
	vector0.m_z = 1.0f;

	m_driverEntity = m_modelSlot.GetDriverEntity();
	m_driverEntity->SetDirectionUp(vector1, vector0);
}

// FUNCTION: LEGORACERS 0x00480f20
void MainMenuScreen::CreateWidgets()
{
	CreateImage(&m_photoImage, 0x49, 0x49);
	CreateImage(&m_logoImage, 0x52, 0x52);
	CreateDriverScene();
	CreateTextButton(&m_garageButton, 3, 0x42, 0x25);
	CreateTextButton(&m_circuitRaceButton, 0x55, 0x42, 0x21);
	CreateTextButton(&m_singleRaceButton, 0x56, 0x42, 0x22);
	CreateTextButton(&m_versusRaceButton, 0x57, 0x42, 0x23);
	CreateTextButton(&m_timeRaceButton, 0x58, 0x42, 0x24);
	CreateTextButton(&m_optionsButton, 8, 0x42, 0x26);
	CreateTextButton(&m_exitButton, 0x59, 0x42, 0x27);

	if (!m_inputManager->GetJoystickCount()) {
		m_versusRaceButton.Disable(5);
	}
}

// FUNCTION: LEGORACERS 0x00481000
LegoBool32 MainMenuScreen::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	if (!p_context->m_modelBuilder.HasMenuResources()) {
		LoadPartResources(p_context, 0);
	}

	if (!p_context->m_carBuildModel.IsInitialized()) {
		LoadPieceResources(p_context, TRUE);
	}

	if (!MenuGameScreen::IsMenuMusicPlaying(p_context)) {
		StartMenuMusic(p_context, 0, TRUE);
	}

	if (!MenuGameScreen::Initialize(p_context, p_createParams)) {
		return FALSE;
	}

	LoadCosmeticTable();
	LegoU32 index = p_context->m_saveSystem.GetMaxUnlockedCircuitIndex();
	DriverCosmetics cosmetics;
	p_context->m_cosmeticTable.CopyCosmetics(g_menuDriverCosmeticIds[index], &cosmetics);
	m_modelSlot.SetCosmetics(&cosmetics);
	m_modelSlot.GetBodyModelPart()->Load("legoman", p_context->m_context->m_useBinaryFiles);
	m_driverEntity->PlayPart(0);
	m_driverEntity->SetFlags(m_driverEntity->GetFlags() | 0x10000);
	m_driverEntity->SetFlags(m_driverEntity->GetFlags() & ~0x40000);
	p_context->m_saveSystem.GetActiveRecord().Reset();
	m_garageButton.Select(5);
	m_cursor->SetCursorEnabled(TRUE);

	// [library:hd] LegoRacers4K: the title screen has its own backdrop picture
	// (HD MENUDATA/TITLE/BACKDRP.png); the other menus keep MENUDATA/BACKDRP.png.
	MiniwinHdSetVariant("MENUDATA/BACKDRP", "MENUDATA/TITLE/BACKDRP");

	// [library:config] LegoRacers4K: the logo and the options sit at the left edge of the (wide)
	// screen, with larger text at the same row spacing.
	{
		LegoS32 shift = MiniwinGetWideExtra();
		// English only: TIME RACE is TIME TRIAL, VERSUS RACE is MULTIPLAYER.
		static GolString s_timeTrial;
		static GolString s_multiplayer;
		static undefined2 s_multiplayerBuffer[16];
		static undefined2 s_timeTrialBuffer[16];
		{
			const undefined2* name = m_menuTextStrings->GetStringBuffer(
				static_cast<LegoU16>(0x9d + p_context->m_saveSystem.GetLanguageIndex())
			);
			static const char c_english[] = "ENGLISH";
			LegoBool32 english = name != NULL;
			for (LegoS32 i = 0; english && c_english[i]; i++) {
				LegoU16 c = name[i];
				if (c >= 'a' && c <= 'z') {
					c -= 'a' - 'A';
				}
				english = c == static_cast<LegoU8>(c_english[i]);
			}
			if (english) {
				static const char c_text[] = "TIME TRIAL";
				LegoS32 length = 0;
				for (; c_text[length]; length++) {
					s_timeTrialBuffer[length] = static_cast<LegoU8>(c_text[length]);
				}
				s_timeTrialBuffer[length] = 0;
				s_timeTrial.CopyFromBufSelection(s_timeTrialBuffer, static_cast<undefined2>(length + 1));
				m_timeRaceButton.SetText(&s_timeTrial);
				static const char c_multi[] = "MULTIPLAYER";
				for (length = 0; c_multi[length]; length++) {
					s_multiplayerBuffer[length] = static_cast<LegoU8>(c_multi[length]);
				}
				s_multiplayerBuffer[length] = 0;
				s_multiplayer.CopyFromBufSelection(s_multiplayerBuffer, static_cast<undefined2>(length + 1));
				m_versusRaceButton.SetText(&s_multiplayer);
				static GolString s_singlePlayer;
				static undefined2 s_singlePlayerBuffer[16];
				static const char c_single[] = "SINGLE PLAYER";
				for (length = 0; c_single[length]; length++) {
					s_singlePlayerBuffer[length] = static_cast<LegoU8>(c_single[length]);
				}
				s_singlePlayerBuffer[length] = 0;
				s_singlePlayer.CopyFromBufSelection(s_singlePlayerBuffer, static_cast<undefined2>(length + 1));
				m_circuitRaceButton.SetText(&s_singlePlayer);
			}
			LegoU32 language = p_context->m_saveSystem.GetLanguageIndex();
			if (!english && language > 0 && language < 9) {
				static GolString s_names[5];
				static undefined2 s_nameBuffers[5][32];
				MenuTextButton* named[] =
					{&m_garageButton, &m_circuitRaceButton, &m_versusRaceButton, &m_optionsButton, &m_exitButton};
				for (LegoS32 i = 0; i < 5; i++) {
					SetLatin1Text(named[i], &s_names[i], s_nameBuffers[i], c_mainMenuNames[language][i]);
				}
			}
		}
		// One SINGLE PLAYER entry (it opens Circuit Race; arrows by that screen's title switch to
		// Single Race and Time Trial), so Single Race and Time Trial leave the main menu. The five
		// remaining entries are spread evenly over the original rows.
		m_singleRaceButton.ClearFlags(2);
		m_singleRaceButton.Disable(5);
		m_timeRaceButton.ClearFlags(2);
		m_timeRaceButton.Disable(5);
		{
			MenuTextButton* rows[] =
				{&m_garageButton, &m_circuitRaceButton, &m_versusRaceButton, &m_optionsButton, &m_exitButton};
			LegoS32 first = m_garageButton.GetRect()->m_top;
			LegoS32 last = m_exitButton.GetRect()->m_top;
			for (LegoS32 i = 0; i < 5; i++) {
				Rect rect = *rows[i]->GetRect();
				LegoS32 top = first + (last - first) * i / 4;
				rect.m_bottom += top - rect.m_top;
				rect.m_top = top;
				rows[i]->SetRectRaw(rect);
			}
		}
		MenuTextButton* buttons[] = {
			&m_garageButton,
			&m_circuitRaceButton,
			&m_singleRaceButton,
			&m_versusRaceButton,
			&m_timeRaceButton,
			&m_optionsButton,
			&m_exitButton
		};
		// Longer names in other languages are all drawn smaller (one size for every button) so they
		// end before the racer figure, as the English ones do (at most c_buttonsRight after the shift).
		const LegoS32 c_buttonsRight = 300;
		LegoFloat scale = 1.3f;
		for (MenuTextButton* button : buttons) {
			if (button == &m_singleRaceButton || button == &m_timeRaceButton) {
				continue; // hidden
			}
			const Rect* rect = button->GetRect();
			LegoS32 width = rect->m_right - rect->m_left;
			LegoS32 room = c_buttonsRight - (rect->m_left - shift);
			if (width > 0 && static_cast<LegoFloat>(width) * scale > static_cast<LegoFloat>(room)) {
				scale = static_cast<LegoFloat>(room) / static_cast<LegoFloat>(width);
			}
		}
		for (MenuTextButton* button : buttons) {
			button->SetTextScaleCentered(scale, 1.3f);
		}
		MenuWidget* moved[] = {
			&m_logoImage,
			&m_garageButton,
			&m_circuitRaceButton,
			&m_singleRaceButton,
			&m_versusRaceButton,
			&m_timeRaceButton,
			&m_optionsButton,
			&m_exitButton
		};
		for (MenuWidget* widget : moved) {
			Rect rect = *widget->GetRect();
			rect.m_left -= shift;
			rect.m_right -= shift;
			widget->SetRectRaw(rect);
		}
	}
	return TRUE;
}

// FUNCTION: LEGORACERS 0x00481120
LegoBool32 MainMenuScreen::Destroy()
{
	if (!m_initialized) {
		return TRUE;
	}

	MiniwinHdSetVariant("MENUDATA/BACKDRP", NULL); // [library:hd]
	ClearCosmeticTable();
	return MenuGameScreen::Destroy();
}

// FUNCTION: LEGORACERS 0x00481150
void MainMenuScreen::OnIconUnfocused(MenuWidget* p_source)
{
	if (p_source == &m_circuitRaceButton) {
		m_nextMenuId = 5;
		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowVersus
		);
	}
	else if (p_source == &m_singleRaceButton) {
		m_nextMenuId = 6;
		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowVersus
		);
	}
	else if (p_source == &m_versusRaceButton) {
		// [library:config] LegoRacers4K: MULTIPLAYER opens MULTIPLAYER SINGLE RACE (players and laps
		// are picked there; arrows by the title switch to MULTIPLAYER CIRCUIT RACE).
		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() | DriverModelBuilder::c_menuFlowVersus
		);
		CoopVersusSettings* settings = CoopVersus_GetSettings();
		settings->m_lapCount = static_cast<LegoU8>(m_context->m_saveSystem.GetGameState().GetLapCount());
		if (settings->m_lapCount < 1 || settings->m_lapCount > 5) {
			settings->m_lapCount = 3;
		}
		m_context->m_context->m_lapCount = settings->m_lapCount;
		m_nextMenuId = 6;
	}
	else if (p_source == &m_timeRaceButton) {
		m_nextMenuId = 0x1d;
	}
	else if (p_source == &m_garageButton) {
		m_nextMenuId = 3;
		MenuGameScreen::StopMenuMusic(m_context);
	}
	else if (p_source == &m_optionsButton) {
		m_nextMenuId = 8;
	}
	else if (p_source == &m_exitButton) {
		// [library:window] LegoRacers4K: QUIT exits straight away (no "are you sure").
		m_nextMenuId = 0;
	}
	else if (p_source == &m_confirmYesButton) {
		m_dialog->DismissTop();
		m_nextMenuId = 0;
	}
	else if (p_source == &m_confirmNoButton || p_source == &m_noticePopup) {
		m_dialog->DismissTop();
	}

	if (m_nextMenuId != 0xffff) {
		m_clickedWidget = p_source;
		m_navPending = TRUE;
	}
}

// FUNCTION: LEGORACERS 0x004812c0
void MainMenuScreen::Navigate()
{
	if (m_nextMenuId && m_nextMenuId != 0xffff) {
		m_context->m_menuStack.Push(m_nextMenuId);
		return;
	}

	m_context->m_menuStack.ResetSize();
}

// FUNCTION: LEGORACERS 0x004812f0
LegoBool32 MainMenuScreen::HandleKeyDown(MenuWidget*, InputEventQueue::Event* p_item, undefined4, undefined4)
{
	if (m_navPending) {
		return TRUE;
	}

	if (p_item == NULL) {
		return FALSE;
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x00481310
LegoBool32 MainMenuScreen::HandleKeyUp(MenuWidget* p_icon, InputEventQueue::Event* p_item, undefined4, undefined4)
{
	if (m_navPending) {
		return TRUE;
	}

	if (p_icon == &m_rootIcon) {
		switch (p_item->m_keyCode) {
		case 0x1000001d:
		case 0x1000009d:
			m_cheatKeyMask &= ~1;
			return FALSE;
		case 0x1000002a:
		case 0x10000036:
			m_cheatKeyMask &= ~2;
			return FALSE;
		case 0x10000014:
			m_cheatKeyMask &= ~4;
			return FALSE;
		case 0x1000002e:
			m_cheatKeyMask &= ~8;
			return FALSE;
		case 0x1000002f:
			m_cheatKeyMask &= ~0x10;
			return FALSE;
		}
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x00481450
LegoBool32 MainMenuScreen::Update(undefined4 p_elapsed)
{
	if (p_elapsed > m_idleAnimTimerMs) {
		m_idleAnimTimerMs = 0;
	}
	else {
		m_idleAnimTimerMs -= p_elapsed;
	}

	if (p_elapsed > m_idleTimeoutMs) {
		m_idleTimeoutMs = 0;
	}
	else {
		m_idleTimeoutMs -= p_elapsed;
	}

	LegoU16 state = m_driverEntity->GetActiveState();
	if (state == 2) {
		if (m_driverEntity->GetActiveValue() < 208.0f) {
			m_animSoundPlayed = FALSE;
		}
		else {
			if (!m_animSoundPlayed) {
				m_soundGroupBinding->PlaySoundByIndex(0x1d);
				m_animSoundPlayed = TRUE;
			}
		}
	}

	if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowUnlockNotice) {
		CreateTextButton(&m_noticePopup, 0x99, 0x46, 0x72);
		ShowPopupDialog(&m_noticePopup, 0x7c);
		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowUnlockNotice
		);
	}

	if (!m_idleAnimTimerMs) {
		m_driverEntity->TransitionToPart(2, 200, 0.0f, 0, 0, 0);
		m_driverEntity->SetFlags(m_driverEntity->GetFlags() | 0x10000);
		m_idleAnimTimerMs = 30000;
	}
	else if (m_driverEntity->IsPartAnimationDone()) {
		m_driverEntity->TransitionToPart(1, 200, 0.0f, 0, 0, 1);
		m_driverEntity->SetFlags(m_driverEntity->GetFlags() | 0x10000);
	}

	if (!m_idleTimeoutMs) {
		m_navPending = TRUE;
	}

	LegoBool32 result = MenuGameScreen::Update(p_elapsed);
	if (!m_nextMenuId) {
		return TRUE;
	}

	return result;
}

#include "menu/screens/mainmenuscreen.h"

#include "app/coopcontrols.h"
#include "audio/soundgroupbinding.h"
#include "input/inputmanager.h"
#include "menu/menudialog.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreencreateparams.h"

#include <SDL3/SDL.h>
#include <miniwin/hdtexture.h>
#include <miniwin/miniwinapp.h>
#include <string.h>

DECOMP_SIZE_ASSERT(MainMenuScreen, 0x2450)

// GLOBAL: LEGORACERS 0x004c214c
static LegoU8 g_menuDriverCosmeticIds[] = {0x13, 0x12, 0x16, 0x15, 0x14, 0x17, 0, 0};

// [library:config] LegoRacers4K: the title screen's background is the HD picture MENUDATA/TITLEBG (a
// tan LEGO baseplate up close with a spotlight in the middle) instead of the blue BACKDRP every
// other menu uses. It is wider than any screen, so the visible part can be chosen to put the
// spotlight behind the racer. Loaded once per run; without HD (or the picture) the screen keeps
// BACKDRP.
namespace
{
LegoS32 g_titleStill = 0;
LegoS32 g_titleWidth = 0;
LegoS32 g_titleHeight = 0;
LegoBool32 g_titleTried = FALSE;

// The racer's middle, in the game's 640x480 coordinates, and the spotlight's middle in the
// picture (fractions of its width and height). The racer stands at the same game x on every
// screen shape (the 3D view only widens), so the light follows it there.
const LegoFloat c_titleRacerX = 463.0f;
const LegoFloat c_titleLightU = 0.5f;

void LoadTitlePicture()
{
	if (g_titleTried) {
		return;
	}
	g_titleTried = TRUE;
	int width = 0;
	int height = 0;
	unsigned char* pixels = MiniwinHdLoadPicture("MENUDATA/TITLEBG", &width, &height);
	if (!pixels) {
		return;
	}
	g_titleStill = MiniwinStill_FromPixels(pixels, width, height);
	g_titleWidth = width;
	g_titleHeight = height;
	SDL_free(pixels);
}

// Covers the whole canvas (the 640x480 area and the widescreen sides) with the picture, scaled to
// the canvas height (or its width, on a screen wider than the picture) and shifted sideways so the
// spotlight sits behind the racer as far as the picture's edges allow.
void DrawTitlePicture()
{
	if (!g_titleStill || g_titleWidth <= 0 || g_titleHeight <= 0) {
		return;
	}
	LegoFloat extra = static_cast<LegoFloat>(MiniwinGetWideExtra());
	LegoFloat canvasWidth = 640.0f + 2.0f * extra;
	LegoFloat canvasHeight = 480.0f;
	LegoFloat scale = canvasHeight / static_cast<LegoFloat>(g_titleHeight); // canvas units per picture pixel
	if (static_cast<LegoFloat>(g_titleWidth) * scale < canvasWidth) {
		scale = canvasWidth / static_cast<LegoFloat>(g_titleWidth);
	}
	LegoFloat shownWidth = canvasWidth / (scale * static_cast<LegoFloat>(g_titleWidth));    // of the picture
	LegoFloat shownHeight = canvasHeight / (scale * static_cast<LegoFloat>(g_titleHeight)); // of the picture
	LegoFloat racerU = (c_titleRacerX + extra) / canvasWidth;                               // of the canvas
	LegoFloat u0 = c_titleLightU - racerU * shownWidth;
	if (u0 < 0.0f) {
		u0 = 0.0f;
	}
	if (u0 > 1.0f - shownWidth) {
		u0 = 1.0f - shownWidth;
	}
	LegoFloat v0 = (1.0f - shownHeight) * 0.5f;
	MiniwinStill_DrawPart(
		g_titleStill,
		-extra,
		0.0f,
		640.0f + extra,
		canvasHeight,
		u0,
		v0,
		u0 + shownWidth,
		v0 + shownHeight
	);
}
} // namespace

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

	// [library:config] LegoRacers4K: the stud picture replaces the backdrop (its children still draw).
	LoadTitlePicture();
	if (g_titleStill) {
		m_photoImage.ClearFlags(0x10);
	}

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
		for (MenuTextButton* button : buttons) {
			button->SetTextScale(1.3f);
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

// [library:config] LegoRacers4K: the title picture goes down first, under the logo, the menu and
// the racer.
LegoBool32 MainMenuScreen::Draw(Rect* p_arg1, Rect* p_arg2)
{
	if (m_initialized) {
		DrawTitlePicture();
	}
	return MenuGameScreen::Draw(p_arg1, p_arg2);
}

// FUNCTION: LEGORACERS 0x00481120
LegoBool32 MainMenuScreen::Destroy()
{
	if (!m_initialized) {
		return TRUE;
	}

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

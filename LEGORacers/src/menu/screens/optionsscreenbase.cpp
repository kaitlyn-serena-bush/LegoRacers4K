#include "menu/screens/optionsscreenbase.h"

#include "app/coopcontrols.h"
#include "audio/musicinstance.h"
#include "audio/soundgroupbinding.h"
#include "audio/soundmanager.h"
#include "input/inputdevice.h"
#include "input/inputmanager.h"
#include "menu/menudialog.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreencreateparams.h"
#include "menu/menusounds.h"
#include "menu/portlayout.h"

#include <miniwin/miniwinapp.h>

DECOMP_SIZE_ASSERT(OptionsScreenBase, 0x51ac)

// FUNCTION: LEGORACERS 0x004829a0
OptionsScreenBase::OptionsScreenBase()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x00482be0
OptionsScreenBase::~OptionsScreenBase()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x00482de0
void OptionsScreenBase::Reset()
{
	m_page = FALSE;
	m_nextPage = FALSE;
	m_unk0x36c = 0;
	m_gameState = NULL;
	// [library:config] volume sliders
	m_volume[0] = m_volume[1] = 0;
	m_volumeRowCenter[0] = m_volumeRowCenter[1] = 0;
	m_volumeTrackLeft = m_volumeTrackRight = 0;
	m_volumeDrag = -1;
	m_volumeHeldKey = 0;
	m_volumeHeldDir = 0;
	m_volumeHeldMs = 0;
	m_volumeClickMs = 0;
	m_volumeClickDue = FALSE;
	m_portSelectedRow = c_portRowUnknown; // [library:audio]
	MenuGameScreen::Reset();
}

// [library:config] LegoRacers4K: the "OPTIONS" title sits centred on the screen (was
// right-aligned with WrapText(20)).
static void CenterInfoLabel(MenuTextLabel* p_label)
{
	Rect rect = *p_label->GetRect();
	LegoS32 width = rect.m_right - rect.m_left;
	LegoS32 parentWidth =
		p_label->GetParent() ? p_label->GetParent()->GetRect()->m_right - p_label->GetParent()->GetRect()->m_left : 640;
	rect.m_left = (parentWidth - width) / 2;
	rect.m_right = rect.m_left + width;
	p_label->SetRect(&rect);
}

// FUNCTION: LEGORACERS 0x00482e00
void OptionsScreenBase::CreateHeaderWidgets()
{
	CreateImage(&m_photoImage, 0x49, 0x49);
	CreateTextLabel(&m_infoLabel, 0x3a, 0x3a, 0x10);
	CenterInfoLabel(&m_infoLabel); // [library:config]
}

// FUNCTION: LEGORACERS 0x00482e40
void OptionsScreenBase::CreateMainButtons()
{
	CreateTextButton(&m_gameOptionsButton, 0xed, 0x42, 0x11);
	CreateVideoWidgets();
	CreateTextButton(&m_audioButton, 0xef, 0x42, 0x13);
	CreateTextButton(&m_controls1Button, 0xf0, 0x42, 0x17);
	CreateTextButton(&m_controls2Button, 0xf1, 0x42, 0x18);
	CreateTextButton(&m_languageButton, 0xf2, 0x42, 0x9c);
	CreateTextButton(&m_creditsButton, 0x27, 0x42, 0x58);
	CreateTextButton(&m_backButton, 0x3f, 0x43, 2);
}

// FUNCTION: LEGORACERS 0x00482ef0
void OptionsScreenBase::CreateGameOptionWidgets()
{
	CreateCarousel(&m_racerCountCarousel, 0x3d, 0x3b);
	CreateCarousel(&m_lapCountCarousel, 0x3d, 0x3b);
	CreateSelector(&m_racerCountSelector, &m_racerCountCarousel, 0xf3, 0x4c);
	CreateSelector(&m_lapCountSelector, &m_lapCountCarousel, 0xf4, 0x4c);
	CreateTextLabel(&m_gameOptionLabels[0], 0x100, 0x37, 0x59);
	CreateTextLabel(&m_gameOptionLabels[1], 0x101, 0x37, 0x5a);

	LegoS32 i;
	for (i = 0; i < 6; i++) {
		CreateTextLabel(&m_racerCountLabels[i], 0x96, 0x37, static_cast<undefined2>(i + 0x60));
		m_racerCountCarousel.AddItem(&m_racerCountLabels[i]);
	}

	m_racerCountCarousel.SetSelection(m_gameState->GetRacerCount());
	OnWidgetValueChanged(&m_racerCountSelector);

	for (i = 0; i < 5; i++) {
		CreateTextLabel(&m_lapCountLabels[i], 0x96, 0x37, static_cast<undefined2>(i + 0x61));
		m_lapCountCarousel.AddItem(&m_lapCountLabels[i]);
	}

	m_lapCountCarousel.SetSelection(m_gameState->GetLapCount() - 1);
	OnWidgetValueChanged(&m_lapCountSelector);
	HideGameOptionWidgets();
}

// FUNCTION: LEGORACERS 0x00483030
void OptionsScreenBase::CreateAudioOptionWidgets()
{
	CreateOptionsRow(&m_musicVolumeSlider, 0xf9, 0xec);
	CreateOptionsRow(&m_soundVolumeSlider, 0xfa, 0xec);
	CreateCarousel(&m_stereoCarousel, 0xfb, 0x3b);
	CreateSelector(&m_stereoSelector, &m_stereoCarousel, 0xfc, 0x4c);

	LegoFloat musicVolume = m_gameState->GetMusicVolume() * 0.003921569f;
	m_musicVolumeSlider.SetValue(static_cast<LegoS32>(musicVolume * 20.0f + 0.5f));
	LegoFloat soundVolume = m_gameState->GetSoundVolume() * 0.003921569f;
	m_soundVolumeSlider.SetValue(static_cast<LegoS32>(soundVolume * 20.0f + 0.5f));
	OnWidgetValueChanged(&m_musicVolumeSlider);
	OnWidgetValueChanged(&m_soundVolumeSlider);

	for (LegoS32 i = 0; i < 3; i++) {
		CreateTextLabel(&m_audioLabels[i], static_cast<undefined2>(i + 0x104), 0x37, static_cast<undefined2>(i + 0x5d));
	}

	CreateTextLabel(&m_stereoLabel, 0x107, 0x37, 0xa7);
	CreateTextLabel(&m_monoLabel, 0x107, 0x37, 0xa8);
	m_stereoCarousel.AddItem(&m_stereoLabel);
	m_stereoCarousel.AddItem(&m_monoLabel);
	OnWidgetValueChanged(&m_stereoSelector);
	HideAudioOptionWidgets();
}

// FUNCTION: LEGORACERS 0x004831a0
void OptionsScreenBase::CreateWidgets()
{
	// [library:config] LegoRacers4K: one page instead of Game/Video/Audio sub-pages and the
	// Pick Language screen. Versus laps moved to the Versus setup; the display driver is auto-picked.
	CreateHeaderWidgets();
	CreateSinglePageWidgets();
	ShowMainButtons();
}

// [library:config] LegoRacers4K: lays every option out on the main options page. Widgets are
// created in navigation order (top to bottom), then moved into rows.
// [library:config] LegoRacers4K options layout (settings-row rules: short label first,
// left-aligned in one column; its control right-aligned in a second column; equal row
// heights with label and control centred on each other; spacing groups the rows).
// Measured from the real screen edges, so on a wide screen the columns follow the edges.
static LegoS32 LabelLeft()
{
	return 64 - MiniwinGetWideExtra();
}
static LegoS32 ControlRight()
{
	return 576 + MiniwinGetWideExtra();
}
static const LegoS32 c_rowFirst = 112;
static const LegoS32 c_rowStep = 48;
static const LegoS32 c_backTop = 440;
// The back arrow plus its space push the text right; shift the button left so MAIN MENU lines up
// with the other rows.
static const LegoS32 c_backArrowShift = 10;
// Text buttons keep room for the back arrow before their text; selectors carry extra
// space under their arrows. Offsets so the visible text and arrows line up.
static const LegoS32 c_buttonTextInset = 32;
static const LegoS32 c_selectorRaise = 4;
static const LegoS32 c_labelGap = 16; // least space between a row title and its control

// Label: left column, vertically centred on the row.
static void PlaceRowLabel(MenuWidget* p_widget, LegoS32 p_rowCenter)
{
	const Rect* rect = p_widget->GetRect();
	PortLayout::MoveTo(p_widget, LabelLeft(), p_rowCenter - ((rect->m_bottom - rect->m_top) >> 1));
}

// Control: right column, vertically centred on the row.
static void PlaceRowControl(MenuWidget* p_widget, LegoS32 p_rowCenter)
{
	const Rect* rect = p_widget->GetRect();
	PortLayout::MoveTo(
		p_widget,
		ControlRight() - (rect->m_right - rect->m_left),
		p_rowCenter - ((rect->m_bottom - rect->m_top) >> 1)
	);
}

// Short one-line English title ("OPPONENTS", "LANGUAGE"); other languages keep theirs.
static void SetShortTitle(MenuTextLabel* p_label, GolString* p_string, undefined2* p_buffer, const char* p_text)
{
	PortLayout::SetAscii(p_string, p_buffer, 64, p_text);
	p_label->SetString(p_string, TRUE);
}

// Short one-line row titles in every language, so each language has the same layout as English:
// opponents, music, sound, language, player controls, credits. Index = the game's language
// index (english, spanish, french, german, italian, danish, swedish, norwegian, dutch); Latin-1.
static const char* const c_shortTitles[9][6] = {
	{"CPU OPPONENTS", "MUSIC", "SOUND", "LANGUAGE", "PLAYER CONTROLS", "CREDITS"},
	{"RIVALES",
	 "M\xdaSICA",
	 "SONIDO",
	 "IDIOMA",
	 "CONTROLES",
	 "FICHA T\xc9"
	 "CNICA"},
	{"ADVERSAIRES", "MUSIQUE", "EFFETS", "LANGUE", "COMMANDES", "CREDITS"},
	{"GEGNER", "MUSIK", "EFFEKTE", "SPRACHE", "STEUERUNG", "MITWIRKENDE"},
	{"AVVERSARI", "MUSICA", "EFFETTI", "LINGUA", "COMANDI", "CREDITI"},
	{"MODSTANDERE", "MUSIK", "LYD", "SPROG", "STYRING", "CREDITS"},
	{"MOTST\xc5NDARE", "MUSIK", "LJUD", "SPR\xc5K", "KONTROLLER", "MEDVERKANDE"},
	{"MOTSTANDERE", "MUSIKK", "LYD", "SPR\xc5K", "KONTROLLER", "MEDVIRKENDE"},
	{"TEGENSTANDERS", "MUZIEK", "GELUID", "TAAL", "BESTURING", "CREDITS"},
};

static const char* const* ShortTitles(LegoU32 p_languageIndex)
{
	return p_languageIndex < 9 ? c_shortTitles[p_languageIndex] : NULL;
}

// A row title wider than p_maxWidth is drawn smaller (left edge and vertical centre kept).
static void FitRowLabel(MenuWidget* p_label, LegoS32 p_maxWidth)
{
	Rect rect = *p_label->GetRect();
	LegoS32 width = rect.m_right - rect.m_left;
	if (width <= p_maxWidth || width <= 0) {
		return;
	}
	LegoFloat scale = static_cast<LegoFloat>(p_maxWidth) / static_cast<LegoFloat>(width);
	LegoS32 height = rect.m_bottom - rect.m_top;
	LegoS32 newHeight = static_cast<LegoS32>(static_cast<LegoFloat>(height) * scale);
	p_label->SetTextScale(scale);
	rect.m_right = rect.m_left + p_maxWidth;
	rect.m_top += (height - newHeight) >> 1;
	rect.m_bottom = rect.m_top + newHeight;
	p_label->SetRect(&rect);
}

// [library:config] LegoRacers4K volume slider, from the approved mock-up (game units): a 196 wide,
// 6 tall bar ending 72 before the control column's right edge, a 20 wide round knob (a 1x1 round
// plate from above), the value right-aligned in the column after it. Grey until the row is
// selected, then white (menu text standard).
static const LegoS32 c_volumeValueWidth = 54;
static const LegoS32 c_volumeValueGap = 18;
static const LegoS32 c_volumeTrackWidth = 196;
static const LegoFloat c_volumeTrackHeight = 6.0f;
static const LegoFloat c_volumeKnobRadius = 10.0f;
static const LegoS32 c_volumeRowHalfHeight = 18;
static const LegoS32 c_volumeKeyStep = 5;
static const LegoS32 c_volumeRepeatDelayMs = 300;
static const LegoS32 c_volumeRepeatMs = 70;
static const LegoS32 c_volumeClickMs = 120; // shortest gap between sound preview clicks while dragging
static const LegoU32 c_volumeGrey = 0xff9a9a9a;
static const LegoU32 c_volumeWhite = 0xffffffff;
static const LegoU32 c_volumeTrackColor = 0x73000000;
static const LegoU32 c_volumeTrackEdge = 0x2effffff;

// [library:config] LegoRacers4K: "MUSIC VOLUME" / "SOUND VOLUME" on one line: the
// localized title with line breaks turned into spaces and a leading "ADJUST" dropped.
static void SetOneLineVolumeTitle(
	MenuTextLabel* p_label,
	undefined2* p_source,
	GolString* p_string,
	undefined2* p_buffer
)
{
	if (!p_source) {
		return;
	}

	static const char c_adjust[] = "ADJUST";
	LegoS32 start = 0;
	LegoS32 i;
	for (i = 0; c_adjust[i]; i++) {
		LegoU16 c = p_source[i];
		if (c >= 'a' && c <= 'z') {
			c -= 'a' - 'A';
		}
		if (c != static_cast<LegoU8>(c_adjust[i])) {
			break;
		}
	}
	if (!c_adjust[i] && (p_source[i] == ' ' || p_source[i] == '\n' || p_source[i] == '\r')) {
		start = i + 1;
	}

	LegoS32 length = 0;
	for (i = start; p_source[i] && length < 63; i++) {
		LegoU16 c = p_source[i];
		if (c == '\r') {
			continue;
		}
		if (c == '\n') {
			c = ' ';
		}
		if (c == ' ' && (length == 0 || p_buffer[length - 1] == ' ')) {
			continue;
		}
		p_buffer[length++] = c;
	}
	while (length > 0 && p_buffer[length - 1] == ' ') {
		length--;
	}
	p_buffer[length] = 0;
	p_string->CopyFromBufSelection(p_buffer, static_cast<undefined2>(length + 1));
	p_label->SetString(p_string, 0);
}

static LegoBool32 g_focusLanguageAfterReload = FALSE;

static LegoBool32 g_languageReloadPending = FALSE;

void OptionsScreenBase::CreateSinglePageWidgets()
{
	LegoS32 i;
	// Row centres. [library:config] No CPU opponents row (Master, 11-30): races always fill the
	// six-car grid (MenuManager::ApplySettings).
	const LegoS32 c_rowMusic = c_rowFirst;
	const LegoS32 c_rowSound = c_rowFirst + c_rowStep;
	const LegoS32 c_rowLanguage = c_rowFirst + 2 * c_rowStep;
	const char* const* titles = ShortTitles(m_context->m_saveSystem.GetLanguageIndex());

	CreateOptionsRow(&m_musicVolumeSlider, 0xf9, 0xec);
	CreateOptionsRow(&m_soundVolumeSlider, 0xfa, 0xec);
	// 0-100 from the saved 0-255.
	m_volume[0] = (m_gameState->GetMusicVolume() * 100 + 127) / 255;
	m_volume[1] = (m_gameState->GetSoundVolume() * 100 + 127) / 255;
	for (i = 0; i < 2; i++) {
		CreateTextLabel(
			&m_volumeValueLabels[i],
			static_cast<undefined2>(i + 0x104),
			0x37,
			static_cast<undefined2>(i + 0x5d)
		);
	}
	PlaceVolumeRow(0, c_rowMusic);
	PlaceVolumeRow(1, c_rowSound);
	OnWidgetValueChanged(&m_musicVolumeSlider);
	OnWidgetValueChanged(&m_soundVolumeSlider);
	for (i = 0; i < 2; i++) {
		CreateTextLabel(&m_audioLabels[i], static_cast<undefined2>(i + 0x104), 0x37, static_cast<undefined2>(i + 0x5d));
		SetOneLineVolumeTitle(
			&m_audioLabels[i],
			m_menuTextStrings->GetStringBuffer(static_cast<LegoU16>(i + 0x5d)),
			&m_audioTitleStrings[i],
			m_audioTitleBuffers[i]
		);
	}
	if (titles) {
		SetShortTitle(&m_audioLabels[0], &m_audioTitleStrings[0], m_audioTitleBuffers[0], titles[1]);
		SetShortTitle(&m_audioLabels[1], &m_audioTitleStrings[1], m_audioTitleBuffers[1], titles[2]);
	}
	for (i = 0; i < 2; i++) {
		FitRowLabel(
			&m_audioLabels[i],
			ControlRight() - c_volumeValueWidth - c_volumeValueGap - c_volumeTrackWidth -
				static_cast<LegoS32>(c_volumeKnobRadius) - c_labelGap - LabelLeft()
		);
	}
	PlaceRowLabel(&m_audioLabels[0], c_rowMusic);
	PlaceRowLabel(&m_audioLabels[1], c_rowSound);

	CreateCarousel(&m_languageCarousel, 0x3d, 0x3b);
	CreateSelector(&m_languageSelector, &m_languageCarousel, 0xf3, 0x4c);
	for (i = 0; i < 9; i++) {
		CreateTextLabel(&m_languageLabels[i], 0x96, 0x37, static_cast<undefined2>(i + 0x9d));
		m_languageCarousel.AddItem(&m_languageLabels[i]);
	}
	m_languageCarousel.SetSelection(m_context->m_saveSystem.GetLanguageIndex());
	CreateTextLabel(&m_languageTitle, 0x100, 0x37, 0x9c);
	if (titles) {
		SetShortTitle(&m_languageTitle, &m_rowTitleStrings[1], m_rowTitleBuffers[1], titles[3]);
	}
	PlaceRowControl(&m_languageSelector, c_rowLanguage - c_selectorRaise);
	FitRowLabel(&m_languageTitle, m_languageSelector.GetRect()->m_left - c_labelGap - LabelLeft());
	PlaceRowLabel(&m_languageTitle, c_rowLanguage);

	CreateTextButton(&m_controls1Button, 0xf0, 0x42, 0x17);
	CreateTextButton(&m_controls2Button, 0xf1, 0x42, 0x18);
	CreateTextButton(&m_creditsButton, 0x27, 0x42, 0x58);
	CreateTextButton(&m_backButton, 0x3f, 0x43, 2);
	// Links to other screens: their own group under the settings, same left edge.
	if (titles) {
		PortLayout::SetAscii(&m_rowTitleStrings[2], m_rowTitleBuffers[2], titles[5]);
		m_creditsButton.SetText(&m_rowTitleStrings[2]);
		// One entry for every player; the controls screen cycles between them.
		PortLayout::SetAscii(&m_rowTitleStrings[4], m_rowTitleBuffers[4], titles[4]);
		m_controls1Button.SetText(&m_rowTitleStrings[4]);
	}
	m_controls2Button.ClearFlags(2);
	UpdateRowLabelColors();
	// The links continue the settings rows at the same spacing.
	MenuWidget* links[2] = {&m_controls1Button, &m_creditsButton};
	for (i = 0; i < 2; i++) {
		const Rect* rect = links[i]->GetRect();
		PortLayout::MoveTo(
			links[i],
			LabelLeft() - c_buttonTextInset,
			c_rowFirst + (3 + i) * c_rowStep - ((rect->m_bottom - rect->m_top) >> 1)
		);
	}
	PortLayout::MoveTo(&m_backButton, LabelLeft() - c_buttonTextInset - c_backArrowShift, c_backTop);
}

// FUNCTION: LEGORACERS 0x004831d0
LegoBool32 OptionsScreenBase::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	m_gameState = &p_context->m_saveSystem.GetGameState();

	if (!MenuGameScreen::Initialize(p_context, p_createParams)) {
		return FALSE;
	}

	if (!IsMenuMusicPlaying(p_context)) {
		StartMenuMusic(p_context, 0, TRUE);
	}

	return TRUE;
}

// FUNCTION: LEGORACERS 0x00483220
void OptionsScreenBase::Navigate()
{
	switch (m_nextMenuId) {
	case 2:
		m_context->m_menuStack.Pop();
		m_context->m_menuStack.Push(0x30);
		break;
	case 0x0a:
	case 0x0b:
	case 0x27:
	case 0x2c:
		m_context->m_menuStack.Push(m_nextMenuId);
		// intentional fallthrough
	default:
		m_context->m_menuStack.Push(0x30);
		break;
	}
}

// FUNCTION: LEGORACERS 0x004832d0
void OptionsScreenBase::OnIconUnfocused(MenuWidget* p_widget)
{
	if (p_widget == &m_gameOptionsButton) {
		m_nextPage = 1;
	}
	else if (p_widget == &m_audioButton) {
		CreateTextButton(&m_audioNoticePopup, 0x99, 0x46, 0x72);
		ShowPopupDialog(&m_audioNoticePopup, 0xbd);
	}
	else if (p_widget == &m_controls1Button) {
		m_nextMenuId = 0x0a;
	}
	else if (p_widget == &m_controls2Button) {
		m_nextMenuId = 0x0b;
	}
	else if (p_widget == &m_languageButton) {
		m_nextMenuId = 0x2c;
	}
	else if (p_widget == &m_creditsButton) {
		m_nextMenuId = 0x27;
	}
	else if (p_widget == &m_backButton) {
		if (m_page == 0) {
			m_nextMenuId = 2;
		}
		else {
			m_nextPage = 0;
		}
	}
	else if (p_widget == &m_audioNoticePopup) {
		m_nextPage = 2;
		m_dialog->DismissTop();
	}

	if (m_nextMenuId != 0xffff) {
		m_navPending = TRUE;
	}

	m_clickedWidget = p_widget;
}

// FUNCTION: LEGORACERS 0x004833e0
void OptionsScreenBase::OnWidgetValueChanged(MenuWidget* p_widget)
{
	if (p_widget == &m_musicVolumeSlider) {
		LegoFloat volume = m_volume[0] * 0.01f; // [library:config] 0-100 slider
		m_gameState->SetMusicVolume(static_cast<LegoU8>(volume * 255.0f + 0.5f));

		if (m_context->m_context->m_soundManager) {
			m_context->m_context->m_soundManager->SetMusicVolumeScale(1.0f);

			MusicInstance* musicInstance = m_context->m_modelBuilder.GetMusicInstance();
			if (musicInstance) {
				musicInstance->SetVolume(volume);
			}

			m_context->m_context->m_soundManager->SetMusicVolumeScale(volume);
		}
	}
	else if (p_widget == &m_soundVolumeSlider) {
		LegoFloat volume = m_volume[1] * 0.01f; // [library:config] 0-100 slider
		m_gameState->SetSoundVolume(static_cast<LegoU8>(volume * 255.0f + 0.5f));

		SoundManager* soundManager = m_context->m_context->m_soundManager;
		if (soundManager) {
			soundManager->SetVolumeScale(volume);
		}
	}
	else if (p_widget == &m_racerCountSelector) {
		m_context->m_context->m_racerCount = m_racerCountCarousel.GetSelectedIndex();
		GameState* gameState = m_gameState;
		gameState->SetRacerCount(m_context->m_context->m_racerCount);
	}
	else if (p_widget == &m_lapCountSelector) {
		m_context->m_context->m_lapCount = static_cast<LegoU8>(m_lapCountCarousel.GetSelectedIndex() + 1);
		GameState* gameState = m_gameState;
		gameState->SetLapCount(m_context->m_context->m_lapCount);
	}
	else if (p_widget == &m_languageSelector) {
		// [library:config] LegoRacers4K: inline language picker (saved when leaving options).
		m_gameState->SetLanguageIndex(static_cast<LegoU8>(m_languageCarousel.GetSelectedIndex()));
		m_gameState->SetDirty(TRUE);
		ReloadForLanguage();
	}
	else if (p_widget == &m_stereoSelector) {
		m_gameState->SetStereo(m_stereoCarousel.GetSelectedIndex() == 0);

		SoundManager* soundManager = m_context->m_context->m_soundManager;
		if (soundManager) {
			if (m_gameState->GetStereo()) {
				soundManager->ClearMonoFlag();
			}
			else {
				soundManager->SetMonoFlag();
			}
		}
	}
}

// FUNCTION: LEGORACERS 0x004164c0 FOLDED
void OptionsScreenBase::CreateVideoWidgets()
{
}

// [library:config] LegoRacers4K: changing the language reopens the options screen,
// which reloads the localized strings and fonts (MenuManager::OpenScreen).
void OptionsScreenBase::ReloadForLanguage()
{
	if (m_languageCarousel.GetSelectedIndex() == static_cast<LegoS32>(m_context->m_context->m_languageIndex)) {
		return;
	}

	g_focusLanguageAfterReload = TRUE;
	g_languageReloadPending = TRUE;
}

// FUNCTION: LEGORACERS 0x004835a0
void OptionsScreenBase::ShowMainButtons()
{
	// [library:config] LegoRacers4K: single options page.
	m_controls1Button.SetFlags(2);
	m_controls2Button.ClearFlags(2);
	m_creditsButton.SetFlags(2);
	m_musicVolumeSlider.SetFlags(2);
	m_soundVolumeSlider.SetFlags(2);
	m_audioLabels[0].SetFlags(2);
	m_audioLabels[1].SetFlags(2);
	m_volumeValueLabels[0].SetFlags(2);
	m_volumeValueLabels[1].SetFlags(2);
	m_languageSelector.SetFlags(2);
	m_languageTitle.SetFlags(2);

	if (g_focusLanguageAfterReload) {
		// Reopened for a live language change: keep the language row focused.
		g_focusLanguageAfterReload = FALSE;
		m_languageSelector.Select(4);
	}
	else {
		m_musicVolumeSlider.Select(4);
	}
	m_infoLabel.SetStringByIndex(0x10, TRUE);
	CenterInfoLabel(&m_infoLabel); // [library:config]
	m_backButton.SetTextByIndex(2);
	// A space between the back arrow and its text.
	if (undefined2* backText = m_menuTextStrings->GetStringBuffer(2)) {
		LegoS32 length = 0;
		m_rowTitleBuffers[3][length++] = ' ';
		for (LegoS32 c = 0; backText[c] && length < 63; c++) {
			m_rowTitleBuffers[3][length++] = backText[c];
		}
		m_rowTitleBuffers[3][length] = 0;
		m_rowTitleStrings[3].CopyFromBufSelection(m_rowTitleBuffers[3], static_cast<undefined2>(length + 1));
		m_backButton.SetText(&m_rowTitleStrings[3]);
	}
	// MAIN MENU sits in the bottom-left corner of the (wide) screen, as on every menu.
	PortLayout::MoveTo(&m_backButton, 3 - MiniwinGetWideExtra(), 418);
}

// FUNCTION: LEGORACERS 0x00483640
void OptionsScreenBase::HideMainButtons()
{
	m_gameOptionsButton.ClearFlags(2);
	m_audioButton.ClearFlags(2);
	m_controls1Button.ClearFlags(2);
	m_controls2Button.ClearFlags(2);
	m_languageButton.ClearFlags(2);
	m_creditsButton.ClearFlags(2);
}

// FUNCTION: LEGORACERS 0x004836a0
void OptionsScreenBase::ShowGameOptionWidgets()
{
	m_infoLabel.SetStringByIndex(0x11, TRUE);
	CenterInfoLabel(&m_infoLabel); // [library:config]
	m_backButton.SetTextByIndex(0x10);

	m_racerCountSelector.SetFlags(2);
	m_lapCountSelector.SetFlags(2);
	m_gameOptionLabels[0].SetFlags(2);
	m_gameOptionLabels[1].SetFlags(2);

	OnWidgetValueChanged(&m_racerCountSelector);
	OnWidgetValueChanged(&m_lapCountSelector);
	m_racerCountSelector.Select(4);
}

// FUNCTION: LEGORACERS 0x00483730
void OptionsScreenBase::HideGameOptionWidgets()
{
	m_racerCountSelector.ClearFlags(2);
	m_lapCountSelector.ClearFlags(2);
	m_gameOptionLabels[0].ClearFlags(2);
	m_gameOptionLabels[1].ClearFlags(2);
}

// FUNCTION: LEGORACERS 0x00483770
void OptionsScreenBase::ShowAudioOptionWidgets()
{
	m_musicVolumeSlider.SetFlags(2);
	m_soundVolumeSlider.SetFlags(2);

	for (LegoS32 i = 0; i < 3; i++) {
		m_audioLabels[i].SetFlags(2);
	}

	OnWidgetValueChanged(&m_stereoSelector);
	m_musicVolumeSlider.Select(4);
	m_infoLabel.SetStringByIndex(0x13, TRUE);
	CenterInfoLabel(&m_infoLabel); // [library:config]
	m_backButton.SetTextByIndex(0x10);
}

// FUNCTION: LEGORACERS 0x00483800
void OptionsScreenBase::HideAudioOptionWidgets()
{
	m_musicVolumeSlider.ClearFlags(2);
	m_soundVolumeSlider.ClearFlags(2);
	m_stereoSelector.ClearFlags(2);

	for (LegoS32 i = 0; i < 3; i++) {
		m_audioLabels[i].ClearFlags(2);
	}
}

// FUNCTION: LEGORACERS 0x00483850
void OptionsScreenBase::ApplyPageChange()
{
	switch (m_page) {
	case 0:
		HideMainButtons();
		break;
	case 1:
		HideGameOptionWidgets();
		break;
	case 2:
		HideAudioOptionWidgets();
		break;
	}

	switch (m_nextPage) {
	case 0:
		ShowMainButtons();
		break;
	case 1:
		ShowGameOptionWidgets();
		break;
	case 2:
		ShowAudioOptionWidgets();
		break;
	}

	m_page = m_nextPage;
}

// [library:config] LegoRacers4K: row titles take the menu buttons' colours (the same
// font and colour as an unfocused button, the focused ones while their control has
// focus), so every item on the page reads the same way.
void OptionsScreenBase::UpdateRowLabelColors()
{
	// Same source as the Credits button: its binding's (else the style's) state colours and fonts.
	MenuStyleTable::TextButtonStyle* style = GetTextButtonStyle(0x42);
	ButtonBindingTable::ButtonBinding* binding = GetButtonBinding(0x27);
	if (!style || !binding) {
		return;
	}
	MenuTextButton::CreateParams params;
	::memcpy(&params, binding, sizeof(params));
	MenuTextLabel* labels[3] = {&m_audioLabels[0], &m_audioLabels[1], &m_languageTitle};
	MenuIcon* controls[3] = {&m_musicVolumeSlider, &m_soundVolumeSlider, &m_languageSelector};
	// [library:audio] A row becoming the selected one sounds like any button being selected
	// (the rows' controls have no selection sound of their own).
	LegoS32 selectedRow = -1;
	for (LegoS32 i = 0; i < 3; i++) {
		if (controls[i]->GetStateFlags() & MenuIcon::c_flagSelected) {
			selectedRow = i;
		}
	}
	if (selectedRow != m_portSelectedRow) {
		if (selectedRow >= 0 && m_portSelectedRow != c_portRowUnknown) {
			MenuSound_Play(m_soundGroupBinding, e_menuSoundSelect);
		}
		m_portSelectedRow = selectedRow;
	}
	for (LegoS32 i = 0; i < 3; i++) {
		LegoS32 state = (controls[i]->GetStateFlags() & MenuIcon::c_flagSelected) ? MenuIcon::c_stateFocused
																				  : MenuIcon::c_stateNormal;
		GolFont* font = params.m_stateFonts[state] ? params.m_stateFonts[state] : style->m_stateFonts[state];
		// [library:config] The volume rows' values look like their titles.
		MenuTextLabel* value = (i == 0 || i == 1) ? &m_volumeValueLabels[i] : NULL;
		if (font) {
			labels[i]->SetFont(font);
			if (value) {
				value->SetFont(font);
			}
		}
		// [library:config] Menu text standard: grey, white while the row is selected.
		VisualStateColor color = MenuIcon::StandardTextColor(state);
		labels[i]->SetColor(&color);
		if (value) {
			value->SetColor(&color);
		}
	}
}

// [library:input] LegoRacers4K: hovering a row's label selects the row's control, like hovering
// the control itself. Only acts when the mouse moved, so keyboard navigation is not overridden by
// a resting cursor. Clicking the label only selects; the value is never changed.
void OptionsScreenBase::HoverRowLabels()
{
	if (!m_cursor) {
		return;
	}
	static LegoBool32 s_havePrevious = FALSE;
	static LegoS32 s_previousX = 0;
	static LegoS32 s_previousY = 0;
	LegoS32 x = m_cursor->m_originX + m_cursor->m_cursorX;
	LegoS32 y = m_cursor->m_originY + m_cursor->m_cursorY;
	LegoBool32 moved = !s_havePrevious || x != s_previousX || y != s_previousY;
	s_havePrevious = TRUE;
	s_previousX = x;
	s_previousY = y;
	if (!moved) {
		return;
	}

	MenuTextLabel* labels[3] = {&m_audioLabels[0], &m_audioLabels[1], &m_languageTitle};
	MenuIcon* controls[3] = {&m_musicVolumeSlider, &m_soundVolumeSlider, &m_languageSelector};
	for (LegoS32 i = 0; i < 3; i++) {
		const Rect* label = labels[i]->GetRect();
		const Rect* control = controls[i]->GetRect();
		LegoS32 center = (label->m_top + label->m_bottom) >> 1;
		if (x >= label->m_left && x < control->m_left && y >= center - c_rowStep / 2 && y < center + c_rowStep / 2) {
			if (!(controls[i]->GetStateFlags() & MenuIcon::c_flagSelected)) {
				controls[i]->Select(0);
			}
			return;
		}
	}
}

// FUNCTION: LEGORACERS 0x004838e0
LegoBool32 OptionsScreenBase::Update(undefined4 p_elapsed)
{
	UpdateRowLabelColors();         // [library:config]
	HoverRowLabels();               // [library:input]
	UpdateVolumeSliders(p_elapsed); // [library:config]

	if (m_nextPage != m_page && !(m_clickedWidget->GetAnimFlags() & 1)) {
		ApplyPageChange();
	}

	if (m_page == 0) {
		m_controls2Button.Disable(5);
	}

	if (g_languageReloadPending) {
		// [library:config] LegoRacers4K: live language change (see ReloadForLanguage).
		g_languageReloadPending = FALSE;
		m_nextMenuId = 0xffff;
		Navigate();
		return FALSE;
	}

	return MenuGameScreen::Update(p_elapsed);
}

// [library:config] LegoRacers4K volume sliders (see c_volume* above). The OptionsRow widgets
// keep focus, hover and up/down navigation; their buttons, track and thumb are hidden and the
// screen draws the bar, takes left/right (keys, d-pad, stick, held = repeat) and the mouse
// (click to jump, drag), and plays the new level at once (music live, a menu click for sound).

void OptionsScreenBase::PlaceVolumeRow(LegoS32 p_index, LegoS32 p_rowCenter)
{
	OptionsRow* row = VolumeRow(p_index);
	m_volumeRowCenter[p_index] = p_rowCenter;
	m_volumeTrackRight = ControlRight() - c_volumeValueWidth - c_volumeValueGap;
	m_volumeTrackLeft = m_volumeTrackRight - c_volumeTrackWidth;

	// The row widget covers the bar and the value, so hovering any of it selects the row.
	Rect rect;
	rect.m_left = m_volumeTrackLeft - static_cast<LegoS32>(c_volumeKnobRadius) - 2;
	rect.m_right = ControlRight();
	rect.m_top = p_rowCenter - c_volumeRowHalfHeight;
	rect.m_bottom = p_rowCenter + c_volumeRowHalfHeight;
	row->SetRect(&rect);
	row->HideParts();
	UpdateVolumeValueLabel(p_index);
}

void OptionsScreenBase::UpdateVolumeValueLabel(LegoS32 p_index)
{
	undefined2* buffer = m_volumeValueBuffers[p_index];
	LegoS32 value = m_volume[p_index];
	LegoS32 length = 0;
	char digits[4];
	LegoS32 count = 0;
	do {
		digits[count++] = static_cast<char>('0' + value % 10);
		value /= 10;
	} while (value && count < 3);
	while (count) {
		buffer[length++] = static_cast<undefined2>(digits[--count]);
	}
	buffer[length] = 0;
	m_volumeValueStrings[p_index].CopyFromBufSelection(buffer, static_cast<undefined2>(length + 1));
	MenuTextLabel* label = &m_volumeValueLabels[p_index];
	label->SetString(&m_volumeValueStrings[p_index], TRUE);
	PlaceRowControl(label, m_volumeRowCenter[p_index]);
}

LegoS32 OptionsScreenBase::VolumeAt(LegoS32 p_index, LegoS32 p_x) const
{
	LegoS32 span = m_volumeTrackRight - m_volumeTrackLeft;
	LegoS32 value = ((p_x - m_volumeTrackLeft) * 100 + span / 2) / span;
	return value < 0 ? 0 : value > 100 ? 100 : value;
}

LegoBool32 OptionsScreenBase::HitVolume(LegoS32 p_index, LegoS32 p_x, LegoS32 p_y) const
{
	LegoS32 reach = static_cast<LegoS32>(c_volumeKnobRadius) + 4;
	LegoS32 dy = p_y - m_volumeRowCenter[p_index];
	return p_x >= m_volumeTrackLeft - reach && p_x <= m_volumeTrackRight + reach && dy >= -c_volumeRowHalfHeight &&
		   dy < c_volumeRowHalfHeight;
}

void OptionsScreenBase::SetVolume(LegoS32 p_index, LegoS32 p_value, LegoBool32 p_click)
{
	if (p_value < 0) {
		p_value = 0;
	}
	if (p_value > 100) {
		p_value = 100;
	}
	OptionsRow* row = VolumeRow(p_index);
	if (p_value == m_volume[p_index]) {
		if (p_click && m_soundGroupBinding) {
			// At an end already: the original "can't go further" sound.
			MenuSound_PlayVolumeStep(m_soundGroupBinding, m_volume[p_index]); // [library:audio]
		}
		return;
	}
	m_volume[p_index] = p_value;
	OnWidgetValueChanged(row);
	SDL_Log(
		"Options: %s volume %d (saved %d)",
		p_index ? "sound" : "music",
		p_value,
		p_index ? m_gameState->GetSoundVolume() : m_gameState->GetMusicVolume()
	);
	UpdateVolumeValueLabel(p_index);
	if (p_click) {
		// Played after the change, so a sound slider plays at its new level.
		if (m_soundGroupBinding) {
			MenuSound_PlayVolumeStep(m_soundGroupBinding, m_volume[p_index]); // [library:audio]
		}
		m_volumeClickMs = 0;
		m_volumeClickDue = FALSE;
	}
	else if (p_index == 1) {
		m_volumeClickDue = TRUE; // dragging the sound bar: clicks at most every c_volumeClickMs
	}
}

void OptionsScreenBase::UpdateVolumeSliders(undefined4 p_elapsed)
{
	LegoS32 elapsed = static_cast<LegoS32>(p_elapsed);
	m_volumeClickMs += elapsed;
	LegoS32 i;
	if (m_volumeDrag >= 0 && m_cursor) {
		LegoS32 x = m_cursor->m_originX + m_cursor->m_cursorX;
		SetVolume(m_volumeDrag, VolumeAt(m_volumeDrag, x), FALSE);
	}
	if (m_volumeClickDue && m_volumeClickMs >= c_volumeClickMs) {
		if (m_soundGroupBinding) {
			MenuSound_PlayVolumeStep(m_soundGroupBinding, m_volume[1]); // [library:audio]
		}
		m_volumeClickMs = 0;
		m_volumeClickDue = FALSE;
	}

	if (m_volumeHeldKey) {
		LegoS32 held = -1;
		for (i = 0; i < 2; i++) {
			if (VolumeRow(i)->GetStateFlags() & MenuIcon::c_flagSelected) {
				held = i;
			}
		}
		if (held < 0) {
			m_volumeHeldKey = 0;
			return;
		}
		m_volumeHeldMs += elapsed;
		if (m_volumeHeldMs >= c_volumeRepeatDelayMs) {
			m_volumeHeldMs = c_volumeRepeatDelayMs - c_volumeRepeatMs;
			LegoS32 value = m_volume[held] + m_volumeHeldDir * c_volumeKeyStep;
			if (value >= 0 && value <= 100) {
				SetVolume(held, value, TRUE);
			}
			else {
				SetVolume(held, value, FALSE); // clamp to the end without the bump sound on every repeat
			}
		}
	}
}

LegoBool32 OptionsScreenBase::HandleKeyDown(
	MenuWidget* p_root,
	InputEventQueue::Event* p_event,
	undefined4 p_x,
	undefined4 p_y
)
{
	LegoU32 key = p_event->m_keyCode;
	if (m_page == 0 && !m_navPending) {
		if (key == InputDevice::c_sourceMouse) {
			LegoS32 x = static_cast<LegoS32>(p_x);
			LegoS32 y = static_cast<LegoS32>(p_y);
			for (LegoS32 i = 0; i < 2; i++) {
				if (HitVolume(i, x, y)) {
					if (!(VolumeRow(i)->GetStateFlags() & MenuIcon::c_flagSelected)) {
						VolumeRow(i)->Select(0);
					}
					m_volumeDrag = i;
					SetVolume(i, VolumeAt(i, x), FALSE);
					return TRUE;
				}
			}
		}
		else if ((key & InputDevice::c_sourceMask) != InputDevice::c_sourceMouse) {
			for (LegoS32 i = 0; i < 2; i++) {
				OptionsRow* row = VolumeRow(i);
				if (!(row->GetStateFlags() & MenuIcon::c_flagSelected)) {
					continue;
				}
				undefined4 nav = row->TranslateNavigationEvent(key);
				LegoS32 dir = nav == (InputDevice::c_sourceJoystickButton | 0xa)   ? 1
							  : nav == (InputDevice::c_sourceJoystickButton | 0xb) ? -1
																				   : 0;
				if (!dir) {
					break;
				}
				if (!p_event->m_isRepeat) {
					SetVolume(i, m_volume[i] + dir * c_volumeKeyStep, TRUE);
					m_volumeHeldKey = static_cast<LegoS32>(key);
					m_volumeHeldDir = dir;
					m_volumeHeldMs = 0;
				}
				return TRUE;
			}
		}
	}
	return MenuGameScreen::HandleKeyDown(p_root, p_event, p_x, p_y);
}

LegoBool32 OptionsScreenBase::HandleKeyUp(
	MenuWidget* p_root,
	InputEventQueue::Event* p_event,
	undefined4 p_x,
	undefined4 p_y
)
{
	LegoU32 key = p_event->m_keyCode;
	if (m_volumeDrag >= 0 && key == InputDevice::c_sourceMouse) {
		LegoS32 index = m_volumeDrag;
		m_volumeDrag = -1;
		SetVolume(index, VolumeAt(index, static_cast<LegoS32>(p_x)), FALSE);
		if (m_soundGroupBinding) {
			MenuSound_PlayVolumeStep(m_soundGroupBinding, m_volume[index]); // [library:audio]
		}
		m_volumeClickDue = FALSE;
		return TRUE;
	}
	if (m_volumeHeldKey && static_cast<LegoS32>(key) == m_volumeHeldKey) {
		m_volumeHeldKey = 0;
		return TRUE;
	}
	return MenuGameScreen::HandleKeyUp(p_root, p_event, p_x, p_y);
}

LegoBool32 OptionsScreenBase::Draw(Rect* p_arg1, Rect* p_arg2)
{
	LegoBool32 result = MenuGameScreen::Draw(p_arg1, p_arg2);
	if (m_page != 0) {
		return result;
	}
	for (LegoS32 i = 0; i < 2; i++) {
		LegoBool32 selected = (VolumeRow(i)->GetStateFlags() & MenuIcon::c_flagSelected) != 0;
		LegoU32 color = selected ? c_volumeWhite : c_volumeGrey;
		LegoFloat cy = static_cast<LegoFloat>(m_volumeRowCenter[i]);
		LegoFloat left = static_cast<LegoFloat>(m_volumeTrackLeft);
		LegoFloat right = static_cast<LegoFloat>(m_volumeTrackRight);
		LegoFloat half = c_volumeTrackHeight * 0.5f;
		LegoFloat edge = 0.5f;
		// Track: a thin light edge, then the dark see-through groove.
		MiniwinStill_FillRounded(
			left - edge,
			cy - half - edge,
			right + edge,
			cy + half + edge,
			half + edge,
			c_volumeTrackEdge
		);
		MiniwinStill_FillRounded(left, cy - half, right, cy + half, half, c_volumeTrackColor);
		LegoFloat knobX = left + (right - left) * (m_volume[i] * 0.01f);
		if (knobX > left) {
			MiniwinStill_FillRounded(left, cy - half, knobX, cy + half, half, color);
		}
		// Knob: a 1x1 round plate seen from above (shadow, plate, stud ring).
		LegoFloat r = c_volumeKnobRadius * (m_volumeDrag == i ? 1.25f : selected ? 1.15f : 1.0f);
		MiniwinStill_FillRounded(knobX - r, cy - r + 2.0f, knobX + r, cy + r + 2.0f, r, 0x73000000);
		MiniwinStill_FillRounded(knobX - r, cy - r, knobX + r, cy + r, r, color);
		LegoFloat stud = r * 0.5f;
		LegoU32 ring = 0xff000000;
		for (LegoS32 shift = 0; shift < 24; shift += 8) {
			ring |= ((((color >> shift) & 0xff) * 84) / 100) << shift; // the stud's edge, 16% darker
		}
		MiniwinStill_FillRounded(knobX - stud, cy - stud, knobX + stud, cy + stud, stud, ring);
		LegoFloat inner = stud - r * 0.1f;
		MiniwinStill_FillRounded(knobX - inner, cy - inner, knobX + inner, cy + inner, inner, color);
	}
	return result;
}

#include "menu/screens/controlconfigscreen.h"

#include "app/coopcontrols.h"
#include "audio/soundgroupbinding.h"
#include "input/inputdevice.h"
#include "input/inputmanager.h"
#include "input/joystickdevice.h"
#include "input/keyboarddevice.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreencreateparams.h"

#include <miniwin/miniwinapp.h>
#include <string.h>

DECOMP_SIZE_ASSERT(ControlConfigScreen, 0x3360)

// GLOBAL: LEGORACERS 0x004c1fc0
static LegoU32 g_controlConfigBlockedEvents[] = {
	InputDevice::c_sourceKeyboard | 0x01,
	InputDevice::c_sourceKeyboard | 0xb7,
	InputDevice::c_sourceKeyboard | 0x46,
	InputDevice::c_sourceKeyboard | 0xc5,
	InputDevice::c_sourceKeyboard | 0x45,
	InputDevice::c_sourceKeyboard | 0xdb,
	InputDevice::c_sourceKeyboard | 0xdc,
	InputDevice::c_sourceKeyboard | 0xdd,
	InputDevice::c_sourceKeyboard | 0xde,
	InputDevice::c_sourceKeyboard | 0xdf,
	InputDevice::c_sourceKeyboard | 0xe3,
};

// [library:input] Row names for the log (controls.ini action names).
static const char* const c_rowNames[9] =
	{"left", "right", "accelerate", "brake", "powerup", "camera", "hud", "slide", "lookback"};

// [library:input] LegoRacers4K: the action shown on each row, top to bottom (Master's order,
// 2026-11-30): turn left, turn right, accelerate, brake, power slide, use power-up, look
// backwards, change camera view, toggle display. Row i is button 0x108 + i; the action numbers
// are the controls.ini / InputBindingState order (c_coopAction*).
static const LegoS32 c_rowActions[9] = {
	c_coopActionLeft,
	c_coopActionRight,
	c_coopActionAccelerate,
	c_coopActionBrake,
	c_coopActionSlide,
	c_coopActionPowerup,
	c_coopActionLookback,
	c_coopActionCamera,
	c_coopActionHud,
};

// The action of a row button, or -1 for any other widget.
static LegoS32 RowAction(const MenuIcon* p_button, const MenuIcon* p_firstRow)
{
	LegoS32 row = p_button->GetId() - p_firstRow->GetId();
	return row >= 0 && row < 9 ? c_rowActions[row] : -1;
}

// FUNCTION: LEGORACERS 0x0047a550
ControlConfigScreen::ControlConfigScreen()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x0047a6b0
ControlConfigScreen::~ControlConfigScreen()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x0047a7d0
void ControlConfigScreen::Reset()
{
	InputDevice** devices = m_devices;
	LegoS32* bindings = m_bindingIndices;

	m_deviceCount = 0;
	m_selectedDevice = 0;
	m_playerIndex = 0;
	m_awaitingButton = 0;
	m_savedButtonMapping = NULL;
	m_savedAxisMapping = NULL;
	::memset(m_padEvents, 0, sizeof(m_padEvents)); // [library:input]
	::memset(m_savedPadMappings, 0, sizeof(m_savedPadMappings));
	m_padsRaw = FALSE;
	for (LegoS32 i = 0; i < 4; i++) {
		m_shownPads[i] = -1;
	}
	m_swallowUpDevice = NULL;

	::memset(devices, 0, sizeof(m_devices));
	::memset(bindings, 0, sizeof(m_bindingIndices));

	::memset(m_ellipsisText, 0, sizeof(m_ellipsisText));

	for (LegoU32 i = 0; i < sizeOfArray(m_ellipsisText) - 1; i++) {
		m_ellipsisText[i] = '.';
	}

	MenuGameScreen::Reset();
}

// FUNCTION: LEGORACERS 0x0047a860
void ControlConfigScreen::CreateWidgets()
{
	CreateImage(&m_photoImage, 0x49, 0x49);
	// [library:config] LegoRacers4K: no device picker. The title is a two-entry selector that
	// cycles through the players' controls (keyboard).
	CreateCarousel(&m_deviceCarousel, 0x3e, 0x3b);
	CreateSelector(&m_deviceSelector, &m_deviceCarousel, 0x111, 0x4d);
	CreateTextLabel(&m_infoLabel, 0x3a, 0x3a, 0x17);
	CreateTextLabel(&m_deviceLabel, 0x3a, 0x3a, 0x18);
	m_deviceCarousel.AddItem(&m_infoLabel);
	m_deviceCarousel.AddItem(&m_deviceLabel);
	// Players 3 and 4: the Player 2 title with its digit changed.
	for (LegoS32 i = 0; i < 2; i++) {
		CreateTextLabel(&m_extraPlayerLabels[i], 0x3a, 0x3a, 0x18);
		const undefined2* source = m_menuTextStrings->GetStringBuffer(0x18);
		LegoS32 length = 0;
		LegoBool32 replaced = FALSE;
		for (; source && source[length] && length < 31; length++) {
			undefined2 c = source[length];
			if (!replaced && c == '2') {
				c = static_cast<undefined2>('3' + i);
				replaced = TRUE;
			}
			m_extraPlayerBuffers[i][length] = c;
		}
		m_extraPlayerBuffers[i][length] = 0;
		m_extraPlayerStrings[i].CopyFromBufSelection(m_extraPlayerBuffers[i], static_cast<undefined2>(length + 1));
		m_extraPlayerLabels[i].SetString(&m_extraPlayerStrings[i], 0);
		m_deviceCarousel.AddItem(&m_extraPlayerLabels[i]);
	}

	for (LegoU32 i = 0; i < 9; i++) {
		CreateTextButton(&m_eventButtons[i], i + 0x108, 0x42, 0x69);
		CreateTextLabel(&m_eventLabels[i], i + 0x116, 0x37, c_rowActions[i] + 0x69); // [library:input]
	}

	CreateTextButton(&m_backButton, 0x3f, 0x46, 0x1e);
}

// FUNCTION: LEGORACERS 0x0047a930
void ControlConfigScreen::PopulateDeviceCarousel()
{
	ReinitializeInputBindings();
	m_deviceCount = m_inputManager->GetJoystickCount();
	if (m_deviceCount > 2) {
		m_deviceCount = 2;
	}

	LegoS32 outputIndex = 0;
	LegoS32 i;
	for (i = 0; i < 2; i++) {
		JoystickDevice* device = m_inputManager->GetJoystick(i);
		if (device) {
			m_devices[outputIndex] = device;
			m_bindingIndices[outputIndex] = i;
			outputIndex++;
		}
	}

	if (m_inputManager->IsKeyboardAvailable()) {
		InputDevice* keyboard = m_inputManager->GetKeyboard();
		for (LegoU32 i = 2; i < 5; i++) {
			m_devices[m_deviceCount] = keyboard;
			m_bindingIndices[m_deviceCount] = i;
			m_deviceCount++;
		}
	}
}

// [library:config] LegoRacers4K: each player uses their own keyboard set (2 + player).
LegoS32 ControlConfigScreen::FindPlayerDevice(LegoU32 p_player)
{
	for (LegoU32 i = 0; i < m_deviceCount; i++) {
		if (m_devices[i] == m_inputManager->GetKeyboard() &&
			m_bindingIndices[i] == static_cast<LegoS32>(2 + p_player)) {
			return i;
		}
	}

	return m_selectedDevice;
}

// [library:config] LegoRacers4K: the player title with an arrow on either side, top right.
static void PlaceControlWidget(MenuWidget* p_widget, LegoS32 p_left, LegoS32 p_top, LegoS32 p_width, LegoS32 p_height)
{
	Rect rect;
	rect.m_left = p_left;
	rect.m_top = p_top;
	rect.m_right = p_left + p_width;
	rect.m_bottom = p_top + p_height;
	p_widget->SetRect(&rect);
}

// [library:config] A player title keeps its shape in every language: drawn at its natural size, or
// smaller (same proportions) when it is wider than the title box, and centred in the box.
static void PlaceControlTitle(MenuTextLabel* p_label, LegoS32 p_left, LegoS32 p_boxWidth, LegoS32 p_boxHeight)
{
	LegoS32 width;
	LegoS32 height;
	p_label->MeasureNaturalSize(&width, &height);
	if (width <= 0 || height <= 0) {
		PlaceControlWidget(p_label, p_left, 0, p_boxWidth, p_boxHeight);
		return;
	}
	// Never bigger than the English title (PLAYER 1 CONTROLS) fills the box, so short titles match it.
	LegoFloat scale = 0.65f;
	if (static_cast<LegoFloat>(width) * scale > static_cast<LegoFloat>(p_boxWidth)) {
		scale = static_cast<LegoFloat>(p_boxWidth) / static_cast<LegoFloat>(width);
	}
	if (height > p_boxHeight && static_cast<LegoFloat>(p_boxHeight) / static_cast<LegoFloat>(height) < scale) {
		scale = static_cast<LegoFloat>(p_boxHeight) / static_cast<LegoFloat>(height);
	}
	LegoS32 newWidth = static_cast<LegoS32>(static_cast<LegoFloat>(width) * scale);
	LegoS32 newHeight = static_cast<LegoS32>(static_cast<LegoFloat>(height) * scale);
	p_label->SetTextScale(scale);
	PlaceControlWidget(
		p_label,
		p_left + ((p_boxWidth - newWidth) >> 1),
		(p_boxHeight - newHeight) >> 1,
		newWidth,
		newHeight
	);
}

void ControlConfigScreen::LayoutPlayerSelector()
{
	const LegoS32 arrowWidth = 32;
	const LegoS32 arrowGap = 8;
	const LegoS32 titleWidth = 420;
	const LegoS32 titleHeight = 48;
	const LegoS32 selectorWidth = titleWidth + 2 * (arrowWidth + arrowGap);
	const LegoS32 selectorLeft = 320 - (selectorWidth >> 1); // centred

	PlaceControlWidget(&m_deviceSelector, selectorLeft, 14, selectorWidth, titleHeight);
	PlaceControlWidget(&m_deviceSelector.GetPrevButton(), 0, (titleHeight - arrowWidth) >> 1, arrowWidth, arrowWidth);
	PlaceControlWidget(
		&m_deviceSelector.GetNextButton(),
		selectorWidth - arrowWidth,
		(titleHeight - arrowWidth) >> 1,
		arrowWidth,
		arrowWidth
	);
	PlaceControlWidget(&m_deviceCarousel, arrowWidth + arrowGap, 0, titleWidth, titleHeight);
	PlaceControlTitle(&m_infoLabel, 0, titleWidth, titleHeight);
	PlaceControlTitle(&m_deviceLabel, titleWidth, titleWidth, titleHeight);
	PlaceControlTitle(&m_extraPlayerLabels[0], 2 * titleWidth, titleWidth, titleHeight);
	PlaceControlTitle(&m_extraPlayerLabels[1], 3 * titleWidth, titleWidth, titleHeight);

	// The key column and FINISH follow the real left edge on a wide screen.
	LegoS32 shift = MiniwinGetWideExtra();
	for (LegoS32 i = 0; i < sizeOfArray(m_eventButtons); i++) {
		Rect rect = *m_eventButtons[i].GetRect();
		rect.m_left -= shift;
		rect.m_right -= shift;
		m_eventButtons[i].SetRect(&rect);
	}
	// [library:input] The action names sit right-aligned at the real right edge, so the key /
	// pad text on the left has room ("RIGHT CTRL / RSTICKRIGHT").
	for (LegoS32 i = 0; i < sizeOfArray(m_eventLabels); i++) {
		Rect rect = *m_eventLabels[i].GetRect();
		LegoS32 width = rect.m_right - rect.m_left;
		rect.m_right = 640 + shift - 24;
		rect.m_left = rect.m_right - width;
		m_eventLabels[i].SetRect(&rect);
	}
	Rect back = *m_backButton.GetRect();
	back.m_left -= shift;
	back.m_right -= shift;
	m_backButton.SetRect(&back);
}

// FUNCTION: LEGORACERS 0x0047aaa0
LegoBool32 ControlConfigScreen::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	if (p_createParams->m_menuId == 0x0b) {
		m_playerIndex = 1;
	}

	p_createParams->m_menuId = 9;
	if (!MenuGameScreen::Initialize(p_context, p_createParams)) {
		return FALSE;
	}

	PopulateDeviceCarousel();
	for (LegoS32 i = 0; i < 4; i++) {
		CoopControls_GetPresetEvents(c_coopPresetKeyboard1 + i, m_keyEvents[i]); // [library:config]
	}
	ReloadPadEvents(); // [library:input]
	m_selectedDevice = FindPlayerDevice(m_playerIndex);
	LayoutPlayerSelector();
	m_deviceCarousel.SetSelection(m_playerIndex);
	m_deviceSelector.Select(4);
	Update(0);

	return TRUE;
}

// FUNCTION: LEGORACERS 0x0047ab60
void ControlConfigScreen::Navigate()
{
	if (m_playerIndex < 2) { // [library:config] the save state only has players 1 and 2
		m_context->m_saveSystem.GetGameState().SelectInputBinding(m_playerIndex, m_bindingIndices[m_selectedDevice]);
	}
	m_context->m_menuStack.Pop();
	m_context->m_menuStack.Push(0x30);
}

// FUNCTION: LEGORACERS 0x0047abb0
void ControlConfigScreen::OnWidgetValueChanged(MenuWidget* p_source)
{
	if (p_source == &m_deviceSelector) {
		m_playerIndex = m_deviceCarousel.GetSelectedIndex();
		m_selectedDevice = FindPlayerDevice(m_playerIndex);
	}
}

// FUNCTION: LEGORACERS 0x0047abd0
void ControlConfigScreen::OnIconFocused(MenuIcon* p_source)
{
	LegoS32 eventIndex = RowAction(p_source, &m_eventButtons[0]); // [library:input]

	if (eventIndex >= 0 && static_cast<LegoU32>(eventIndex) <= 8) {
		EndAwaiting(); // [library:input] another row may still be waiting
		BeginRawPads();
		InputDevice* device = m_devices[m_selectedDevice];
		m_savedButtonMapping = device->GetCustomButtonMapping();
		m_savedAxisMapping = device->GetCustomAxisMapping();
		device->SetEventMappings(NULL, NULL);
		if (m_playerIndex < 2) { // [library:config]
			m_context->m_saveSystem.GetGameState().SetInputEvent(m_bindingIndices[m_selectedDevice], eventIndex, 0);
		}
		m_awaitingButton = p_source;
		m_swallowUpDevice = NULL;
		SDL_Log("Controls: waiting for player %d %s", m_playerIndex + 1, c_rowNames[eventIndex]); // [library:input]
	}
}

// FUNCTION: LEGORACERS 0x0047ac60
void ControlConfigScreen::OnIconUnfocused(MenuWidget* p_source)
{
	if (p_source == &m_backButton) {
		EndAwaiting(); // [library:input] never leave the pads unmapped
		m_nextMenuId = 8;
		m_navPending = TRUE;
	}

	m_clickedWidget = p_source;
}

// FUNCTION: LEGORACERS 0x0047ac90
LegoBool32 ControlConfigScreen::HandleKeyDown(MenuWidget*, InputEventQueue::Event* p_item, undefined4, undefined4)
{
	GameState& state = m_context->m_saveSystem.GetGameState();
	LegoS32 selectedDeviceIndex = m_selectedDevice;
	InputDevice* device = m_devices[selectedDeviceIndex];
	LegoS32 entryIndex = m_bindingIndices[selectedDeviceIndex];
	LegoU32 keyCode = p_item->m_keyCode;
	LegoU32 source = keyCode & InputDevice::c_sourceMask;

	if (!m_navPending) {
		if (!m_awaitingButton) {
			return FALSE;
		}

		// [library:input] LegoRacers4K: any key, or any button / stick / trigger on any pad.
		// Keys go to the player's keyboard set, pad input to their pad ([gamepadN]); Esc cancels.
		// Only a fresh press counts: a key, button or trigger already held when the row started
		// waiting (the press that opened the row, say) only sends repeats, which are ignored.
		if (p_item->m_isRepeat) {
			return TRUE;
		}
		if (keyCode == (InputDevice::c_sourceKeyboard | 0x01)) {
			if (m_playerIndex < 2) {
				LegoS32 action = RowAction(m_awaitingButton, &m_eventButtons[0]);
				state.SetInputEvent(entryIndex, action, m_keyEvents[m_playerIndex][action]);
			}
			EndAwaiting();
			return TRUE;
		}

		if (source == InputDevice::c_sourceJoystickButton || source == InputDevice::c_sourceJoystickAxisButton ||
			source == InputDevice::c_sourceKeyboard) {
			if (source == InputDevice::c_sourceKeyboard) {
				for (LegoU32 i = 0; i < sizeOfArray(g_controlConfigBlockedEvents); i++) {
					if (keyCode == g_controlConfigBlockedEvents[i]) {
						m_soundGroupBinding->PlaySoundByIndex(8);
						return TRUE;
					}
				}
			}

			LegoS32 eventIndex = RowAction(m_awaitingButton, &m_eventButtons[0]); // [library:input]
			if (source == InputDevice::c_sourceKeyboard) {
				if (m_playerIndex < 2) {
					state.SetInputEvent(entryIndex, eventIndex, keyCode);
				}
				if (m_playerIndex < 4) {
					m_keyEvents[m_playerIndex][eventIndex] = keyCode;
					CoopControls_SetKeyboardEvent(m_playerIndex, eventIndex, keyCode);
					SDL_Log(
						"Controls: player %d %s = key %s",
						m_playerIndex + 1,
						c_rowNames[eventIndex],
						MiniwinInput_KeyNameFromDik(static_cast<int>(keyCode & 0xff))
					);
				}
			}
			else {
				if (m_playerIndex < 2) {
					state.SetInputEvent(entryIndex, eventIndex, m_keyEvents[m_playerIndex][eventIndex]);
				}
				// The pad pressed becomes this player's pad (taken from anyone else who had it).
				LegoS32 pad = -1;
				for (LegoS32 slot = 0; slot < 4; slot++) {
					if (m_inputManager->FindJoystickByDeviceId(slot) == p_item->m_device) {
						pad = slot;
					}
				}
				if (pad >= 0 && m_playerIndex < 4) {
					CoopControls_AssignPad(m_playerIndex, pad);
					CoopControls_SetPadEvent(pad, eventIndex, keyCode);
					ReloadPadEvents();
					char padName[24];
					CoopControls_GetPadEventName(keyCode, padName, sizeof(padName));
					SDL_Log(
						"Controls: player %d %s = Ctrl %d - %s",
						m_playerIndex + 1,
						c_rowNames[eventIndex],
						pad + 1,
						padName
					);
				}
			}
			(void) device;
			// The release of this press must not reach the menu: with the menu's pad mapping
			// back, it would click the row again and start another wait.
			m_swallowUpDevice = p_item->m_device;
			EndAwaiting();
		}
	}

	return TRUE;
}

// FUNCTION: LEGORACERS 0x0047ad90
LegoBool32 ControlConfigScreen::HandleKeyUp(MenuWidget*, InputEventQueue::Event* p_item, undefined4, undefined4)
{
	if (m_navPending) {
		return TRUE;
	}

	// [library:input] Test log (RACERS_INPUT_LOG): stick / trigger releases, so scripted tests can
	// check that letting go of a trigger reaches the game.
	if (p_item && SDL_getenv("RACERS_INPUT_LOG") &&
		(p_item->m_keyCode & InputDevice::c_sourceMask) == InputDevice::c_sourceJoystickAxisButton) {
		for (LegoS32 slot = 0; slot < 4; slot++) {
			if (m_inputManager->FindJoystickByDeviceId(slot) == p_item->m_device) {
				char name[24];
				CoopControls_GetPadEventName(p_item->m_keyCode, name, sizeof(name));
				SDL_Log("Controls: released Ctrl %d - %s", slot + 1, name);
			}
		}
	}

	// [library:input] Eat the release of the press that just set a key.
	if (m_swallowUpDevice && p_item && p_item->m_device == m_swallowUpDevice && !m_awaitingButton) {
		m_swallowUpDevice = NULL;
		return TRUE;
	}

	return MenuEventResult(m_awaitingButton);
}

// FUNCTION: LEGORACERS 0x0047adb0
void ControlConfigScreen::RefreshEventTexts()
{
	for (LegoS32 i = 0; i < sizeOfArray(m_eventButtons); i++) {
		m_eventTexts[i].CopyFromBufSelection(m_ellipsisText, 0);

		if (!(m_eventButtons[i].GetStateFlags() & MenuIcon::c_flagFocused) && m_playerIndex < 4) {
			// [library:input] LegoRacers4K: "KEY / PAD BUTTON" from the player's sets in controls.ini.
			char text[64] = "";
			LegoS32 action = c_rowActions[i];
			LegoU32 key = m_keyEvents[m_playerIndex][action];
			LegoU32 pad = m_shownPads[m_playerIndex] >= 0 ? m_padEvents[m_playerIndex][action] : 0;
			if ((key & InputDevice::c_sourceMask) == InputDevice::c_sourceKeyboard && key) {
				// Short forms keep "KEY / PAD" inside the row: R CTRL, L SHIFT, KP 8.
				const char* name = MiniwinInput_KeyNameFromDik(static_cast<int>(key & 0xff));
				if (SDL_strncasecmp(name, "Right ", 6) == 0) {
					SDL_snprintf(text, sizeof(text), "R %s", name + 6);
				}
				else if (SDL_strncasecmp(name, "Left ", 5) == 0) {
					SDL_snprintf(text, sizeof(text), "L %s", name + 5);
				}
				else if (SDL_strncasecmp(name, "Keypad ", 7) == 0) {
					SDL_snprintf(text, sizeof(text), "KP %s", name + 7);
				}
				else {
					SDL_strlcpy(text, name, sizeof(text));
				}
			}
			if (pad) {
				char padName[24];
				CoopControls_GetPadEventName(pad, padName, sizeof(padName));
				char padText[40];
				SDL_snprintf(padText, sizeof(padText), "CTRL %d - %s", m_shownPads[m_playerIndex] + 1, padName);
				if (text[0]) {
					SDL_strlcat(text, " / ", sizeof(text));
				}
				SDL_strlcat(text, padText, sizeof(text));
			}
			if (text[0]) {
				LegoS32 n = 0;
				for (; text[n] && n < 63; n++) {
					m_rowBuffers[i][n] = static_cast<undefined2>(SDL_toupper(static_cast<unsigned char>(text[n])));
				}
				m_rowBuffers[i][n] = 0;
				m_eventTexts[i].CopyFromBufSelection(m_rowBuffers[i], 0);
			}
		}

		m_eventButtons[i].SetText(&m_eventTexts[i]);
		// [library:input] Long "KEY / CTRL N - PAD" text shrinks to stop short of the action name.
		m_eventButtons[i].FitTextRight(m_eventLabels[i].GetRect()->m_left - 12);
	}
}

void ControlConfigScreen::ReloadPadEvents()
{
	for (LegoU32 player = 0; player < 4; player++) {
		// The pad shown: one given to the player here (named in [players], even while it is
		// unplugged), else their automatic pad while it is plugged in.
		LegoS32 pad = CoopControls_GetPlayerPad(player, TRUE);
		if (pad < 0) {
			pad = CoopControls_GetPlayerPad(player);
			if (pad >= 0 && !(MiniwinGamepad_ConnectedMask() & (1 << pad))) {
				pad = -1;
			}
		}
		m_shownPads[player] = pad;
		if (pad >= 0) {
			CoopControls_GetPresetEvents(c_coopPresetGamepad1 + pad, m_padEvents[player]);
		}
		else {
			::memset(m_padEvents[player], 0, sizeof(m_padEvents[player]));
		}
	}
}

void ControlConfigScreen::BeginRawPads()
{
	if (m_padsRaw) {
		return;
	}
	for (LegoS32 i = 0; i < m_inputManager->GetJoystickCount() && i < 4; i++) {
		JoystickDevice* joystick = m_inputManager->GetJoystick(i);
		if (joystick) {
			m_savedPadMappings[i][0] = joystick->GetCustomButtonMapping();
			m_savedPadMappings[i][1] = joystick->GetCustomAxisMapping();
			joystick->SetEventMappings(NULL, NULL);
		}
	}
	m_padsRaw = TRUE;
}

void ControlConfigScreen::EndAwaiting()
{
	if (m_padsRaw) {
		for (LegoS32 i = 0; i < m_inputManager->GetJoystickCount() && i < 4; i++) {
			JoystickDevice* joystick = m_inputManager->GetJoystick(i);
			if (joystick) {
				joystick->SetEventMappings(m_savedPadMappings[i][0], m_savedPadMappings[i][1]);
			}
		}
		m_padsRaw = FALSE;
	}
	if (m_awaitingButton) {
		m_devices[m_selectedDevice]->SetEventMappings(m_savedButtonMapping, m_savedAxisMapping);
		MenuIcon* button = m_awaitingButton;
		m_awaitingButton = NULL;
		button->Unfocus(0);
	}
}

// FUNCTION: LEGORACERS 0x0047aeb0
LegoBool32 ControlConfigScreen::Update(undefined4 p_source)
{
	RefreshEventTexts();

	// [library:input] Hovering or clicking anywhere in a key's row selects that key: stretch each
	// button's hit rectangle to the right edge (SetText resets it, so every frame).
	for (LegoS32 i = 0; i < sizeOfArray(m_eventButtons); i++) {
		Rect rect = *m_eventButtons[i].GetRect();
		rect.m_right = 640 + MiniwinGetWideExtra();
		m_eventButtons[i].SetRectRaw(rect);
	}

	if (m_devices[m_selectedDevice]->GetDeviceType() == 3) {
		m_eventButtons[0].Enable(0);
		m_eventButtons[1].Enable(0);
	}
	else {
		m_eventButtons[0].Disable(0);
		m_eventButtons[1].Disable(0);
	}

	return MenuGameScreen::Update(p_source);
}

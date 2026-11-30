#include "menu/widgets/menutextbutton.h"

#include "font/golfont.h"
#include "golstringtable.h"
#include "image/golimage.h"
#include "input/inputdevice.h"
#include "menu/portlayout.h"

#include <string.h>

DECOMP_SIZE_ASSERT(MenuTextButton, 0x2f0)
DECOMP_SIZE_ASSERT(MenuTextButton::CreateParams, 0xe0)

// FUNCTION: LEGORACERS 0x00482390
MenuTextButton::MenuTextButton()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x00482420
MenuTextButton::~MenuTextButton()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x00482490
void MenuTextButton::Reset()
{
	m_styleEntry = NULL;
	m_maxTextWidth = 0;
	::memset(m_stateFonts, 0, sizeof(m_stateFonts) + sizeof(m_stateImages) + sizeof(m_stateColors));
	::memset(m_unk0x2e0, 0, sizeof(m_unk0x2e0));
	MenuIcon::Reset();
}

// FUNCTION: LEGORACERS 0x004824d0
LegoBool32 MenuTextButton::CreateImage(CreateParams* p_createParams)
{
	MenuImage::CreateParams createParams;
	::memset(&createParams, 0, sizeof(createParams));
	::memcpy(&createParams, p_createParams, sizeof(MenuWidget::CreateParams));

	::memset(&createParams.m_rect, 0, sizeof(createParams.m_rect));
	createParams.m_flags |= 1;
	createParams.m_image = m_stateImages[0];
	createParams.m_parent = this;
	createParams.m_color = m_stateImageColors[0];

	return m_image.Create(&createParams);
}

// FUNCTION: LEGORACERS 0x00482540
LegoBool32 MenuTextButton::CreateLabel(CreateParams* p_createParams, MenuStyleTable::TextButtonStyle*)
{
	GolString string;
	MenuTextLabel::CreateParams createParams;
	::memset(&createParams, 0, sizeof(createParams));
	::memcpy(&createParams, p_createParams, sizeof(MenuWidget::CreateParams));

	p_createParams->m_stringTable->CopyStringByIndex(&string, p_createParams->m_stringId);

	Rect source;
	p_createParams->m_stateFonts[0]->MeasureString(&string, &source.m_right, &source.m_bottom);

	if (m_maxTextWidth && source.m_right > m_maxTextWidth) {
		source.m_right = m_maxTextWidth;
	}

	source.m_top = 0;
	source.m_left = 0;
	source.m_bottom = m_image.GetRect()->m_bottom - m_image.GetRect()->m_top;

	MeasureText(m_stateFonts[m_visualStateIndex], &string, &source, &createParams.m_rect, 0);

	LegoS32 right = m_image.GetRect()->m_right;
	createParams.m_rect.m_left += right;
	createParams.m_rect.m_right += right;
	createParams.m_flags |= 1;
	createParams.m_stringId = p_createParams->m_stringId;
	createParams.m_stringTable = p_createParams->m_stringTable;
	createParams.m_font = m_stateFonts[0];
	createParams.m_color = m_stateColors[0];
	createParams.m_flags |= 2;
	createParams.m_parent = this;
	m_textStyle.m_centered = 0;

	return m_label.Create(&createParams, &m_textStyle);
}

// FUNCTION: LEGORACERS 0x004826c0
LegoBool32 MenuTextButton::Create(CreateParams* p_createParams, MenuStyleTable::TextButtonStyle* p_styleEntry)
{
	Destroy();

	m_styleEntry = p_styleEntry;
	LegoS32 maxWidth;
	if (p_createParams->m_hasMaxTextWidth) {
		maxWidth = p_createParams->m_maxTextWidth;
	}
	else {
		maxWidth = p_styleEntry->m_maxTextWidth;
	}

	m_maxTextWidth = maxWidth;
	::memcpy(
		m_stateFonts,
		p_createParams->m_stateFonts,
		sizeof(m_stateFonts) + sizeof(m_stateImages) + sizeof(m_stateColors)
	);

	if (MenuIcon::Create(p_createParams, p_styleEntry) && CreateImage(p_createParams) &&
		CreateLabel(p_createParams, p_styleEntry)) {
		SetRect(&p_createParams->m_rect);
		ApplyBackFont();         // [library:config]
		UseStandardTextColors(); // [library:config]
		return TRUE;
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x00482760
LegoBool32 MenuTextButton::Destroy()
{
	MenuWidget* labelWidget = &m_label;
	labelWidget->Destroy();

	MenuWidget* imageWidget = &m_image;
	imageWidget->Destroy();

	return MenuIcon::Destroy();
}

// FUNCTION: LEGORACERS 0x00482790
void MenuTextButton::SetTextByIndex(undefined4 p_stringId)
{
	m_label.SetStringByIndex(static_cast<undefined2>(p_stringId), TRUE);
	UseBackText();   // [library:config]
	ApplyBackFont(); // [library:config]

	if (m_maxTextWidth && m_label.GetRect()->m_right - m_label.GetRect()->m_left > m_maxTextWidth) {
		Rect rect;
		rect.m_top = m_label.GetRect()->m_top;
		rect.m_left = m_label.GetRect()->m_left;
		rect.m_bottom = m_label.GetRect()->m_bottom;
		rect.m_right = rect.m_left + m_maxTextWidth;
		m_label.SetRect(&rect);
	}

	SetRect(&m_rect);
}

// FUNCTION: LEGORACERS 0x00482810
void MenuTextButton::SetText(GolString* p_string)
{
	m_label.SetString(p_string, TRUE);
	UseBackText();   // [library:config]
	ApplyBackFont(); // [library:config]

	if (m_maxTextWidth && m_label.GetRect()->m_right - m_label.GetRect()->m_left > m_maxTextWidth) {
		Rect rect;
		rect.m_top = m_label.GetRect()->m_top;
		rect.m_left = m_label.GetRect()->m_left;
		rect.m_bottom = m_label.GetRect()->m_bottom;
		rect.m_right = rect.m_left + m_maxTextWidth;
		m_label.SetRect(&rect);
	}

	SetRect(&m_rect);
}

// [library:config] LegoRacers4K: draws the text larger and grows the label and the button's
// selection box with it (one thing, so the clickable area always matches the text). The button
// keeps its vertical centre, so row spacing is unchanged.
void MenuTextButton::SetTextScale(LegoFloat p_scale)
{
	Rect label = *m_label.GetRect();
	LegoS32 width = static_cast<LegoS32>(static_cast<LegoFloat>(label.m_right - label.m_left) * p_scale);
	LegoS32 height = static_cast<LegoS32>(static_cast<LegoFloat>(label.m_bottom - label.m_top) * p_scale);
	label.m_right = label.m_left + width;
	label.m_bottom = label.m_top + height;
	m_label.SetRect(&label);
	m_label.SetTextScale(p_scale);

	LegoS32 centerY = (m_rect.m_top + m_rect.m_bottom) >> 1;
	Rect rect = m_rect;
	rect.m_right = label.m_right + rect.m_left;
	LegoS32 boxHeight =
		label.m_bottom > (m_rect.m_bottom - m_rect.m_top) ? label.m_bottom : (m_rect.m_bottom - m_rect.m_top);
	rect.m_top = centerY - (boxHeight >> 1);
	rect.m_bottom = rect.m_top + boxHeight;
	m_rect = rect;
}

// [library:config] See the header.
void MenuTextButton::FitTextRight(LegoS32 p_right)
{
	LegoS32 left = m_rect.m_left + m_label.GetRect()->m_left;
	LegoS32 width = m_label.GetRect()->m_right - m_label.GetRect()->m_left;
	if (width > 0 && left + width > p_right && p_right > left + 16) {
		SetTextScale(static_cast<LegoFloat>(p_right - left) / static_cast<LegoFloat>(width));
	}
}

// [library:config] See the header.
LegoFloat MenuTextButton::FitScaleRight(LegoS32 p_right)
{
	LegoS32 left = m_rect.m_left + m_label.GetRect()->m_left;
	LegoS32 width = m_label.GetRect()->m_right - m_label.GetRect()->m_left;
	if (width > 0 && left + width > p_right && p_right > left + 16) {
		return static_cast<LegoFloat>(p_right - left) / static_cast<LegoFloat>(width);
	}
	return 1.0f;
}

// [library:config] See the header.
void MenuTextButton::SetTextScaleCentered(LegoFloat p_scale, LegoFloat p_baseScale)
{
	LegoS32 height = m_label.GetRect()->m_bottom - m_label.GetRect()->m_top;
	SetTextScale(p_scale);
	LegoS32 drop = static_cast<LegoS32>(static_cast<LegoFloat>(height) * (p_baseScale - p_scale) * 0.5f);
	if (drop != 0) {
		Rect label = *m_label.GetRect();
		label.m_top += drop;
		label.m_bottom += drop;
		m_label.SetRect(&label);
	}
}

// [library:config] See the header.
static GolFont* s_backFont = NULL;
static GolFont* s_backSizeFont = NULL;

// Buttons that answer Esc (every back, cancel and finish button) all read BACK (ESC).
void MenuTextButton::UseBackText()
{
	if (m_unk0x1a4 != (InputDevice::c_sourceKeyboard | 0x01)) {
		return;
	}
	static const char c_back[] = "BACK (ESC)";
	static undefined2 s_buffer[sizeof(c_back)];
	static GolString s_back;
	for (LegoS32 i = 0; i < (LegoS32) sizeof(c_back); i++) {
		s_buffer[i] = static_cast<LegoU8>(c_back[i]);
	}
	s_back.CopyFromBufSelection(s_buffer, sizeof(c_back));
	m_label.SetString(&s_back, TRUE);
	UseTextOnly();
}

// Text only: no icon (arrow, X, check mark), and the label starts at the button's left.
void MenuTextButton::UseTextOnly()
{
	m_image.ClearFlags(2);
	Rect image = *m_image.GetRect();
	image.m_right = image.m_left;
	m_image.SetRect(&image);
	Rect label = *m_label.GetRect();
	label.m_right -= label.m_left;
	label.m_left = 0;
	m_label.SetRect(&label);
}

void MenuTextButton::SetBackFont(GolFont* p_font, GolFont* p_sizeFont)
{
	s_backFont = p_font;
	s_backSizeFont = p_sizeFont;
}

void MenuTextButton::ApplyBackFont()
{
	GolFont* original = m_styleEntry ? m_styleEntry->m_stateFonts[0] : NULL;
	if (!s_backFont || !original || original == s_backFont) {
		return;
	}
	GolString* text = m_label.GetString();
	const undefined2* chars = text->FromCursor(0);
	if (!chars) {
		return;
	}
	while (*chars == ' ') {
		chars++;
	}
	static const char c_back[] = "BACK (";
	for (LegoS32 i = 0; c_back[i]; i++) {
		if (chars[i] != static_cast<LegoU8>(c_back[i])) {
			return;
		}
	}
	LegoS32 width;
	LegoS32 originalHeight;
	LegoS32 backHeight;
	// Every BACK (ESC) has the same size: measured against one button font (the usual back
	// button style's) when the screen has it, else this button's own.
	(s_backSizeFont ? s_backSizeFont : original)->MeasureString("B", &width, &originalHeight);
	s_backFont->MeasureString("B", &width, &backHeight);
	if (originalHeight <= 0 || backHeight <= 0) {
		return;
	}
	for (LegoS32 i = 0; i < 6; i++) {
		m_stateFonts[i] = s_backFont;
	}
	m_label.SetFont(s_backFont);
	GolString copy;
	copy.CopyFromGolString(text);
	m_label.SetString(&copy, TRUE);
	// A little smaller than the button font: it reads larger in the title font.
	SetTextScale(0.78f * static_cast<LegoFloat>(originalHeight) / static_cast<LegoFloat>(backHeight));
}

// FUNCTION: LEGORACERS 0x00482890
void MenuTextButton::SetRect(Rect* p_rect)
{
	LegoU8 flags = m_flags;
	Rect rect = *p_rect;

	if (flags & 1) {
		rect.m_right = m_label.GetRect()->m_right + rect.m_left;
		rect.m_bottom = m_stateImages[0]->GetHeight() + rect.m_top;
		PlaceInBackCorner(&rect); // [library:config]
		MenuIcon::SetRect(&rect);
	}
}

// [library:config] LegoRacers4K: a BACK (ESC) button (Esc hotkey) always sits in the shared
// bottom-left spot (PortLayout::c_backMargin), whatever rectangle its screen gives it, so it is in
// the same place on every menu screen. The letters, not the button box, are measured: their left
// edge is the label's left, their bottom the label's bottom less the font's space under the
// letters (c_backTextBelow game pixels, measured on 1280x720 shots; BACK (ESC) has one size).
void MenuTextButton::PlaceInBackCorner(Rect* p_rect)
{
	if (m_unk0x1a4 != (InputDevice::c_sourceKeyboard | 0x01)) {
		return;
	}
	const LegoS32 c_backTextBelow = 3;
	const Rect* label = m_label.GetRect();
	LegoS32 textBottom = label->m_bottom - c_backTextBelow;
	LegoS32 left = PortLayout::ScreenLeft() + PortLayout::c_backMargin - label->m_left;
	LegoS32 top = 480 - PortLayout::c_backMargin - textBottom;
	p_rect->m_right += left - p_rect->m_left;
	p_rect->m_bottom += top - p_rect->m_top;
	p_rect->m_left = left;
	p_rect->m_top = top;
}

// FUNCTION: LEGORACERS 0x004828f0
void MenuTextButton::SetIconEventHandler(MenuScreenInterface* p_eventHandler)
{
	MenuIcon::SetIconEventHandler(p_eventHandler);
	m_image.SetEventHandler(p_eventHandler);
	m_label.SetEventHandler(p_eventHandler);
}

// FUNCTION: LEGORACERS 0x00482910
MenuWidget* MenuTextButton::DrawSelf(Rect*, Rect*)
{
	m_image.SetImage(m_stateImages[m_visualStateIndex]);
	m_image.SetColor(&m_stateImageColors[m_visualStateIndex]);
	m_label.SetFont(m_stateFonts[m_visualStateIndex]);
	m_label.SetColor(&m_stateColors[m_visualStateIndex]);

	return NULL;
}

// FUNCTION: LEGORACERS 0x00482980
MenuWidget* MenuTextButton::OnKeyUp(InputEventQueue::Event* p_item, undefined4 p_cursorX, undefined4 p_cursorY)
{
	return MenuIcon::OnKeyUp(p_item, p_cursorX, p_cursorY);
}

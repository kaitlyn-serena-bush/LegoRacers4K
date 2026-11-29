#ifndef PORTLAYOUT_H
#define PORTLAYOUT_H

// [library:config] LegoRacers4K: small layout helpers shared by the port's menu changes.

#include "golstring.h"
#include "menu/widgets/menuwidget.h"
#include "render/rectangle.h"

#include <miniwin/miniwinapp.h>

namespace PortLayout
{

// The game's strings are 16-bit; p_buffer must outlive p_string (the string keeps pointing at it).
inline void SetAscii(GolString* p_string, undefined2* p_buffer, const char* p_text)
{
	LegoS32 length = 0;
	for (; p_text[length]; length++) {
		p_buffer[length] = static_cast<LegoU8>(p_text[length]);
	}
	p_buffer[length] = 0;
	p_string->CopyFromBufSelection(p_buffer, static_cast<undefined2>(length + 1));
}

inline void MoveTo(MenuWidget* p_widget, LegoS32 p_left, LegoS32 p_top)
{
	Rect rect = *p_widget->GetRect();
	rect.m_right += p_left - rect.m_left;
	rect.m_bottom += p_top - rect.m_top;
	rect.m_left = p_left;
	rect.m_top = p_top;
	p_widget->SetRect(&rect);
}

inline void MoveBy(MenuWidget* p_widget, LegoS32 p_dx, LegoS32 p_dy)
{
	const Rect* rect = p_widget->GetRect();
	MoveTo(p_widget, rect->m_left + p_dx, rect->m_top + p_dy);
}

// The real left screen edge (in game x; the widescreen sides are at x < 0).
inline LegoS32 ScreenLeft()
{
	return -MiniwinGetWideExtra();
}

// BACK (ESC) in the real bottom-left corner, as on every screen.
inline void PlaceBack(MenuWidget* p_back)
{
	MoveTo(p_back, 3 + ScreenLeft(), 446);
}

// Draws a label's text at p_scale of its size, centred on p_centerX and on its old vertical centre.
inline void ScaleTitle(MenuWidget* p_title, LegoFloat p_scale, LegoS32 p_centerX)
{
	Rect rect = *p_title->GetRect();
	LegoS32 width = static_cast<LegoS32>(static_cast<LegoFloat>(rect.m_right - rect.m_left) * p_scale);
	LegoS32 height = static_cast<LegoS32>(static_cast<LegoFloat>(rect.m_bottom - rect.m_top) * p_scale);
	LegoS32 middle = (rect.m_top + rect.m_bottom) >> 1;
	p_title->SetTextScale(p_scale);
	rect.m_left = p_centerX - (width >> 1);
	rect.m_right = rect.m_left + width;
	rect.m_top = middle - (height >> 1);
	rect.m_bottom = rect.m_top + height;
	p_title->SetRect(&rect);
}

} // namespace PortLayout

#endif // PORTLAYOUT_H

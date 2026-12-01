#ifndef PORTLAYOUT_H
#define PORTLAYOUT_H

// [library:config] LegoRacers4K: small layout helpers shared by the port's menu changes.

#include "golstring.h"
#include "menu/widgets/menuwidget.h"
#include "render/rectangle.h"

#include <SDL3/SDL_log.h>
#include <miniwin/miniwinapp.h>

namespace PortLayout
{

// The game's strings are 16-bit; p_buffer must outlive p_string (the string keeps pointing at it).
// p_capacity is p_buffer's length in characters: longer text is cut to fit.
inline void SetAscii(GolString* p_string, undefined2* p_buffer, LegoU32 p_capacity, const char* p_text)
{
	LegoU32 length = 0;
	for (; p_text[length] && length + 1 < p_capacity; length++) {
		p_buffer[length] = static_cast<LegoU8>(p_text[length]);
	}
	p_buffer[length] = 0;
	p_string->CopyFromBufSelection(p_buffer, static_cast<undefined2>(length + 1));
}

template <LegoU32 N>
inline void SetAscii(GolString* p_string, undefined2 (&p_buffer)[N], const char* p_text)
{
	SetAscii(p_string, p_buffer, N, p_text);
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

// The left edge that centres p_widget on the 4:3 screen.
inline LegoS32 CenterLeft(MenuWidget* p_widget)
{
	const Rect* rect = p_widget->GetRect();
	return 320 - ((rect->m_right - rect->m_left) >> 1);
}

// The real left screen edge (in game x; the widescreen sides are at x < 0).
inline LegoS32 ScreenLeft()
{
	return -MiniwinGetWideExtra();
}

// BACK (ESC) is in one place on every menu screen (Master, 2026-11-30): its letters sit in the
// real bottom-left corner, c_backMargin game pixels (of 480) from the left edge and from the
// bottom edge. Every BACK (ESC) button (a MenuTextButton with the Esc hotkey) puts itself there
// whenever its rectangle is set (MenuTextButton::SetRect), so screens need not place it.
const LegoS32 c_backMargin = 12;

// Kept for screens that move BACK themselves: it lands in the shared corner spot.
inline void PlaceBack(MenuWidget* p_back)
{
	MoveTo(p_back, ScreenLeft() + c_backMargin, 480 - c_backMargin);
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

// After a scene view is resized (its widget rects already set): its camera's aspect follows the
// view's new width (measured: keeping the old aspect, or taking the new width / height, squashed
// the Build Driver figure sideways). p_oldW: the view's width before, p_oldAspect: its camera's
// aspect then.
template <class T_View>
inline void KeepCameraShape(T_View* p_view, LegoS32 p_oldW, LegoS32 p_oldH, LegoFloat p_oldAspect)
{
	auto* camera = p_view->GetCamera();
	if (!camera || p_oldW <= 0 || p_oldH <= 0) {
		return;
	}
	const Rect* rect = p_view->GetGlobalRect();
	LegoFloat w = static_cast<LegoFloat>(rect->m_right - rect->m_left);
	auto flags = camera->m_flags;
	camera->m_flags |= 1 << 3; // c_flagFixedAspectRatio: SetViewport keeps this aspect
	camera->m_aspectRatio = p_oldAspect * w / static_cast<LegoFloat>(p_oldW);
	p_view->RefreshViewport();
	camera->m_flags = flags | (1 << 3);
}

// [library:3d] Points a resized scene view's camera at its whole rect, the widescreen sides
// included (MenuSceneView::RefreshViewport clamps it to the render target, which can cut the scene
// off and squash it), with the rect's own shape.
template <class T_View>
inline void FitCamera(T_View* p_view)
{
	auto* camera = p_view->GetCamera();
	if (!camera) {
		return;
	}
	Rect rect = *p_view->GetGlobalRect();
	LegoFloat w = static_cast<LegoFloat>(rect.m_right - rect.m_left);
	LegoFloat h = static_cast<LegoFloat>(rect.m_bottom - rect.m_top);
	if (w <= 0.0f || h <= 0.0f) {
		return;
	}
	SDL_Log(
		"Preview camera: rect %d,%d..%d,%d (was viewport %d,%d..%d,%d, aspect %.3f)",
		static_cast<int>(rect.m_left),
		static_cast<int>(rect.m_top),
		static_cast<int>(rect.m_right),
		static_cast<int>(rect.m_bottom),
		static_cast<int>(camera->GetViewport()->m_left),
		static_cast<int>(camera->GetViewport()->m_top),
		static_cast<int>(camera->GetViewport()->m_right),
		static_cast<int>(camera->GetViewport()->m_bottom),
		static_cast<double>(camera->m_aspectRatio)
	);
	camera->SetAspectRatio(w / h);
	camera->SetViewport(&rect);
}

} // namespace PortLayout

#endif // PORTLAYOUT_H

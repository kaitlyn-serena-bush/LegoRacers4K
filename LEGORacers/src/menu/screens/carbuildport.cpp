// [library:config] LegoRacers4K: the brick building screen's BRICKS / PAINT column and the bigger
// build window (see carbuildscreen.h). Layout values come from the approved mock-up (852 x 480 at
// 16:9; narrower screens scale it down).

#include "audio/soundgroupbinding.h"
#include "camera/golcamera.h"
#include "font/golfont.h"
#include "golfontbase.h"
#include "golmaterial.h"
#include "menu/menudialog.h"
#include "menu/menugamecontext.h"
#include "menu/menusounds.h"
#include "menu/portlayout.h"
#include "menu/screens/carbuildscreen.h"
#include "render/gold3drenderdevice.h"

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <miniwin/miniwinapp.h>
#include <string.h>

namespace
{
const LegoU32 c_grey = 0xff9a9a9a;
const LegoU32 c_white = 0xffffffff;
const LegoU32 c_cellFill = 0x59000028;    // rgba(0,0,40,.35)
const LegoU32 c_cellLitFill = 0x29ffffff; // rgba(255,255,255,.16)
const LegoU32 c_emptyFill = 0x2e000028;
const LegoS32 c_cell = 46;
const LegoS32 c_gap = 5;
const LegoS32 c_gridTop = 52;
const LegoS32 c_columnCenter = 180;

LegoBool32 Inside(const Rect& p_rect, LegoS32 p_x, LegoS32 p_y)
{
	return p_x >= p_rect.m_left && p_x < p_rect.m_right && p_y >= p_rect.m_top && p_y < p_rect.m_bottom;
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

// A white triangle pointing left (p_dir < 0) or right, with a black edge.
void Arrow(const Rect& p_rect, LegoS32 p_dir, LegoU32 p_color)
{
	LegoFloat cx = static_cast<LegoFloat>(p_rect.m_left + p_rect.m_right) * 0.5f;
	LegoFloat cy = static_cast<LegoFloat>(p_rect.m_top + p_rect.m_bottom) * 0.5f;
	LegoFloat h = static_cast<LegoFloat>(p_rect.m_bottom - p_rect.m_top) * 0.3f;
	LegoFloat w = h * 0.85f;
	// Columns of a triangle: thin vertical strips, widest at the base.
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
} // namespace

// Every piece type of every brick set the player has, once (the sets share some bricks).
void CarBuildScreen::PortBuildShapes()
{
	CarPartSet* set = &m_context->m_partSet;
	m_portShapeCount = 0;
	for (LegoS32 e = 0; e < set->GetEntryCount() && e < c_partCategoryCount; e++) {
		if (!m_partCategoryAvailable[e]) {
			continue;
		}
		CarPartSet::Entry* entry = &set->GetEntries()[e];
		LegoS32 indices[31];
		entry->FUN_004513d0(&m_context->m_carBuildModel);
		entry->FillChoiceIndices(indices, 0, 30);
		for (LegoS32 k = 0; k < 30 && indices[k] >= 0; k++) {
			LegoS32 type;
			LegoS32 color;
			entry->GetChoice(indices[k], &type, &color);
			LegoS32 s = 0;
			while (s < m_portShapeCount && m_portShapes[s].m_type != type) {
				s++;
			}
			if (s == m_portShapeCount) {
				if (m_portShapeCount == c_portMaxShapes) {
					continue;
				}
				m_portShapes[s].m_type = type;
				m_portShapes[s].m_count = 0;
				m_portShapeCount++;
			}
			PortShape* shape = &m_portShapes[s];
			LegoBool32 known = FALSE;
			for (LegoS32 c = 0; c < shape->m_count; c++) {
				if (shape->m_color[c] == color) {
					known = TRUE;
				}
			}
			if (!known && shape->m_count < c_portShapeChoices) {
				shape->m_entry[shape->m_count] = static_cast<LegoU8>(e);
				shape->m_color[shape->m_count] = static_cast<LegoU8>(color);
				shape->m_count++;
			}
		}
	}
	m_portShapesPieceCount = m_context->m_carBuildModel.GetPlacedPieceCount();
	m_portGridSignature = -1;
}

// The set and colour a shape is picked in: the paint colour when it comes in it, else its first.
LegoBool32 CarBuildScreen::PortShapePick(LegoS32 p_shape, LegoS32 p_color, LegoS32* p_entry, LegoS32* p_pieceColor)
{
	if (p_shape < 0 || p_shape >= m_portShapeCount || m_portShapes[p_shape].m_count == 0) {
		return FALSE;
	}
	PortShape* shape = &m_portShapes[p_shape];
	LegoS32 pick = 0;
	for (LegoS32 c = 0; c < shape->m_count; c++) {
		if (shape->m_color[c] == p_color) {
			pick = c;
			break;
		}
	}
	*p_entry = shape->m_entry[pick];
	*p_pieceColor = shape->m_color[pick];
	return shape->m_color[pick] == p_color;
}

// The shape of the piece being placed (-1: none).
LegoS32 CarBuildScreen::PortSelectedShape()
{
	CarPartSet::Entry* entry = m_context->m_partSet.GetSelectedEntry();
	if (!entry || m_partCarousel.GetItemCount() <= 0) {
		return -1;
	}
	LegoS32 type;
	LegoS32 color;
	entry->GetChoice(m_partCarousel.GetChoiceIndex(m_partCarousel.GetSelectedIndex()), &type, &color);
	for (LegoS32 i = 0; i < m_portShapeCount; i++) {
		if (m_portShapes[i].m_type == type) {
			return i;
		}
	}
	return -1;
}

// Makes a piece of set p_partType the one being placed, in p_color when the set has it in that
// colour (else the piece's first colour there). Unlike CarPartCarousel::SelectChoice it never
// looks for a choice the set doesn't offer (painted bricks can be any colour).
LegoBool32 CarBuildScreen::PortSelectPiece(LegoS32 p_partType, LegoS32 p_pieceType, LegoS32 p_color)
{
	CarPartCarousel* carousel = &m_partCarousel;
	carousel->SelectPartByType(p_partType);
	CarPartSet::Entry* entry = m_context->m_partSet.GetSelectedEntry();
	if (!entry) {
		return FALSE;
	}
	LegoS32 found = -1;
	LegoBool32 exact = FALSE;
	for (LegoS32 k = 0; k < carousel->GetItemCount() && k < 30; k++) {
		LegoS32 type;
		LegoS32 color;
		entry->GetChoice(carousel->GetChoiceIndex(k), &type, &color);
		if (type == p_pieceType && (found < 0 || color == p_color)) {
			found = k;
			exact = color == p_color;
			if (exact) {
				break;
			}
		}
	}
	if (found < 0) {
		found = 0;
	}
	carousel->SetSelection(found);
	m_categoryCarousel.SelectChild(&m_categoryIcons[entry->GetIndex()]);
	m_partPlacement.SelectPieceChoice(carousel->GetChoiceIndex(found));
	return exact;
}

// UndoPiece, choosing the removed piece with PortSelectPiece.
LegoBool32 CarBuildScreen::PortUndoPiece()
{
	if (m_mode == c_modeBusy) {
		return FALSE;
	}
	LegoS32 partType;
	LegoS32 pieceType;
	LegoS32 color;
	m_partPlacement.UndoLastPiece(&partType, &pieceType, &color);
	if (!partType) {
		return FALSE;
	}
	PortSelectPiece(partType, pieceType, color);
	m_nextMode = c_modeResetView;
	return TRUE;
}

void CarBuildScreen::PortCreateColumn()
{
	m_portTab = c_portTabBricks;
	m_portPage = 0;
	m_portShapeCount = 0;
	m_portShapesPieceCount = -1;
	m_portGridSignature = -1;
	m_portPendingPaint = -1;
	m_portHoverCell = -1;
	m_portHoverTab = -1;
	m_portHoverSwatch = -1;
	m_portHoverPage = -1;
	m_portPreviewIndex = -1;
	m_portPreviewOld = 0;
	m_portHistoryCount = 0;
	m_portRedoCount = 0;
	m_portQueued = 0;
	m_portPaintColor = 0;
	CarPartSet::Entry* entry = m_context->m_partSet.GetSelectedEntry();
	if (entry && m_partCarousel.GetItemCount() > 0) {
		LegoS32 type;
		entry->GetChoice(m_partCarousel.GetChoiceIndex(m_partCarousel.GetSelectedIndex()), &type, &m_portPaintColor);
	}

	// The old piece carousel stays (it keeps the selection) but is not shown; nor are the brick
	// sets (the grid has every set's bricks).
	m_pieceSelector.ClearFlags(2);
	m_pieceSelector.Disable(0);
	m_categorySelector.ClearFlags(2);
	PortLayout::MoveTo(&m_categorySelector, -4000, -4000);

	PortLayoutColumn();

	MenuInputBindingTable::IconBinding* binding = GetIconBinding(0xae);
	MenuStyleTable::CarouselStyle* style = static_cast<MenuStyleTable::CarouselStyle*>(GetStyleEntry(0x3b));
	if (!binding || !style) {
		return;
	}
	MenuModelCarousel::CreateParams params;
	::memcpy(&params, binding, sizeof(params));
	params.m_flags &= ~1; // no parent: the screen draws it over the cell backgrounds
	params.m_parent = NULL;
	params.m_parentId = 0;
	ApplyWidgetDefaults(&params);
	Rect slots[BrickGrid::c_cells];
	for (LegoS32 i = 0; i < BrickGrid::c_cells; i++) {
		// A little bigger than the cell, so the pieces fill it.
		slots[i] = m_portCellRects[i];
		LegoS32 grow = (slots[i].m_right - slots[i].m_left) / 8;
		slots[i].m_left -= grow;
		slots[i].m_right += grow;
		slots[i].m_top -= grow;
		slots[i].m_bottom += grow;
		slots[i].m_left -= m_portGridRect.m_left;
		slots[i].m_right -= m_portGridRect.m_left;
		slots[i].m_top -= m_portGridRect.m_top;
		slots[i].m_bottom -= m_portGridRect.m_top;
	}
	params.m_slotCount = BrickGrid::c_cells;
	params.m_slotRects = slots;
	params.m_focusedSlot = 0;
	params.m_viewportIndex = 5;
	params.m_aspectScale = GetAspectScale();
	params.m_rect = m_portGridRect;
	params.m_rect.m_left = 0;
	params.m_rect.m_right = m_portGridRect.m_right - m_portGridRect.m_left;
	m_portGrid.CreateGrid(&params, style, &m_context->m_carBuildModel, &m_context->m_pieceLibrary, &m_portGridRect);
	PortRefreshGrid();
}

void CarBuildScreen::PortLayoutColumn()
{
	LegoS32 extra = MiniwinGetWideExtra();
	LegoS32 left = -extra; // [library:config] wider than the 852-wide layout (21:9): centred below
	LegoFloat width = static_cast<LegoFloat>(640 + 2 * extra);
	LegoFloat s = width / 852.0f;
	if (s > 1.0f) {
		s = 1.0f;
	}
	m_portScale = s;
	LegoFloat top = (480.0f - 480.0f * s) * 0.5f;
	// Ultrawide: the layout keeps its size and is centred; BACK (ESC) stays in the real corner.
	left += static_cast<LegoS32>((static_cast<LegoFloat>(640 + 2 * extra) - 852.0f * s) * 0.5f) & ~1;
	m_portOriginX = static_cast<LegoFloat>(left);
	m_portOriginY = top;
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

	// Tabs: CHASSIS, BRICKS, PAINT.
	m_portTabRects[c_portTabChassis] = R(c_columnCenter - 160, 10, 104, 32);
	m_portTabRects[c_portTabBricks] = R(c_columnCenter - 52, 10, 104, 32);
	m_portTabRects[c_portTabPaint] = R(c_columnCenter + 56, 10, 104, 32);

	// The CHASSIS tab's QUICK BUILD and CLEAR CAR, under its three rows of chassis.
	m_portQuickRect = R(c_columnCenter - 125, c_gridTop + 3 * (c_cell + c_gap) + 18, 120, 30);
	m_portClearRect = R(c_columnCenter + 5, c_gridTop + 3 * (c_cell + c_gap) + 18, 120, 30);

	// Under the build window: the name box, TEST DRIVE, NAME & FINISH (widths set when drawn);
	// BACK (ESC) in the real bottom-left corner.
	m_portNameRect = R(360, 436, 190, 32);
	m_portBottomRects[0] = R(560, 436, 120, 32);
	m_portBottomRects[1] = R(690, 436, 140, 32);
	// The shared BACK (ESC) spot (PortLayout::c_backMargin, as MenuTextButton places it on every
	// other screen): letters c_backMargin from the real left edge and from the bottom; the
	// letters are about 17 px tall, so their middle is 9 above that bottom line.
	m_portBottomRects[2].m_left = -extra + PortLayout::c_backMargin;
	m_portBottomRects[2].m_right = m_portBottomRects[2].m_left + 160;
	m_portBottomRects[2].m_top = 480 - PortLayout::c_backMargin - 9 - 15;
	m_portBottomRects[2].m_bottom = m_portBottomRects[2].m_top + 30;

	// HELP, right-aligned with the build window, level with the tabs.
	m_portHelpRect = R(830 - 120, 10, 120, 32);

	// Grid.
	LegoFloat gridWidth = static_cast<LegoFloat>(BrickGrid::c_columns * c_cell + (BrickGrid::c_columns - 1) * c_gap);
	LegoFloat gridHeight = static_cast<LegoFloat>(BrickGrid::c_rows * c_cell + (BrickGrid::c_rows - 1) * c_gap);
	LegoFloat gridLeft = c_columnCenter - gridWidth * 0.5f;
	m_portGridRect = R(gridLeft, c_gridTop, gridWidth, gridHeight);
	for (LegoS32 i = 0; i < BrickGrid::c_cells; i++) {
		LegoS32 column = i % BrickGrid::c_columns;
		LegoS32 row = i / BrickGrid::c_columns;
		m_portCellRects[i] =
			R(gridLeft + column * (c_cell + c_gap), c_gridTop + row * (c_cell + c_gap), c_cell, c_cell);
	}
	LegoFloat pageY = c_gridTop + gridHeight + 6;
	m_portPageRects[0] = R(c_columnCenter - 62, pageY, 28, 28);
	m_portPageRects[1] = R(c_columnCenter + 34, pageY, 28, 28);

	// Swatches, three to a row.
	for (LegoS32 i = 0; i < c_portColors; i++) {
		LegoS32 column = i % 3;
		LegoS32 row = i / 3;
		m_portSwatchRects[i] = R(c_columnCenter - 114 + column * 76 + 6, 62 + row * 72, 64, 60);
	}

	// The build window: bigger, right of centre. Keep the frame's border around the view.
	MenuWidget* frame = m_sceneView.GetFrame();
	Rect frameRect = *frame->GetGlobalRect();
	Rect viewRect = *m_sceneView.GetGlobalRect();
	Rect target = R(360, 52, 470, 376);
	Rect newFrame = *frame->GetRect();
	newFrame.m_right = newFrame.m_left + (target.m_right - target.m_left) + (frameRect.m_right - frameRect.m_left) -
					   (viewRect.m_right - viewRect.m_left);
	newFrame.m_bottom = newFrame.m_top + (target.m_bottom - target.m_top) + (frameRect.m_bottom - frameRect.m_top) -
						(viewRect.m_bottom - viewRect.m_top);
	frame->SetRect(&newFrame);
	PortLayout::MoveBy(frame, target.m_left - viewRect.m_left, target.m_top - viewRect.m_top);
	Rect view = *m_sceneView.GetRect();
	view.m_right = view.m_left + (target.m_right - target.m_left);
	view.m_bottom = view.m_top + (target.m_bottom - target.m_top);
	m_sceneView.SetRect(&view);
	if (m_sceneView.GetCamera()) {
		Rect global = *m_sceneView.GetGlobalRect();
		m_sceneView.GetCamera()->SetViewport(&global); // may reach into the widescreen side
	}
}

// Remakes the shape list when the placed bricks change (the sets' choices depend on them),
// refills the cells when it, the page or the paint colour change, and keeps the lit cell.
void CarBuildScreen::PortRefreshGrid()
{
	if (!m_portGrid.IsCreated()) {
		return;
	}
	if (m_mode == c_modeBrowse && m_portShapesPieceCount != m_context->m_carBuildModel.GetPlacedPieceCount()) {
		PortBuildShapes();
	}
	if (m_portTab == c_portTabChassis) {
		// One cell per brick set: its chassis, see-through while locked.
		if (m_portGridSignature != -2) {
			m_portGridSignature = -2;
			CarPartSet* set = &m_context->m_partSet;
			for (LegoS32 i = 0; i < BrickGrid::c_cells; i++) {
				LegoPieceLibrary::PieceRecord* piece = NULL;
				if (i < c_partCategoryCount && i < set->GetEntryCount()) {
					LegoChar name[9];
					::strncpy(name, set->GetEntries()[i].GetName(), 8);
					name[8] = '\0';
					piece = m_context->m_pieceLibrary.FindPieceRecordByName(name);
				}
				m_portGrid.SetCell(i, piece ? piece->m_pieceType : -1, 0, piece && !PortChassisUnlocked(i));
			}
		}
		m_portGrid.SetSpinning(m_portHoverChassis >= 0 ? m_portHoverChassis : m_portChassisCursor);
		return;
	}
	LegoS32 pages = (m_portShapeCount + BrickGrid::c_cells - 1) / BrickGrid::c_cells;
	if (m_portPage >= pages) {
		m_portPage = pages > 0 ? pages - 1 : 0;
	}
	LegoS32 signature = m_portShapeCount * 131 + m_portPaintColor * 7 + m_portPage * 1009;
	if (signature != m_portGridSignature) {
		m_portGridSignature = signature;
		for (LegoS32 i = 0; i < BrickGrid::c_cells; i++) {
			LegoS32 shape = m_portPage * BrickGrid::c_cells + i;
			LegoS32 entry;
			LegoS32 color;
			if (!PortShapePick(shape, m_portPaintColor, &entry, &color)) {
				if (shape >= m_portShapeCount) {
					m_portGrid.SetCell(i, -1, 0, FALSE);
					continue;
				}
			}
			m_portGrid.SetCell(i, m_portShapes[shape].m_type, color, FALSE);
		}
	}

	// New bricks come in the paint colour when the piece comes in it.
	LegoS32 selected = PortSelectedShape();
	if (selected >= 0 && m_mode == c_modeBrowse) {
		CarPartSet::Entry* current = m_context->m_partSet.GetSelectedEntry();
		LegoS32 type;
		LegoS32 color;
		current->GetChoice(m_partCarousel.GetChoiceIndex(m_partCarousel.GetSelectedIndex()), &type, &color);
		LegoS32 entry;
		LegoS32 pickColor;
		if (color != m_portPaintColor && PortShapePick(selected, m_portPaintColor, &entry, &pickColor)) {
			PortSelectPiece(m_context->m_partSet.GetEntries()[entry].GetPieceType(), type, pickColor);
		}
	}

	LegoS32 lit = m_portHoverCell;
	if (lit < 0 && selected >= 0 && selected / BrickGrid::c_cells == m_portPage) {
		lit = selected % BrickGrid::c_cells;
	}
	m_portGrid.SetSpinning(lit);
}

void CarBuildScreen::PortSelectCell(LegoS32 p_cell)
{
	if (m_mode != c_modeBrowse && m_mode != c_modePieceView) {
		return;
	}
	LegoS32 shape = m_portPage * BrickGrid::c_cells + p_cell;
	LegoS32 entry;
	LegoS32 color;
	PortShapePick(shape, m_portPaintColor, &entry, &color);
	if (shape >= m_portShapeCount) {
		return;
	}
	PortSelectPiece(m_context->m_partSet.GetEntries()[entry].GetPieceType(), m_portShapes[shape].m_type, color);
	MenuSound_Play(m_soundGroupBinding, e_menuSoundBrickSelect); // [library:audio]
}

// Steps the selection through the grid's shapes (Tab, LB / RB).
void CarBuildScreen::PortStepCell(LegoS32 p_delta)
{
	if (m_portShapeCount == 0) {
		return;
	}
	LegoS32 shape = PortSelectedShape();
	if (shape < 0) {
		shape = 0;
	}
	shape = (shape + p_delta + m_portShapeCount) % m_portShapeCount;
	m_portPage = shape / BrickGrid::c_cells;
	PortRefreshGrid();
	PortSelectCell(shape % BrickGrid::c_cells);
}

// Arrow keys: a step across or a row down/up in the open tab's grid (wrapping).
void CarBuildScreen::PortStepColumn(LegoS32 p_dx, LegoS32 p_dy)
{
	if (m_portTab == c_portTabChassis) {
		LegoS32 count = m_context->m_partSet.GetEntryCount();
		count = count < c_partCategoryCount ? count : c_partCategoryCount;
		if (count > 0) {
			m_portChassisCursor = (m_portChassisCursor + p_dx + p_dy * BrickGrid::c_columns + 4 * count) % count;
			MenuSound_Play(m_soundGroupBinding, e_menuSoundSelect); // [library:audio]
		}
		return;
	}
	if (m_portTab == c_portTabBricks) {
		PortStepCell(p_dx + p_dy * BrickGrid::c_columns);
		return;
	}
	PortSetPaintColor((m_portPaintColor + p_dx + p_dy * 3 + 2 * c_portColors) % c_portColors);
}

void CarBuildScreen::PortSetTab(LegoS32 p_tab)
{
	if (p_tab == m_portTab) {
		return;
	}
	m_portTab = p_tab;
	PortClearPaintPreview();
	m_portGridSignature = -1;
	m_portHoverChassis = -1;
	m_partPlacement.SetPieceHidden(p_tab != c_portTabBricks); // only BRICKS holds a brick
	MenuSound_Play(m_soundGroupBinding, e_menuSoundPage);     // [library:audio]
}

// New bricks come in the paint colour: the selected shape follows it when it comes in it.
void CarBuildScreen::PortSetPaintColor(LegoS32 p_color)
{
	m_portPaintColor = p_color;                             // the piece follows in PortRefreshGrid
	MenuSound_Play(m_soundGroupBinding, e_menuSoundSelect); // [library:audio]
	PortClearPaintPreview();                                // the next hover shows it in the new colour
}

// The stored colour that paints piece p_index: the chassis (piece 0) is flagged so its own fixed
// colours take the paint (CarBuildModel::c_paintFixedFlag); wheels are not pieces and keep theirs.
LegoS32 CarBuildScreen::PortPaintValue(LegoS32 p_index) const
{
	return p_index == 0 ? (m_portPaintColor | CarBuildModel::c_paintFixedFlag) : m_portPaintColor;
}

void CarBuildScreen::PortSetPieceColor(LegoS32 p_index, LegoS32 p_color)
{
	CarBuildModel* model = &m_context->m_carBuildModel;
	if (p_index < 0 || p_index >= model->GetPlacedPieceCount()) {
		return;
	}
	model->GetPieceList().m_entries[p_index].m_colorRecordIndex = p_color;
	model->UpdateOffset(TRUE);
	model->RebuildModel(1, 127);
}

void CarBuildScreen::PortClearPaintPreview()
{
	if (m_portPreviewIndex >= 0) {
		CarBuildModel* model = &m_context->m_carBuildModel;
		if (m_portPreviewIndex < model->GetPlacedPieceCount() &&
			model->GetPieceList().m_entries[m_portPreviewIndex].m_colorRecordIndex != m_portPreviewOld) {
			PortSetPieceColor(m_portPreviewIndex, m_portPreviewOld);
		}
	}
	m_portPreviewIndex = -1;
}

void CarBuildScreen::PortPushHistory(LegoS32 p_paintIndex, LegoS32 p_oldColor, LegoS32 p_newColor)
{
	if (m_portHistoryCount == c_portHistoryMax) {
		::memmove(m_portHistory, m_portHistory + 1, sizeof(PortAction) * (c_portHistoryMax - 1));
		m_portHistoryCount--;
	}
	PortAction* action = &m_portHistory[m_portHistoryCount++];
	action->m_paintIndex = p_paintIndex;
	action->m_oldColor = p_oldColor;
	action->m_newColor = p_newColor;
	action->m_removeIndex = -1;
}

// Takes piece p_index off the car (not the chassis); FALSE when bricks rest on it.
LegoBool32 CarBuildScreen::PortRemovePiece(LegoS32 p_index)
{
	CarBuildModel* model = &m_context->m_carBuildModel;
	if (p_index < 1 || p_index >= model->GetPlacedPieceCount()) {
		return FALSE;
	}
	CarBuildModel::PieceList::Entry removed = model->GetPieceList().m_entries[p_index];
	LegoPieceLibrary::PieceRecord* record;
	LegoS32 x;
	LegoS32 y;
	LegoS32 height;
	LegoS32 rotation;
	LegoS32 color;
	LegoS32 partType;
	model->GetPieceInfo(p_index, &record, &x, &y, &height, &rotation, &color, &partType);
	if (!record || !model->RemovePiece(p_index)) {
		return FALSE;
	}
	model->UpdateOffset(TRUE);
	model->RebuildModel(1, 127);
	// Like Ctrl+Z: the brick lifts off into the hand (the view reset animates it), and the grid
	// selection follows it.
	m_partPlacement.LiftOffPiece(record, color, x, y, rotation);
	PortSelectPiece(partType, record->m_pieceType, color);
	m_nextMode = c_modeResetView;
	if (m_portHistoryCount == c_portHistoryMax) {
		::memmove(m_portHistory, m_portHistory + 1, sizeof(PortAction) * (c_portHistoryMax - 1));
		m_portHistoryCount--;
	}
	PortAction* action = &m_portHistory[m_portHistoryCount++];
	action->m_paintIndex = -1;
	action->m_oldColor = 0;
	action->m_newColor = 0;
	action->m_removeIndex = p_index;
	action->m_removed = removed;
	return TRUE;
}

// Right click: the placed brick under the cursor comes off.
void CarBuildScreen::PortRemoveAt(LegoS32 p_x, LegoS32 p_y)
{
	if (m_mode != c_modeBrowse) {
		return;
	}
	PortClearPaintPreview();
	LegoS32 pick = m_partPlacement.PickPlacedPiece(static_cast<LegoFloat>(p_x), static_cast<LegoFloat>(p_y));
	if (pick > 0 && PortRemovePiece(pick)) {
		m_portRedoCount = 0;
		return;
	}
	MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
}

void CarBuildScreen::PortPaintHovered()
{
	if (m_portPreviewIndex < 0 || m_mode != c_modeBrowse) {
		return;
	}
	LegoS32 value = PortPaintValue(m_portPreviewIndex);
	if (m_portPreviewOld == value) {
		MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
		return;
	}
	PortPushHistory(m_portPreviewIndex, m_portPreviewOld, value);
	m_portPreviewOld = value; // the preview is now the brick's own colour
	m_portRedoCount = 0;
	MenuSound_Play(m_soundGroupBinding, e_menuSoundPaint); // [library:audio]
}

void CarBuildScreen::PortUpdateHover(LegoS32 p_x, LegoS32 p_y)
{
	m_portHoverCell = -1;
	m_portHoverTab = -1;
	m_portHoverSwatch = -1;
	m_portHoverPage = -1;
	m_portHelpHover = Inside(m_portHelpRect, p_x, p_y);
	for (LegoS32 i = 0; i < c_portTabCount; i++) {
		if (Inside(m_portTabRects[i], p_x, p_y)) {
			m_portHoverTab = i;
		}
	}
	PortUpdateHostHover(p_x, p_y);
	if (m_portTab == c_portTabChassis) {
		return;
	}
	if (m_portTab == c_portTabBricks) {
		for (LegoS32 i = 0; i < BrickGrid::c_cells; i++) {
			if (Inside(m_portCellRects[i], p_x, p_y) && m_portPage * BrickGrid::c_cells + i < m_portShapeCount) {
				m_portHoverCell = i;
			}
		}
		if (m_portShapeCount > BrickGrid::c_cells) {
			for (LegoS32 i = 0; i < 2; i++) {
				if (Inside(m_portPageRects[i], p_x, p_y)) {
					m_portHoverPage = i;
				}
			}
		}
		return;
	}

	for (LegoS32 i = 0; i < c_portColors; i++) {
		if (Inside(m_portSwatchRects[i], p_x, p_y)) {
			m_portHoverSwatch = i;
		}
	}

	// The brick under the cursor shows the paint colour.
	LegoS32 pick = -1;
	if (m_mode == c_modeBrowse && PointInRect(m_sceneView.GetGlobalRect(), p_x, p_y)) {
		pick = m_partPlacement.PickPlacedPiece(static_cast<LegoFloat>(p_x), static_cast<LegoFloat>(p_y));
	}
	if (pick != m_portPreviewIndex) {
		PortClearPaintPreview();
		if (pick >= 0) {
			m_portPreviewIndex = pick;
			m_portPreviewOld = m_context->m_carBuildModel.GetPieceList().m_entries[pick].m_colorRecordIndex;
			if (m_portPreviewOld != PortPaintValue(pick)) {
				PortSetPieceColor(pick, PortPaintValue(pick));
			}
		}
	}
	else if (
		pick >= 0 &&
		m_context->m_carBuildModel.GetPieceList().m_entries[pick].m_colorRecordIndex != PortPaintValue(pick)
	) {
		PortSetPieceColor(pick, PortPaintValue(pick)); // the paint colour changed under it
	}
}

LegoBool32 CarBuildScreen::PortClickColumn(LegoS32 p_x, LegoS32 p_y)
{
	PortUpdateHover(p_x, p_y);
	if (m_portHelpHover) {
		PortSetHelp(TRUE);
		return TRUE;
	}
	if (PortClickHost(p_x, p_y)) {
		return TRUE;
	}
	if (m_portHoverTab >= 0) {
		PortSetTab(m_portHoverTab);
		return TRUE;
	}
	if (m_portHoverCell >= 0) {
		PortSelectCell(m_portHoverCell);
		return TRUE;
	}
	if (m_portHoverPage >= 0) {
		LegoS32 pages = (m_portShapeCount + BrickGrid::c_cells - 1) / BrickGrid::c_cells;
		m_portPage = (m_portPage + (m_portHoverPage ? 1 : pages - 1)) % pages;
		MenuSound_Play(m_soundGroupBinding, e_menuSoundPage); // [library:audio]
		return TRUE;
	}
	if (m_portHoverSwatch >= 0) {
		PortSetPaintColor(m_portHoverSwatch);
		return TRUE;
	}
	if (m_portTab != c_portTabBricks) {
		// Clicks anywhere in the column's area are its own.
		LegoS32 left = m_portTabRects[c_portTabChassis].m_left;
		LegoS32 right = m_portTabRects[c_portTabPaint].m_right;
		if (m_portTab == c_portTabChassis) {
			return p_x >= left && p_x < right && p_y < m_portQuickRect.m_bottom;
		}
		return p_x >= left && p_x < right && p_y < m_portSwatchRects[c_portColors - 1].m_bottom;
	}
	return Inside(m_portGridRect, p_x, p_y);
}

void CarBuildScreen::PortDrawColumn()
{
	GolFont* font = m_renderer->FindFontByName("font_ths");
	LegoFloat s = m_portScale;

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
	auto swatchColor = [&](LegoS32 p_color) {
		LegoColorTable* table = &m_context->m_colorTable;
		GolMaterial* material = table->GetMaterial(table->GetMaterialIndexForColorRecord(p_color));
		if (!material) {
			return c_grey;
		}
		const GolMaterialColor& diffuse = material->GetDiffuse();
		return 0xff000000u | (static_cast<LegoU32>(static_cast<LegoU8>(diffuse.m_red)) << 16) |
			   (static_cast<LegoU32>(static_cast<LegoU8>(diffuse.m_grn)) << 8) |
			   static_cast<LegoU32>(static_cast<LegoU8>(diffuse.m_blu));
	};

	// Tabs.
	static const LegoChar* const c_tabNames[c_portTabCount] = {"BRICKS", "PAINT", "CHASSIS"};
	for (LegoS32 i = 0; i < c_portTabCount; i++) {
		const Rect& rect = m_portTabRects[i];
		LegoBool32 on = m_portTab == i;
		LegoBool32 bright = on || m_portHoverTab == i;
		Fill(rect, on ? 0x24ffffff : 0x59000028);
		Frame(rect, on ? 2.5f * s : 1.2f * s, on ? c_white : c_grey);
		LegoS32 middle = (rect.m_top + rect.m_bottom) >> 1;
		LegoS32 center = (rect.m_left + rect.m_right) >> 1;
		if (i == c_portTabPaint) {
			Rect chip;
			chip.m_left = rect.m_right - static_cast<LegoS32>(30 * s);
			chip.m_right = chip.m_left + static_cast<LegoS32>(18 * s);
			chip.m_top = middle - static_cast<LegoS32>(8 * s);
			chip.m_bottom = middle + static_cast<LegoS32>(8 * s);
			Fill(chip, swatchColor(m_portPaintColor));
			Frame(chip, 1.0f, 0xff000000);
			center -= static_cast<LegoS32>(10 * s);
		}
		text(c_tabNames[i], center, middle, 17.0f, bright ? c_white : c_grey);
	}

	PortDrawHost(font); // [library:config] name box, TEST DRIVE, NAME & FINISH, BACK (ESC)

	// HELP: a word, grey, white under the mouse, with its key in a cap like the help sheet's (the
	// font has no brackets), right-aligned with the build window.
	if (font && !m_portHelpOpen) {
		LegoS32 middle = (m_portHelpRect.m_top + m_portHelpRect.m_bottom) >> 1;
		LegoU32 color = m_portHelpHover ? c_white : c_grey;
		LegoS32 width;
		LegoS32 height;
		font->MeasureString("F1", &width, &height);
		LegoFloat capScale = height > 0 ? 13.0f * s / static_cast<LegoFloat>(height) : 1.0f;
		LegoS32 capText = static_cast<LegoS32>(static_cast<LegoFloat>(width) * capScale);
		LegoS32 pad = static_cast<LegoS32>(5.0f * s + 0.5f);
		Rect cap;
		cap.m_right = m_portHelpRect.m_right;
		cap.m_left = cap.m_right - capText - 2 * pad;
		cap.m_top = middle - static_cast<LegoS32>(11.0f * s);
		cap.m_bottom = middle + static_cast<LegoS32>(11.0f * s);
		Fill(cap, c_cellFill);
		Frame(cap, 1.5f * s, color);
		text("F1", (cap.m_left + cap.m_right) >> 1, middle, 13.0f, color);
		font->MeasureString("HELP", &width, &height);
		LegoFloat scale = height > 0 ? 19.0f * s / static_cast<LegoFloat>(height) : 1.0f;
		LegoS32 wordWidth = static_cast<LegoS32>(static_cast<LegoFloat>(width) * scale);
		LegoS32 gap = static_cast<LegoS32>(8.0f * s);
		text("HELP", cap.m_left - gap - wordWidth / 2, middle, 19.0f, color);
		m_portHelpRect.m_left = cap.m_left - gap - wordWidth; // the click area is the word and the cap
	}

	if (m_portTab == c_portTabPaint) {
		for (LegoS32 i = 0; i < c_portColors; i++) {
			const Rect& rect = m_portSwatchRects[i];
			LegoBool32 on = m_portPaintColor == i;
			LegoBool32 bright = on || m_portHoverSwatch == i;
			Fill(rect, swatchColor(i));
			Frame(rect, on ? 3.5f * s : (bright ? 2.0f * s : 1.2f * s), bright ? c_white : c_grey);
		}
		return;
	}

	if (m_portTab == c_portTabChassis) {
		for (LegoS32 i = 0; i < c_partCategoryCount && i < BrickGrid::c_cells; i++) {
			const Rect& rect = m_portCellRects[i];
			LegoBool32 unlocked = PortChassisUnlocked(i);
			LegoBool32 on = unlocked && i == PortCurrentSet();
			LegoBool32 lit = i == m_portHoverChassis || i == m_portChassisCursor;
			Fill(rect, on ? c_cellLitFill : (unlocked ? c_cellFill : c_emptyFill));
			Frame(
				rect,
				on ? 3.0f * s : (lit ? 2.0f * s : 1.2f * s),
				on || lit ? c_white : (unlocked ? c_grey : 0x409a9a9a)
			);
		}
		m_portGrid.Draw();
		LegoS32 middleX = (m_portCellRects[0].m_left + m_portCellRects[BrickGrid::c_columns - 1].m_right) >> 1;
		LegoS32 captionY = m_portCellRects[2 * BrickGrid::c_columns].m_bottom + static_cast<LegoS32>(16.0f * s);
		if (m_portHoverChassis >= 0 && !PortChassisUnlocked(m_portHoverChassis)) {
			text("WIN RACES TO UNLOCK", middleX, captionY, 13.0f, c_grey);
		}
		static const LegoChar* const c_carTools[2] = {"QUICK BUILD", "CLEAR CAR"};
		const Rect* toolRects[2] = {&m_portQuickRect, &m_portClearRect};
		for (LegoS32 i = 0; i < 2; i++) {
			const Rect& r = *toolRects[i];
			text(
				c_carTools[i],
				(r.m_left + r.m_right) >> 1,
				(r.m_top + r.m_bottom) >> 1,
				17.0f,
				m_portHoverCarTool == i ? c_white : c_grey
			);
		}
		if (m_portNoticeMs > 0) {
			LegoS32 y = m_portQuickRect.m_bottom + static_cast<LegoS32>(22.0f * s);
			text("CTRL + Z BRINGS", middleX, y, 13.0f, c_white);
			text("YOUR BRICKS BACK", middleX, y + static_cast<LegoS32>(18.0f * s), 13.0f, c_white);
		}
		return;
	}

	// Grid cells, then the pieces over them.
	LegoS32 selected = PortSelectedShape();
	selected = selected >= 0 && selected / BrickGrid::c_cells == m_portPage ? selected % BrickGrid::c_cells : -1;
	for (LegoS32 i = 0; i < BrickGrid::c_cells; i++) {
		const Rect& rect = m_portCellRects[i];
		if (m_portPage * BrickGrid::c_cells + i >= m_portShapeCount) {
			Fill(rect, c_emptyFill);
			Frame(rect, 1.0f, 0x409a9a9a);
			continue;
		}
		LegoBool32 on = i == selected;
		LegoBool32 hover = i == m_portHoverCell;
		Fill(rect, on ? c_cellLitFill : c_cellFill);
		Frame(rect, on ? 3.0f * s : (hover ? 2.0f * s : 1.2f * s), on || hover ? c_white : c_grey);
	}
	m_portGrid.Draw();

	if (m_portShapeCount > BrickGrid::c_cells) {
		LegoS32 pages = (m_portShapeCount + BrickGrid::c_cells - 1) / BrickGrid::c_cells;
		Arrow(m_portPageRects[0], -1, m_portHoverPage == 0 ? c_white : c_grey);
		Arrow(m_portPageRects[1], 1, m_portHoverPage == 1 ? c_white : c_grey);
		LegoChar label[16];
		SDL_snprintf(label, sizeof(label), "%d / %d", static_cast<int>(m_portPage + 1), static_cast<int>(pages));
		const Rect& a = m_portPageRects[0];
		const Rect& b = m_portPageRects[1];
		text(label, (a.m_right + b.m_left) >> 1, (a.m_top + a.m_bottom) >> 1, 15.0f, c_white);
	}
}

LegoBool32 CarBuildScreen::Draw(Rect* p_arg1, Rect* p_arg2)
{
	LegoBool32 result = CarModelScreenBase::Draw(p_arg1, p_arg2);
	if (m_portGrid.IsCreated()) {
		PortDrawColumn();
		if (m_portHelpOpen) {
			PortDrawHelp();
		}
		if (m_portAskOpen) {
			PortDrawAsk(m_renderer->FindFontByName("font_ths"));
		}
	}
	return result;
}

// [library:config] LegoRacers4K: the help sheet. Every control of this screen, by device. To add a
// control (or a whole section, for example when the chassis moves into this screen), add a row or a
// section here; the sheet lays itself out. Keys: caps separated by spaces, '_' is a space inside a
// cap, and "+" "/" "OR" are drawn between caps as plain words.
namespace
{
struct HelpRow {
	const LegoChar* m_keys;
	const LegoChar* m_action;
};
struct HelpSection {
	const LegoChar* m_title;
	const HelpRow* m_rows;
	LegoS32 m_rowCount;
};

const HelpRow c_helpMouse[] = {
	{"LEFT_CLICK", "PLACE BRICK"},
	{"RIGHT_CLICK", "TAKE BRICK OFF"},
	{"SHIFT + DRAG", "TURN CAMERA"},
};
const HelpRow c_helpKeys[] = {
	{"W A S D", "MOVE BRICK"},
	{"ARROWS", "CHANGE BRICK / PAINT"},
	{"Q / E", "ROTATE BRICK"},
	{"SPACE", "PLACE BRICK"},
	{"CTRL + Z", "UNDO"},
	{"CTRL + Y", "REDO"},
	{"C / B / P", "CHANGE TAB"},
	{"F1", "HELP"},
	{"ESC", "BACK"},
};
const HelpRow c_helpPad[] = {
	{"LEFT_STICK", "MOVE BRICK"},
	{"RIGHT_STICK", "TURN CAMERA"},
	{"A", "PLACE BRICK"},
	{"X", "ROTATE BRICK"},
	{"B / Y", "UNDO / REDO"},
	{"LB / RB", "CHANGE BRICK / PAINT"},
	{"LT / RT", "GRID PAGE"},
	{"L3", "CHANGE TAB"},
	{"R3", "HELP"},
	{"START / BACK", "FINISH / BACK"},
};
const HelpSection c_helpSections[] = {
	{"MOUSE", c_helpMouse, sizeof(c_helpMouse) / sizeof(c_helpMouse[0])},
	{"KEYBOARD", c_helpKeys, sizeof(c_helpKeys) / sizeof(c_helpKeys[0])},
	{"CONTROLLER", c_helpPad, sizeof(c_helpPad) / sizeof(c_helpPad[0])},
};
const LegoS32 c_helpSectionCount = sizeof(c_helpSections) / sizeof(c_helpSections[0]);

LegoBool32 IsHelpJoiner(const LegoChar* p_token)
{
	return ::strcmp(p_token, "+") == 0 || ::strcmp(p_token, "/") == 0 || ::strcmp(p_token, "OR") == 0;
}
} // namespace

void CarBuildScreen::PortSetHelp(LegoBool32 p_open)
{
	if (m_portHelpOpen == p_open) {
		return;
	}
	m_portHelpOpen = p_open;
	m_portHelpHover = FALSE;
	SDL_Log("Build car: help sheet %s", p_open ? "opened" : "closed");
	if (p_open) {
		PortClearPaintPreview();
		m_portHoverCell = -1;
		m_portHoverTab = -1;
		m_portHoverSwatch = -1;
		m_portHoverPage = -1;
	}
	MenuSound_Play(m_soundGroupBinding, e_menuSoundPage); // [library:audio]
}

// F1 / H open the sheet; while it is open every key and click is its own, and Esc, F1, H or a click
// close it at once (the key that closes it does nothing else).
LegoBool32 CarBuildScreen::PortHelpKey(InputEventQueue::Event* p_event)
{
	const LegoU32 c_keyF1 = InputDevice::c_sourceKeyboard | 0x3b;
	const LegoU32 c_keyH = InputDevice::c_sourceKeyboard | 0x23;
	LegoU32 key = p_event->m_keyCode;
	LegoU32 source = key & InputDevice::c_sourceMask;
	if (!m_portHelpOpen) {
		if (m_portHelpMouseHeld && source == InputDevice::c_sourceMouse) {
			return TRUE; // the click that closed the sheet does nothing else, however often it arrives
		}
		if ((key == c_keyF1 || key == c_keyH) && !p_event->m_isRepeat && m_dialog->GetOpenCount() == 0) {
			PortSetHelp(TRUE);
			return TRUE;
		}
		return FALSE;
	}
	if (p_event->m_isRepeat) {
		return TRUE;
	}
	if (source == InputDevice::c_sourceMouse) {
		if (key == c_carBuildMouseButton0 || key == c_carBuildMouseButton1) {
			PortSetHelp(FALSE);
			m_portHelpMouseHeld = TRUE;
		}
		return TRUE;
	}
	if (source == InputDevice::c_sourceKeyboard) {
		LegoU32 low = key & 0xff;
		if (low == 0x01 || key == c_keyF1 || key == c_keyH || low == 0x1c || low == 0x39 || low == 0x9c) {
			PortSetHelp(FALSE); // Esc, F1, H, Enter, Space
		}
		return TRUE;
	}
	return TRUE; // pad events: PortUpdatePads closes it
}

void CarBuildScreen::PortDrawHelp()
{
	GolFont* font = m_renderer->FindFontByName("font_ths");
	if (!font) {
		return;
	}
	LegoFloat s = m_portScale;
	auto X = [&](LegoFloat p_x) { return static_cast<LegoS32>(m_portOriginX + p_x * s + 0.5f); };
	auto Y = [&](LegoFloat p_y) { return static_cast<LegoS32>(m_portOriginY + p_y * s + 0.5f); };
	// Left-aligned (or centred) text whose letters are p_size layout pixels high; returns its width.
	auto text = [&](const LegoChar* p_text,
					LegoS32 p_x,
					LegoS32 p_middleY,
					LegoFloat p_size,
					LegoU32 p_color,
					LegoBool32 p_center,
					LegoBool32 p_draw) {
		LegoS32 width;
		LegoS32 height;
		font->MeasureString(p_text, &width, &height);
		if (height <= 0) {
			return 0;
		}
		LegoFloat scale = p_size * s / static_cast<LegoFloat>(height);
		LegoS32 w = static_cast<LegoS32>(static_cast<LegoFloat>(width) * scale);
		if (p_draw) {
			LegoS32 x = p_center ? p_x - w / 2 : p_x;
			LegoS32 y = p_middleY - static_cast<LegoS32>(static_cast<LegoFloat>(height) * scale * 0.5f);
			font->SetColor(p_color);
			m_renderer->DrawCString(p_text, font, x, y, scale, scale, NULL, 0);
		}
		return w;
	};

	// Dim everything (the widescreen sides too), then the sheet.
	LegoS32 extra = MiniwinGetWideExtra();
	Rect screen;
	screen.m_left = -extra;
	screen.m_right = 640 + extra;
	screen.m_top = 0;
	screen.m_bottom = 480;
	Fill(screen, 0xc0000008);
	Rect panel;
	panel.m_left = X(36);
	panel.m_top = Y(28);
	panel.m_right = X(816);
	panel.m_bottom = Y(456);
	Fill(panel, 0xf0060c3c);
	Frame(panel, 3.0f * s, 0xff1f35d6);

	text("HOW TO BUILD", X(426), Y(52), 24.0f, c_white, TRUE, TRUE);

	const LegoFloat c_left = 56.0f;
	const LegoFloat c_width = (796.0f - c_left) / c_helpSectionCount;
	const LegoFloat c_rowHeight = 31.0f;
	const LegoFloat c_capHeight = 20.0f;
	const LegoFloat c_capSize = 12.0f;
	const LegoFloat c_actionSize = 12.0f;
	for (LegoS32 c = 0; c < c_helpSectionCount; c++) {
		const HelpSection& section = c_helpSections[c];
		LegoFloat columnLeft = c_left + c * c_width;
		text(section.m_title, X(columnLeft), Y(82), 17.0f, c_white, FALSE, TRUE);
		Rect rule;
		rule.m_left = X(columnLeft);
		rule.m_right = X(columnLeft + c_width - 18.0f);
		rule.m_top = Y(93);
		rule.m_bottom = rule.m_top + (s >= 1.0f ? 2 : 1);
		Fill(rule, 0x809a9a9a);
		for (LegoS32 r = 0; r < section.m_rowCount; r++) {
			const HelpRow& row = section.m_rows[r];
			LegoFloat rowTop = 104.0f + r * c_rowHeight;
			LegoS32 capTop = Y(rowTop);
			LegoS32 capBottom = Y(rowTop + c_capHeight);
			LegoS32 capMiddle = (capTop + capBottom) >> 1;
			// The action on the left; its keys right-aligned at the column's edge, each cap a framed
			// box, joiners as plain grey words. First pass measures, the second draws.
			text(row.m_action, X(columnLeft), capMiddle, c_actionSize, 0xffd0d0d8, FALSE, TRUE);
			LegoS32 pad = static_cast<LegoS32>(4.0f * s + 0.5f);
			LegoS32 gap = static_cast<LegoS32>(4.0f * s + 0.5f);
			LegoS32 right = X(columnLeft + c_width - 18.0f);
			LegoS32 x = 0;
			for (LegoS32 pass = 0; pass < 2; pass++) {
				LegoS32 width = x;
				x = pass ? right - (width - gap) : 0;
				const LegoChar* p = row.m_keys;
				while (*p) {
					LegoChar token[32];
					LegoS32 n = 0;
					while (*p == ' ') {
						p++;
					}
					while (*p && *p != ' ' && n < static_cast<LegoS32>(sizeof(token)) - 1) {
						token[n++] = *p == '_' ? ' ' : *p;
						p++;
					}
					token[n] = '\0';
					if (!n) {
						break;
					}
					if (IsHelpJoiner(token)) {
						x += text(token, x, capMiddle, c_capSize, c_grey, FALSE, pass == 1) + gap;
						continue;
					}
					LegoS32 w = text(token, 0, 0, c_capSize, c_white, FALSE, FALSE);
					if (pass == 1) {
						Rect cap;
						cap.m_left = x;
						cap.m_right = x + w + 2 * pad;
						cap.m_top = capTop;
						cap.m_bottom = capBottom;
						Fill(cap, 0xff10183f);
						Frame(cap, s >= 1.0f ? 1.5f * s : 1.0f, 0xffb4b4bc);
						text(token, x + pad, capMiddle, c_capSize, c_white, FALSE, TRUE);
					}
					x += w + 2 * pad + gap;
				}
			}
		}
	}

	text("ESC, F1 OR A CLICK CLOSES THIS", X(426), Y(442), 12.0f, c_grey, TRUE, TRUE);
}

// [library:config] LegoRacers4K: the rest of Build Car (carbuildhost.cpp does the work).

// A word button's text: left-aligned at p_left (or right-aligned at p_right when p_left < 0),
// vertically centred in p_rect; returns its width.
namespace
{
LegoS32 DrawWord(
	GolD3DRenderDevice* p_renderer,
	GolFont* p_font,
	const LegoChar* p_text,
	LegoS32 p_x,
	LegoBool32 p_rightAligned,
	LegoS32 p_middleY,
	LegoFloat p_size,
	LegoU32 p_color,
	LegoBool32 p_draw
)
{
	if (!p_font) {
		return 0;
	}
	LegoS32 width;
	LegoS32 height;
	p_font->MeasureString(p_text, &width, &height);
	if (height <= 0) {
		return 0;
	}
	LegoFloat scale = p_size / static_cast<LegoFloat>(height);
	LegoS32 w = static_cast<LegoS32>(static_cast<LegoFloat>(width) * scale);
	if (p_draw) {
		LegoS32 x = p_rightAligned ? p_x - w : p_x;
		LegoS32 y = p_middleY - static_cast<LegoS32>(static_cast<LegoFloat>(height) * scale * 0.5f);
		p_font->SetColor(p_color);
		p_renderer->DrawCString(p_text, p_font, x, y, scale, scale, NULL, 0);
	}
	return w;
}
} // namespace

void CarBuildScreen::PortDrawHost(GolFont* p_font)
{
	if (!p_font) {
		return;
	}
	LegoFloat s = m_portScale;
	const LegoFloat c_size = 17.0f * s;

	// Bottom row under the build window: TEST DRIVE on the left, FINISH on the right, the name box
	// between them.
	static const LegoChar* const c_bottom[2] = {"TEST DRIVE", "FINISH"};
	LegoS32 gap = static_cast<LegoS32>(16.0f * s);
	LegoS32 rowLeft =
		m_portNameRect.m_left > m_portBottomRects[0].m_left ? m_portBottomRects[0].m_left : m_portNameRect.m_left;
	LegoS32 rowRight = m_portBottomRects[1].m_right;
	for (LegoS32 i = 0; i < 2; i++) {
		Rect& r = m_portBottomRects[i];
		LegoS32 w = DrawWord(m_renderer, p_font, c_bottom[i], 0, FALSE, 0, c_size, c_white, FALSE);
		r.m_left = i == 0 ? rowLeft : rowRight - w;
		r.m_right = r.m_left + w;
		DrawWord(
			m_renderer,
			p_font,
			c_bottom[i],
			r.m_left,
			FALSE,
			(r.m_top + r.m_bottom) >> 1,
			c_size,
			m_portHoverBottom == i ? c_white : c_grey,
			TRUE
		);
	}
	m_portNameRect.m_left = m_portBottomRects[0].m_right + gap;
	m_portNameRect.m_right = m_portBottomRects[1].m_left - gap;

	// The name box: white while typing, red while it asks for a name; a caret while typing.
	const Rect& box = m_portNameRect;
	Fill(box, c_cellFill);
	LegoU32 frame = m_portNameFlashMs ? 0xffe03030 : (m_portTyping || m_portHoverName ? c_white : c_grey);
	Frame(box, (m_portTyping || m_portNameFlashMs ? 2.5f : 1.5f) * s, frame);
	LegoS32 pad = static_cast<LegoS32>(8.0f * s);
	LegoS32 middle = (box.m_top + box.m_bottom) >> 1;
	LegoS32 nameWidth = 0;
	if (m_portNameLength) {
		nameWidth = DrawWord(m_renderer, p_font, m_portName, box.m_left + pad, FALSE, middle, c_size, c_white, TRUE);
	}
	else if (!m_portTyping) {
		DrawWord(m_renderer, p_font, "NAME", box.m_left + pad, FALSE, middle, c_size, 0xff6a6e78, TRUE);
	}
	if (m_portTyping && m_portCaretMs < 550) {
		LegoFloat x = static_cast<LegoFloat>(box.m_left + pad + nameWidth) + 2.0f * s;
		MiniwinStill_Fill(
			x,
			static_cast<LegoFloat>(box.m_top) + 7.0f * s,
			x + 2.0f * s,
			static_cast<LegoFloat>(box.m_bottom) - 7.0f * s,
			c_white
		);
	}

	// FINISH or TEST DRIVE without a name: a note over the box asks for one.
	if (m_portNameFlashMs) {
		const LegoChar* c_ask = "PLEASE ENTER A NAME";
		LegoS32 w = DrawWord(m_renderer, p_font, c_ask, 0, FALSE, 0, 15.0f * s, c_white, FALSE);
		LegoS32 notePad = static_cast<LegoS32>(10.0f * s);
		Rect note;
		note.m_left = ((box.m_left + box.m_right) >> 1) - (w >> 1) - notePad;
		note.m_right = note.m_left + w + 2 * notePad;
		note.m_bottom = box.m_top - static_cast<LegoS32>(8.0f * s);
		note.m_top = note.m_bottom - static_cast<LegoS32>(28.0f * s);
		Fill(note, 0xf0060c3c);
		Frame(note, 2.0f * s, 0xffe03030);
		DrawWord(
			m_renderer,
			p_font,
			c_ask,
			note.m_left + notePad,
			FALSE,
			(note.m_top + note.m_bottom) >> 1,
			15.0f * s,
			c_white,
			TRUE
		);
	}

	// BACK (ESC) in the real bottom-left corner, as on every screen: the menu font has brackets;
	// without it, BACK with an ESC key cap.
	Rect& back = m_portBottomRects[2];
	LegoU32 backColor = m_portHoverBottom == 2 ? c_white : c_grey;
	LegoS32 backMiddle = (back.m_top + back.m_bottom) >> 1;
	GolFont* menuFont = m_renderer->FindFontByName("fontmenu");
	if (menuFont) {
		// 24: the same letter size as BACK (ESC) on the other screens.
		LegoS32 w =
			DrawWord(m_renderer, menuFont, "BACK (ESC)", back.m_left, FALSE, backMiddle, 24.0f, backColor, TRUE);
		back.m_right = back.m_left + w;
	}
	else {
		LegoS32 w = DrawWord(m_renderer, p_font, "BACK", back.m_left, FALSE, backMiddle, 19.0f, backColor, TRUE);
		Rect cap;
		LegoS32 capText = DrawWord(m_renderer, p_font, "ESC", 0, FALSE, 0, 13.0f, c_white, FALSE);
		cap.m_left = back.m_left + w + 8;
		cap.m_right = cap.m_left + capText + 10;
		cap.m_top = backMiddle - 11;
		cap.m_bottom = backMiddle + 11;
		Fill(cap, c_cellFill);
		Frame(cap, 1.5f, backColor);
		DrawWord(m_renderer, p_font, "ESC", cap.m_left + 5, FALSE, backMiddle, 13.0f, backColor, TRUE);
		back.m_right = cap.m_right;
	}
}

void CarBuildScreen::PortUpdateHostHover(LegoS32 p_x, LegoS32 p_y)
{
	m_portHoverBottom = -1;
	for (LegoS32 i = 0; i < c_portBottomButtons; i++) {
		if (Inside(m_portBottomRects[i], p_x, p_y)) {
			m_portHoverBottom = i;
		}
	}
	m_portHoverName = Inside(m_portNameRect, p_x, p_y);
	m_portHoverCarTool = -1;
	m_portHoverChassis = -1;
	if (m_portTab != c_portTabChassis) {
		return;
	}
	if (Inside(m_portQuickRect, p_x, p_y)) {
		m_portHoverCarTool = 0;
	}
	else if (Inside(m_portClearRect, p_x, p_y)) {
		m_portHoverCarTool = 1;
	}
	for (LegoS32 i = 0; i < c_partCategoryCount && i < m_context->m_partSet.GetEntryCount(); i++) {
		if (Inside(m_portCellRects[i], p_x, p_y)) {
			m_portHoverChassis = i;
		}
	}
}

// Clicks on the name box, the bottom row and the CHASSIS tab; TRUE when the click was one of them.
LegoBool32 CarBuildScreen::PortClickHost(LegoS32 p_x, LegoS32 p_y)
{
	PortUpdateHostHover(p_x, p_y);
	if (m_portHoverName) {
		PortSetTyping(TRUE);
		return TRUE;
	}
	if (m_portTyping) {
		PortSetTyping(FALSE); // a click anywhere else ends typing
	}
	switch (m_portHoverBottom) {
	case 0:
		PortExit(c_portExitTestDrive);
		return TRUE;
	case 1:
		PortExit(c_portExitFinish);
		return TRUE;
	case 2:
		PortExit(c_portExitBack);
		return TRUE;
	}
	if (m_portHoverCarTool == 0) {
		PortQuickBuild();
		return TRUE;
	}
	if (m_portHoverCarTool == 1) {
		PortClearCar();
		return TRUE;
	}
	if (m_portHoverChassis >= 0) {
		m_portChassisCursor = m_portHoverChassis;
		PortPickChassisCell(m_portHoverChassis);
		return TRUE;
	}
	return FALSE;
}

void CarBuildScreen::PortPickChassisCell(LegoS32 p_cell)
{
	if (m_mode != c_modeBrowse) {
		return;
	}
	if (!PortChassisUnlocked(p_cell)) {
		MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
		return;
	}
	if (p_cell == PortCurrentSet()) {
		return;
	}
	PortSetChassis(p_cell, TRUE);
}

// While the name box has the keys: letters arrive as characters (OnChar); Enter, Tab or Esc end
// typing, and the other keys do nothing else. Mouse clicks go on as usual.
LegoBool32 CarBuildScreen::PortTypingKey(InputEventQueue::Event* p_event)
{
	if (!m_portTyping) {
		return FALSE;
	}
	LegoU32 key = p_event->m_keyCode;
	if ((key & InputDevice::c_sourceMask) != InputDevice::c_sourceKeyboard) {
		return FALSE;
	}
	LegoU32 low = key & 0xff;
	if (!p_event->m_isRepeat && (low == 0x01 || low == 0x1c || low == 0x9c || low == 0x0f)) {
		PortSetTyping(FALSE); // Esc, Enter, keypad Enter, Tab
	}
	return TRUE;
}

// "UNSAVED CHANGES" over a dimmed screen: DISCARD CHANGES leaves, KEEP BUILDING (picked first)
// closes it. Keys: left / right choose, Enter or Space picks, Esc keeps building; clicks pick.
LegoBool32 CarBuildScreen::PortAskKey(InputEventQueue::Event* p_event)
{
	if (!m_portAskOpen) {
		return FALSE;
	}
	if (p_event->m_isRepeat) {
		return TRUE;
	}
	LegoU32 key = p_event->m_keyCode;
	LegoU32 source = key & InputDevice::c_sourceMask;
	if (source == InputDevice::c_sourceMouse) {
		if (key == c_carBuildMouseButton0 && m_cursor) {
			LegoS32 x = m_cursor->m_cursorX + m_cursor->m_originX;
			LegoS32 y = m_cursor->m_cursorY + m_cursor->m_originY;
			if (Inside(m_portAskRects[0], x, y)) {
				PortExit(c_portExitBack);
			}
			else if (Inside(m_portAskRects[1], x, y)) {
				MenuSound_PlayPress(m_soundGroupBinding, 0); // [library:audio]
				m_portAskOpen = FALSE;
			}
			m_portHelpMouseHeld = TRUE; // the click does nothing else
		}
		return TRUE;
	}
	if (source != InputDevice::c_sourceKeyboard) {
		return TRUE; // pads: PortUpdatePads
	}
	LegoU32 low = key & 0xff;
	switch (low) {
	case 0xcb: // left
	case 0xcd: // right
	case 0x0f: // Tab
		m_portAskChoice = 1 - m_portAskChoice;
		MenuSound_Play(m_soundGroupBinding, e_menuSoundSelect); // [library:audio]
		break;
	case 0x1c: // Enter
	case 0x9c:
	case 0x39: // Space
		if (m_portAskChoice == 0) {
			PortExit(c_portExitBack);
		}
		else {
			MenuSound_PlayPress(m_soundGroupBinding, 0); // [library:audio]
			m_portAskOpen = FALSE;
		}
		break;
	case 0x01:                                                      // Esc
		MenuSound_PlayPress(m_soundGroupBinding, MenuSound_c_back); // [library:audio]
		m_portAskOpen = FALSE;
		break;
	}
	return TRUE;
}

void CarBuildScreen::PortDrawAsk(GolFont* p_font)
{
	if (!p_font) {
		return;
	}
	LegoFloat s = m_portScale;
	auto X = [&](LegoFloat p_x) { return static_cast<LegoS32>(m_portOriginX + p_x * s + 0.5f); };
	auto Y = [&](LegoFloat p_y) { return static_cast<LegoS32>(m_portOriginY + p_y * s + 0.5f); };
	LegoS32 extra = MiniwinGetWideExtra();
	Rect screen;
	screen.m_left = -extra;
	screen.m_right = 640 + extra;
	screen.m_top = 0;
	screen.m_bottom = 480;
	Fill(screen, 0xc0000008);
	Rect panel;
	panel.m_left = X(226);
	panel.m_top = Y(150);
	panel.m_right = X(626);
	panel.m_bottom = Y(330);
	Fill(panel, 0xf0060c3c);
	Frame(panel, 3.0f * s, 0xff1f35d6);
	LegoS32 centre = (panel.m_left + panel.m_right) >> 1;
	auto centred = [&](const LegoChar* p_text, LegoS32 p_x, LegoS32 p_y, LegoFloat p_size, LegoU32 p_color) {
		LegoS32 w = DrawWord(m_renderer, p_font, p_text, 0, FALSE, 0, p_size * s, p_color, FALSE);
		DrawWord(m_renderer, p_font, p_text, p_x - w / 2, FALSE, p_y, p_size * s, p_color, TRUE);
		return w;
	};
	centred("UNSAVED CHANGES", centre, Y(196), 24.0f, c_white);
	centred("LEAVE WITHOUT SAVING?", centre, Y(232), 14.0f, c_grey);

	m_portAskHover = -1;
	LegoS32 mx = -10000;
	LegoS32 my = -10000;
	if (m_cursor && m_cursor->IsCursorEnabled()) {
		mx = m_cursor->m_cursorX + m_cursor->m_originX;
		my = m_cursor->m_cursorY + m_cursor->m_originY;
	}
	static const LegoChar* const c_choices[2] = {"DISCARD CHANGES", "KEEP BUILDING"};
	LegoS32 xs[2] = {X(340), X(512)};
	for (LegoS32 i = 0; i < 2; i++) {
		LegoS32 w = DrawWord(m_renderer, p_font, c_choices[i], 0, FALSE, 0, 17.0f * s, c_white, FALSE);
		Rect& r = m_portAskRects[i];
		r.m_left = xs[i] - w / 2 - 6;
		r.m_right = xs[i] + w / 2 + 6;
		r.m_top = Y(282);
		r.m_bottom = Y(310);
		if (Inside(r, mx, my)) {
			m_portAskHover = i;
		}
		LegoBool32 on = m_portAskChoice == i || m_portAskHover == i;
		centred(c_choices[i], xs[i], (r.m_top + r.m_bottom) >> 1, 17.0f, on ? c_white : c_grey);
	}
}

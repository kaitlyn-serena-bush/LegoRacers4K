// [library:config] LegoRacers4K: the brick building screen's BRICKS / PAINT column and the bigger
// build window (see carbuildscreen.h). Layout values come from the approved mock-up (852 x 480 at
// 16:9; narrower screens scale it down).

#include "audio/soundgroupbinding.h"
#include "camera/golcamera.h"
#include "font/golfont.h"
#include "golfontbase.h"
#include "golmaterial.h"
#include "menu/menugamecontext.h"
#include "menu/portlayout.h"
#include "menu/screens/carbuildscreen.h"
#include "render/gold3drenderdevice.h"

#include <SDL3/SDL_keyboard.h>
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
	LegoS32 left = -extra;
	LegoFloat width = static_cast<LegoFloat>(640 + 2 * extra);
	LegoFloat s = width / 852.0f;
	if (s > 1.0f) {
		s = 1.0f;
	}
	m_portScale = s;
	LegoFloat top = (480.0f - 480.0f * s) * 0.5f;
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

	// Tabs.
	m_portTabRects[0] = R(c_columnCenter - 112, 10, 108, 32);
	m_portTabRects[1] = R(c_columnCenter + 4, 10, 108, 32);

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
	m_soundGroupBinding->PlaySoundByIndex(0x10);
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
	LegoBool32 paint = p_tab == c_portTabPaint;
	m_partPlacement.SetPieceHidden(paint);
	m_soundGroupBinding->PlaySoundByIndex(6);
}

// New bricks come in the paint colour: the selected shape follows it when it comes in it.
void CarBuildScreen::PortSetPaintColor(LegoS32 p_color)
{
	m_portPaintColor = p_color; // the piece follows in PortRefreshGrid
	m_soundGroupBinding->PlaySoundByIndex(6);
	PortClearPaintPreview(); // the next hover shows it in the new colour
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
	m_soundGroupBinding->PlaySoundByIndex(18);
}

void CarBuildScreen::PortPaintHovered()
{
	if (m_portPreviewIndex < 0 || m_mode != c_modeBrowse) {
		return;
	}
	LegoS32 value = PortPaintValue(m_portPreviewIndex);
	if (m_portPreviewOld == value) {
		m_soundGroupBinding->PlaySoundByIndex(18);
		return;
	}
	PortPushHistory(m_portPreviewIndex, m_portPreviewOld, value);
	m_portPreviewOld = value; // the preview is now the brick's own colour
	m_portRedoCount = 0;
	m_soundGroupBinding->PlaySoundByIndex(0x16);
}

void CarBuildScreen::PortUpdateHover(LegoS32 p_x, LegoS32 p_y)
{
	m_portHoverCell = -1;
	m_portHoverTab = -1;
	m_portHoverSwatch = -1;
	m_portHoverPage = -1;
	for (LegoS32 i = 0; i < 2; i++) {
		if (Inside(m_portTabRects[i], p_x, p_y)) {
			m_portHoverTab = i;
		}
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
		m_soundGroupBinding->PlaySoundByIndex(6);
		return TRUE;
	}
	if (m_portHoverSwatch >= 0) {
		PortSetPaintColor(m_portHoverSwatch);
		return TRUE;
	}
	if (m_portTab == c_portTabPaint) {
		// Clicks anywhere in the column's area are its own.
		LegoS32 left = m_portTabRects[0].m_left;
		LegoS32 right = m_portTabRects[1].m_right;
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
	static const LegoChar* const c_tabNames[2] = {"BRICKS", "PAINT"};
	for (LegoS32 i = 0; i < 2; i++) {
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
		text(c_tabNames[i], center, middle, 19.0f, bright ? c_white : c_grey);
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
	}
	return result;
}

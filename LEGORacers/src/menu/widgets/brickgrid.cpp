#include "menu/widgets/brickgrid.h"

#include "camera/golcamera.h"
#include "golmath.h"
#include "golmodelbase.h"
#include "model/carbuildmodel.h"
#include "model/legopiecelibrary.h"
#include "render/gold3drenderdevice.h"

#include <float.h>
#include <math.h>
#include <string.h>

// [library:config] LegoRacers4K (see brickgrid.h).

extern LegoFloat g_cosineTable[1024];

BrickGrid::BrickGrid()
{
	m_buildModel = NULL;
	m_library = NULL;
	for (LegoS32 i = 0; i < c_cells; i++) {
		m_pieceType[i] = -1;
		m_color[i] = -1;
		m_dimmed[i] = FALSE;
		m_yaw[i] = 0.0f;
	}
	m_spinCell = -1;
	m_spinAngle = 0.0f;
	m_created = FALSE;
}

BrickGrid::~BrickGrid()
{
	Destroy();
}

LegoBool32 BrickGrid::CreateGrid(
	CreateParams* p_createParams,
	MenuStyleTable::CarouselStyle* p_style,
	CarBuildModel* p_buildModel,
	LegoPieceLibrary* p_library,
	const Rect* p_screenRect
)
{
	m_buildModel = p_buildModel;
	m_library = p_library;
	if (!MenuModelCarousel::Create(p_createParams, p_style)) {
		return FALSE;
	}

	// Room for the biggest piece of either kind (the CHASSIS tab shows the chassis, which are bigger
	// than any brick).
	LegoS32 maxHighPieceOffset = m_library->GetMaxHighPieceOffset();
	if (maxHighPieceOffset < m_library->GetMaxLowPieceOffset()) {
		maxHighPieceOffset = m_library->GetMaxLowPieceOffset();
	}
	for (LegoS32 i = 0; i < m_slotCount; i++) {
		GetItemModel(i)->Allocate(m_renderer, 2, 3 * maxHighPieceOffset, maxHighPieceOffset, 100, 5);
	}

	// Rows: the carousel lays its slots out in one row; put each at its own height.
	LegoS32 height = m_rect.m_bottom - m_rect.m_top;
	for (LegoS32 i = 0; i < m_slotCount; i++) {
		Item* item = &m_items[i];
		LegoFloat middle = static_cast<LegoFloat>((item->m_rect.m_top + item->m_rect.m_bottom) >> 1);
		item->m_positionZ = -(middle - static_cast<LegoFloat>(height) * 0.5f) * m_scaleY;
	}

	// The camera was made for a rect inside the screen (the carousel clamps); draw where asked.
	Rect screen = *p_screenRect;
	SetRect(&screen);
	m_camera->SetViewport(&screen);
	// Small cells push big pieces far back (GetItemPosition): keep them inside the far plane.
	m_camera->m_farClip *= 4.0f;
	m_camera->m_flags |= GolCamera::c_flagProjectionDirty;
	m_created = TRUE;
	return TRUE;
}

void BrickGrid::SetCell(LegoS32 p_cell, LegoS32 p_pieceType, LegoS32 p_color, LegoBool32 p_dimmed)
{
	if (p_cell < 0 || p_cell >= m_slotCount) {
		return;
	}

	m_dimmed[p_cell] = p_dimmed;

	if (m_pieceType[p_cell] == p_pieceType && m_color[p_cell] == p_color) {
		return;
	}
	m_pieceType[p_cell] = p_pieceType;
	m_color[p_cell] = p_color;
	if (p_pieceType < 0) {
		GetItemEntity(p_cell)->ResetModelState();
		return;
	}
	RefreshItemModel(p_cell);
}

void BrickGrid::RefreshItemModel(LegoS32 p_index)
{
	GolModelEntity* entity = GetItemEntity(p_index);
	GolModelBase* model = GetItemModel(p_index);
	entity->SetPrimaryModel(model, FLT_MAX);

	LegoPieceLibrary::PieceRecord* record = m_library->FindPieceRecord(m_pieceType[p_index], 1);
	m_yaw[p_index] = PrintYaw(record);
	m_buildModel->CenterOnPiece(record, 0);
	m_buildModel->BuildPieceModel(entity, record, 0, 0, 0, 0, m_color[p_index], 239);
	m_buildModel->UpdateOffset(TRUE); // the car's offset, which placing uses
	MenuModelCarousel::RefreshItemModel(p_index);
}

// The textured (printed) triangles of a piece, outward area-weighted normals summed: when they
// point sideways rather than up, the yaw that turns them towards the camera; else 0.
LegoFloat BrickGrid::PrintYaw(LegoPieceLibrary::PieceRecord* p_record)
{
	LegoPieceLibrary::PieceRecord* record = p_record ? p_record->GetVariant(1) : NULL;
	if (record == NULL || record->m_indexCommandCount == 0) {
		return 0.0f;
	}
	LegoPieceLibrary* library = record->m_library;

	// Two passes over the index commands: the centre of all corners, then the printed normals.
	LegoFloat centre[3] = {0.0f, 0.0f, 0.0f};
	LegoFloat sum[3] = {0.0f, 0.0f, 0.0f};
	LegoS32 corners = 0;
	for (LegoS32 pass = 0; pass < 2; pass++) {
		const LegoU16* cursor = library->GetIndexCursor(record->m_indexOffset);
		LegoS32 count = record->m_indexCommandCount;
		LegoBool32 hasExtraIndex = FALSE;
		LegoBool32 hasTextureIndex = FALSE;
		LegoFloat p[3][3];
		while (count-- > 0) {
			LegoU32 command = *cursor++;
			LegoS32 mode = command & CarBuildModel::c_indexCommandModeMask;
			if (mode == CarBuildModel::c_indexCommandQuad) {
				::memmove(p[0], p[1], sizeof(p[0]) * 2);
				library->GetPosition(*cursor++, &p[2][0], &p[2][1], &p[2][2]);
				cursor += (hasTextureIndex ? 1 : 0) + (hasExtraIndex ? 1 : 0);
			}
			else {
				hasExtraIndex = mode == CarBuildModel::c_indexCommandTextured;
				hasTextureIndex = (command >> 14) & 1;
				LegoBool32 hasSharedIndex = (command >> 15) & 1;
				for (LegoS32 i = 0; i < 3; i++) {
					library->GetPosition(*cursor++, &p[i][0], &p[i][1], &p[i][2]);
					if (!hasSharedIndex && (hasTextureIndex || i == 0)) {
						cursor++;
					}
					if (hasExtraIndex) {
						cursor++;
					}
				}
			}
			if (pass == 0) {
				for (LegoS32 k = 0; k < 3; k++) {
					centre[k] += p[2][k];
				}
				corners++;
				continue;
			}
			if (!hasExtraIndex) {
				continue;
			}
			LegoFloat a[3], b[3], n[3], d[3];
			for (LegoS32 k = 0; k < 3; k++) {
				a[k] = p[1][k] - p[0][k];
				b[k] = p[2][k] - p[0][k];
				d[k] = (p[0][k] + p[1][k] + p[2][k]) / 3.0f - centre[k];
			}
			n[0] = a[1] * b[2] - a[2] * b[1];
			n[1] = a[2] * b[0] - a[0] * b[2];
			n[2] = a[0] * b[1] - a[1] * b[0];
			LegoFloat sign = (n[0] * d[0] + n[1] * d[1] + n[2] * d[2]) < 0.0f ? -1.0f : 1.0f;
			for (LegoS32 k = 0; k < 3; k++) {
				sum[k] += sign * n[k];
			}
		}
		if (pass == 0) {
			if (corners == 0) {
				return 0.0f;
			}
			for (LegoS32 k = 0; k < 3; k++) {
				centre[k] /= static_cast<LegoFloat>(corners);
			}
		}
	}

	LegoFloat side = sqrtf(sum[0] * sum[0] + sum[1] * sum[1]);
	if (side <= fabsf(sum[2]) || side < 1e-6f) {
		return 0.0f; // printed on top (or not printed)
	}
	return atan2f(sum[1], sum[0]); // 0 = facing the camera at the grid's lean
}

// Every piece leans towards the camera like the original part carousel; the lit one turns.
void BrickGrid::LayoutItem(undefined4, GolModelEntity* p_entity)
{
	LegoFloat angle = 0.7f;
	for (LegoS32 i = 0; i < m_slotCount; i++) {
		if (p_entity == &m_items[i].m_entity) {
			angle += m_yaw[i];
			if (i == m_spinCell) {
				angle = m_spinAngle;
			}
			break;
		}
	}
	GolVec3 axis = {1.0f, 0.0f, 0.0f};
	GolVec3 vector = {g_cosineTable[882], 0.0f, g_cosineTable[114]};
	GolMath::RotateAboutAxis(&axis, &axis, &vector, angle);
	p_entity->SetUpDirection(vector, axis);
}

undefined4 BrickGrid::OnEvent(undefined4 p_elapsed)
{
	m_spinAngle += 0.0025f * static_cast<LegoFloat>(static_cast<LegoS32>(p_elapsed));
	if (m_spinAngle > 6.2831855f) {
		m_spinAngle -= 6.2831855f;
	}
	return MenuModelCarousel::OnEvent(p_elapsed);
}

// As MenuModelCarousel::DrawSelf, with every piece drawn solid (dimmed cells see-through).
void BrickGrid::Draw()
{
	m_renderer->EnableZBuffer();
	PushCamera();
	m_renderer->SelectViewport(m_viewportIndex);

	GolVec3 direction = m_renderer->GetCurrentLight(0)->m_direction;
	m_light.SetDirection(direction);
	m_renderer->ClearLights();
	m_renderer->SetAmbient(&m_materialColor);
	m_renderer->AddLight(&m_light);

	for (LegoS32 i = 0; i < m_slotCount; i++) {
		Item* item = &m_items[i];
		if (!(item->m_entity.HasModel() & 1)) {
			continue;
		}
		m_renderer->GetCurrentMaterialColor()->SetColor(item->m_primaryColor.m_color);
		m_renderer->GetCurrentLight(0)->SetColor(item->m_secondaryColor.m_color);
		m_renderer->ApplyLights();
		// Previews are always solid, even for see-through colours (Master 11-29).
		m_renderer->SetAlphaOverride(m_dimmed[i] ? 0x50 : 0xff, 0);
		m_renderer->DrawModelEntity(&item->m_entity);
		m_renderer->ClearAlphaOverride();
	}

	PopCamera();
	m_renderer->SelectViewport(6);
	m_renderer->DisableZBuffer(FALSE);
}

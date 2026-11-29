#include "menu/widgets/brickgrid.h"

#include "camera/golcamera.h"
#include "golmath.h"
#include "golmodelbase.h"
#include "model/carbuildmodel.h"
#include "model/legopiecelibrary.h"
#include "render/gold3drenderdevice.h"

#include <float.h>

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

	LegoS32 maxHighPieceOffset = m_library->GetMaxHighPieceOffset();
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
	m_buildModel->CenterOnPiece(record, 0);
	m_buildModel->BuildPieceModel(entity, record, 0, 0, 0, 0, m_color[p_index], 239);
	m_buildModel->UpdateOffset(TRUE); // the car's offset, which placing uses
	MenuModelCarousel::RefreshItemModel(p_index);
}

// Every piece leans towards the camera like the original part carousel; the lit one turns.
void BrickGrid::LayoutItem(undefined4, GolModelEntity* p_entity)
{
	LegoFloat angle = 0.7f;
	if (m_spinCell >= 0 && m_spinCell < m_slotCount && p_entity == &m_items[m_spinCell].m_entity) {
		angle = m_spinAngle;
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

// As MenuModelCarousel::DrawSelf, with dimmed cells see-through.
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
		if (m_dimmed[i]) {
			m_renderer->SetAlphaOverride(0x50, 0);
		}
		m_renderer->DrawModelEntity(&item->m_entity);
		if (m_dimmed[i]) {
			m_renderer->ClearAlphaOverride();
		}
	}

	PopCamera();
	m_renderer->SelectViewport(6);
	m_renderer->DisableZBuffer(FALSE);
}

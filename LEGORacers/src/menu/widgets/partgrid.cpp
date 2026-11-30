#include "menu/widgets/partgrid.h"

#include "camera/golcamera.h"
#include "golmodelbase.h"
#include "racer/driverheadbuilder.h"
#include "render/gold3drenderdevice.h"

#include <string.h>

// [library:config] LegoRacers4K (see partgrid.h).

PartGrid::PartGrid()
{
	m_page = 0;
	m_created = FALSE;
}

PartGrid::~PartGrid()
{
	Destroy();
}

LegoBool32 PartGrid::CreateGrid(
	CreateParams* p_createParams,
	MenuStyleTable::CarouselStyle* p_style,
	const Rect* p_screenRect
)
{
	if (!Create(p_createParams, p_style)) {
		return FALSE;
	}

	// Rows: the carousel lays its slots out in one row; put each at its own height.
	LegoS32 height = m_rect.m_bottom - m_rect.m_top;
	for (LegoS32 i = 0; i < m_slotCount; i++) {
		Item* item = &m_items[i];
		LegoFloat middle = static_cast<LegoFloat>((item->m_rect.m_top + item->m_rect.m_bottom) >> 1);
		item->m_positionZ = -(middle - static_cast<LegoFloat>(height) * 0.5f) * m_scaleY;
	}

	Rect screen = *p_screenRect;
	SetRect(&screen);
	m_camera->SetViewport(&screen);
	m_camera->m_farClip *= 4.0f;
	m_camera->m_flags |= GolCamera::c_flagProjectionDirty;
	m_created = TRUE;
	ShowPage(0);
	return TRUE;
}

LegoS32 PartGrid::FindValue(LegoS32 p_value) const
{
	for (LegoS32 i = 0; i < m_itemCount; i++) {
		if (m_itemValues[i] == p_value) {
			return i;
		}
	}
	return -1;
}

void PartGrid::ShowPage(LegoS32 p_page)
{
	m_page = p_page;
	SetSelection(p_page * m_slotCount);
}

// Slot i shows item p_firstItem + i (no wrapping: past the last item the cells are empty).
void PartGrid::SetSelection(undefined4 p_firstItem)
{
	if (!m_itemCount) {
		return;
	}
	m_selectedIndex = static_cast<LegoS32>(p_firstItem);
	m_ringBaseIndex = static_cast<LegoU32>(p_firstItem);
	if (!m_partType && m_headBuilder) {
		::memset(m_headBuilder->GetHatModelUsedFlags(), 0, DriverHeadBuilder::c_hatModelCount * sizeof(LegoBool32));
	}
	for (LegoS32 i = 0; i < m_slotCount; i++) {
		RefreshItemModel(i);
	}
}

void PartGrid::RefreshItemModel(LegoS32 p_slot)
{
	if (static_cast<LegoS32>(m_ringBaseIndex) + p_slot >= m_itemCount) {
		GetItemEntity(p_slot)->ResetModelState();
		return;
	}
	MenuRacerCarousel::RefreshItemModel(p_slot);
}

// As MenuModelCarousel::DrawSelf for every cell.
void PartGrid::Draw()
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
		m_renderer->DrawModelEntity(&item->m_entity);
	}

	PopCamera();
	m_renderer->SelectViewport(6);
	m_renderer->DisableZBuffer(FALSE);
}

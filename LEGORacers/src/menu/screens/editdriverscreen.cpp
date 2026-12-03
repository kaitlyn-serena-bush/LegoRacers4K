#include "menu/screens/editdriverscreen.h"

#include "audio/soundgroupbinding.h"
#include "camera/golcamera.h"
#include "font/golfont.h"
#include "golhashtable.h"
#include "golname.h"
#include "golstream.h"
#include "golstring.h"
#include "golstringtable.h"
#include "input/inputdevice.h"
#include "menu/menudialog.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreencreateparams.h"
#include "menu/menuscreenid.h"
#include "menu/menusounds.h"
#include "menu/portlayout.h"
#include "racer/drivercosmetics.h"
#include "render/gold3drenderdevice.h"
#include "save/memorycardsavegame.h"
#include "save/saverecordlist.h"
#include "surface/color.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <miniwin/miniwinapp.h>
#include <string.h>

DECOMP_SIZE_ASSERT(EditDriverScreen, 0x4774)
DECOMP_SIZE_ASSERT(MenuRacerCarousel, 0x170)
DECOMP_SIZE_ASSERT(DriverHeadBuilder, 0x50)

extern LegoU16 g_randomTable[1024];
extern LegoU32 g_randomTableIndex;

// GLOBAL: LEGORACERS 0x004c20b8
LegoU16 g_idleAnimTextIds[8] = {0x74, 0x75, 0x76, 0xd3, 0x81, 0x82, 0x78, 0x79};

// GLOBAL: LEGORACERS 0x004c20c8
LegoU16 g_exitAnimTextIds[2] = {0x7c, 0x80};

// FUNCTION: LEGORACERS 0x0047ce30
EditDriverScreen::EditDriverScreen()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x0047cf90
EditDriverScreen::~EditDriverScreen()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x0047d0d0
void EditDriverScreen::Reset()
{
	m_nextViewportIndex = 1;
	m_cosmeticsDirty = 0;
	m_pendingAnimTextId = 0;
	m_savePending = 0;
	m_portTab = 1; // [library:config] FACE first
	m_portHoverTab = -1;
	m_portHoverCell = -1;
	m_portHoverPage = -1;
	m_portScale = 1.0f;
	m_portReady = FALSE;
	for (LegoS32 i = 0; i < c_portTabs; i++) {
		m_portChosen[i] = 0;
	}

	MenuGameScreen::Reset();
}

// FUNCTION: LEGORACERS 0x0047d100
void EditDriverScreen::LoadHeadBuilder(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	DriverHeadBuilder::LoadParams params;
	::memset(&params, 0, sizeof(params));

	params.m_renderer = p_createParams->m_renderer;
	params.m_golExport = p_createParams->m_golExport;
	params.m_partCatalog = &p_context->m_partCatalog;
	params.m_binary = p_context->m_context->m_useBinaryFiles;
	params.m_partLibrary = p_context->m_partResources.GetPartLibrary();
	m_headBuilder.Load(&params, 2);
}

// FUNCTION: LEGORACERS 0x0047d170
LegoBool32 EditDriverScreen::CreateRacerCarousel(
	MenuRacerCarousel* p_widget,
	undefined2 p_createParamId,
	undefined2 p_styleId,
	LegoU32 p_category
)
{
	MenuRacerCarousel::CreateParams* sourceParams =
		static_cast<MenuRacerCarousel::CreateParams*>(GetBindingEntry(p_createParamId));
	MenuStyleTable::CarouselStyle* styleEntry = static_cast<MenuStyleTable::CarouselStyle*>(GetStyleEntry(p_styleId));

	if (!sourceParams || !styleEntry) {
		return FALSE;
	}

	MenuRacerCarousel::CreateParams createParams;
	// 64-bit compatibility: the stored entry is a model-carousel binding; copying
	// sizeof(createParams) would read past it. The fields beyond it are assigned below.
	::memcpy(&createParams, sourceParams, sizeof(MenuModelCarousel::CreateParams));
	ApplyWidgetDefaults(&createParams);

	createParams.m_context = m_context;
	createParams.m_viewportIndex = m_nextViewportIndex++;
	createParams.m_headBuilder = &m_headBuilder;
	createParams.m_partType = p_category;
	createParams.m_aspectScale = GetAspectScale();
	return p_widget->Create(&createParams, styleEntry);
}

// FUNCTION: LEGORACERS 0x0047d230
void EditDriverScreen::CreateDriverScene()
{
	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA\\CB_SET");
	}

	CreateFramedSceneView(&m_sceneView, 0, 0xd0);

	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA");
	}

	MainMenuModelSlot::CreateParams createParams;
	::memset(&createParams, 0, sizeof(createParams));
	createParams.m_golExport = m_golExport;
	createParams.m_renderer = m_renderer;
	createParams.m_sceneView = &m_sceneView;
	createParams.m_modelBuilder = &m_context->m_modelBuilder;
	createParams.m_position.m_x = -5.3590002f;
	createParams.m_position.m_y = -3.1500001f;
	createParams.m_position.m_z = 0.026000001f;

	m_modelSlot.Create(&createParams);
	m_sceneView.AddElement(&m_modelSlot);
}

// FUNCTION: LEGORACERS 0x0047d2f0
void EditDriverScreen::CreateWidgets()
{
	CreateImage(&m_photoImage, 0x49, 0x49);
	CreateRacerCarousel(&m_cosmeticCarousels[0], 0xcd, 0x3b, 0);
	CreateRacerCarousel(&m_cosmeticCarousels[1], 0xce, 0x3b, 1);
	CreateRacerCarousel(&m_cosmeticCarousels[2], 0xcd, 0x3b, 2);
	CreateRacerCarousel(&m_cosmeticCarousels[3], 0xcd, 0x3b, 3);
	CreateSelector(&m_cosmeticSelectors[0], &m_cosmeticCarousels[0], 0xc8, 0xcc);
	CreateSelector(&m_cosmeticSelectors[1], &m_cosmeticCarousels[1], 0xc9, 0xcc);
	CreateSelector(&m_cosmeticSelectors[2], &m_cosmeticCarousels[2], 0xca, 0xcc);
	CreateSelector(&m_cosmeticSelectors[3], &m_cosmeticCarousels[3], 0xcb, 0xcc);
	CreateDriverScene();
	CreateTextLabel(&m_infoLabel, 0x3a, 0x3a, 9);
	m_infoLabel.WrapText(0x14);
	CreateTextButton(&m_randomButton, 0xd2, 0x42, 0x38);

	if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
		CreateTextButton(&m_doneButton, 0x40, 0x44, 0x0a);
	}
	else {
		CreateTextButton(&m_doneButton, 0x40, 0x46, 0x72);
	}

	CreateTextButton(&m_backButton, 0x3f, 0x45, 0x1f);
}

// FUNCTION: LEGORACERS 0x0047d460
LegoBool32 EditDriverScreen::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	if (!p_context->m_modelBuilder.HasMenuResources()) {
		LoadPartResources(p_context, FALSE);
	}

	if (!MenuGameScreen::Initialize(p_context, p_createParams)) {
		return FALSE;
	}

	ColorRGBA materialColor;
	ColorRGBA lightColor;
	materialColor.m_blu = 0x80;
	materialColor.m_grn = 0x80;
	materialColor.m_red = 0x80;
	lightColor.m_alp = 0xff;
	lightColor.m_blu = 0xff;
	lightColor.m_grn = 0xff;
	lightColor.m_red = 0xff;
	materialColor.m_alp = 0xff;
	SetLighting(&materialColor, &lightColor);

	m_modelSlot.GetBodyModelPart()->Load("cbanim", p_context->m_context->m_useBinaryFiles);
	p_context->m_carBuildModel.ReleaseBuffers();
	LoadHeadBuilder(p_context, p_createParams);
	LoadCosmetics();
	PlayNextAnimation();
	LayoutPort();
	PortCreateGrids(); // [library:config]

	return TRUE;
}

// [library:config] LegoRacers4K: the title is smaller and centred over the preview (it reached over
// the hat row), BACK (ESC) is in the real bottom-left corner, and a new racer goes straight on to
// the car (the licence snapshot step is gone; the name is set on the car screen).
static GolString s_buildCarText;
static undefined2 s_buildCarBuffer[16];

void EditDriverScreen::LayoutPort()
{
	const Rect* frame = m_sceneView.GetFrame()->GetRect();
	PortLayout::ScaleTitle(&m_infoLabel, 0.7f, (frame->m_left + frame->m_right) >> 1);
	PortLayout::PlaceBack(&m_backButton);

	if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
		PortLayout::SetAscii(&s_buildCarText, s_buildCarBuffer, "BUILD CAR");
		m_doneButton.SetText(&s_buildCarText);
	}
	else {
		// Editing a racer: SAVE DRIVER (it was a green tick and OK, the game's last OK button).
		PortLayout::SetAscii(&s_buildCarText, s_buildCarBuffer, "SAVE DRIVER");
		m_doneButton.SetText(&s_buildCarText);
		m_doneButton.UseTextOnly();
	}
}

// FUNCTION: LEGORACERS 0x0047d520
LegoBool32 EditDriverScreen::Destroy()
{
	MenuGameContext* context = m_context;

	if (!m_initialized) {
		return TRUE;
	}

	m_headBuilder.ReleaseResources();
	context->m_carBuildModel.AcquireBuffers();

	return MenuGameScreen::Destroy();
}

// FUNCTION: LEGORACERS 0x0047d560
LegoBool32 EditDriverScreen::HasUnsavedChanges()
{
	if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
		return FALSE;
	}

	DriverCosmetics cosmetics;
	m_context->m_saveSystem.GetActiveRecord().GetCosmetics(&cosmetics);

	if (cosmetics.m_hatIndex == m_driverCosmetics.m_components[0] &&
		cosmetics.m_faceIndex == m_driverCosmetics.m_components[1] &&
		cosmetics.m_torsoIndex == m_driverCosmetics.m_components[2]) {
		return cosmetics.m_legIndex != m_driverCosmetics.m_components[3];
	}

	return TRUE;
}

// FUNCTION: LEGORACERS 0x0047d5d0
LegoS32 EditDriverScreen::PickNextAnimation()
{
	GolString string;
	m_menuNameStrings->CopyStringByIndex(&string, 0x83);

	if (m_pendingAnimTextId) {
		m_menuNameStrings->CopyStringByIndex(&string, m_pendingAnimTextId);
		m_pendingAnimTextId = 0;
	}
	else {
		g_randomTableIndex = (g_randomTableIndex + 1) & 0x3ff;
		LegoU16 random = g_randomTable[g_randomTableIndex];
		LegoU16 textIdIndex = static_cast<LegoU16>(static_cast<LegoS32>(random) % 8);
		m_menuNameStrings->CopyStringByIndex(&string, g_idleAnimTextIds[textIdIndex]);
	}

	GolName name;
	string.CopyToBuf8(name);
	return m_modelSlot.GetBodyModelPart()->GetPartIndex(name);
}

// FUNCTION: LEGORACERS 0x0047d6f0
void EditDriverScreen::PlayNextAnimation()
{
	GolAnimatedEntity* entity = m_modelSlot.GetDriverEntity();
	LegoS32 partIndex;

	do {
		partIndex = PickNextAnimation();
	} while (partIndex == entity->GetActiveState());

	entity->PlayPart(partIndex);
	entity->SetFlags((entity->GetFlags() & ~0x40000) | 0x10000);
}

// FUNCTION: LEGORACERS 0x0047d740
void EditDriverScreen::PlayExitAnimation()
{
	GolAnimatedEntity* entity = m_modelSlot.GetDriverEntity();
	GolString string;
	GolName name;

	g_randomTableIndex = (g_randomTableIndex + 1) & 0x3ff;
	LegoU16 random = g_randomTable[g_randomTableIndex];
	LegoS32 textIdIndex = static_cast<LegoS32>(random) % 2;
	m_menuNameStrings->CopyStringByIndex(&string, g_exitAnimTextIds[textIdIndex]);
	string.CopyToBuf8(name);

	LegoS32 partIndex = m_modelSlot.GetBodyModelPart()->GetPartIndex(name);
	entity->TransitionToPart(partIndex, 0xc8, 0.0f, FALSE, FALSE, FALSE);
	entity->SetLoopCurrentPartEnabled(FALSE);
	entity->SetPartAnimationEnabled(TRUE);
}

// FUNCTION: LEGORACERS 0x0047d840
void EditDriverScreen::LoadCosmetics()
{
	m_context->m_saveSystem.GetActiveRecord().GetCosmetics(&m_driverCosmetics);

	m_cosmeticCarousels[0].SelectValue(m_driverCosmetics.m_components[0]);
	m_cosmeticCarousels[1].SelectValue(m_driverCosmetics.m_components[1]);
	m_cosmeticCarousels[2].SelectValue(m_driverCosmetics.m_components[2]);
	m_cosmeticCarousels[3].SelectValue(m_driverCosmetics.m_components[3]);

	m_modelSlot.SetCosmetics(&m_driverCosmetics);
	m_cosmeticSelectors[0].Select(4);
	m_cosmeticsDirty = 0;
}

// FUNCTION: LEGORACERS 0x0047d8e0
void EditDriverScreen::SaveCosmetics()
{
	m_context->m_saveSystem.GetActiveRecord().SetCosmetics(&m_driverCosmetics);

	if ((m_context->m_modelBuilder.GetMenuFlowFlags() == 0) & TRUE) {
		m_context->m_saveSystem.GetActiveRecord().GetSelectedRecord()->CopyFrom(
			&m_context->m_saveSystem.GetActiveRecord()
		);
		m_savePending = TRUE;
	}
}

// FUNCTION: LEGORACERS 0x0047d940
void EditDriverScreen::RemoveSelectedRecord()
{
	SaveRecordList::Record* record = m_context->m_saveSystem.GetActiveRecord().GetSelectedRecord();
	SaveRecordList* records = NULL;

	switch (record->m_recordSource) {
	case 1:
		records = &m_context->m_saveSystem.GetSessionSave();
		break;
	case 2:
		records = &m_context->m_saveSystem.GetMemoryCardSaves()[record->m_saveIndex];
		break;
	}

	records->RemoveRecord(record);
	m_context->m_saveSystem.GetActiveRecord().SetSelectedRecord(NULL);
}

// FUNCTION: LEGORACERS 0x0047d9a0
LegoBool32 EditDriverScreen::CanNavigate()
{
	GolAnimatedEntity* entity = m_modelSlot.GetDriverEntity();

	return entity->IsPartAnimationDone() || !(entity->GetFlags() & 0x10000);
}

// FUNCTION: LEGORACERS 0x0047d9d0
void EditDriverScreen::Navigate()
{
	switch (m_nextMenuId) {
	case 0x10:
		m_context->m_menuStack.Pop();
		m_context->m_menuStack.Push(c_menuCarBuild); // [library:config] straight on to the car (was the licence, 0x10)
		break;

	case 3:
		m_context->m_menuStack.Pop();

		if (m_savePending) {
			m_context->m_menuStack.Push(0x30);
		}

		m_context->m_modelBuilder.SetMenuFlowFlags(
			m_context->m_modelBuilder.GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowNewRacer
		);
		break;
	}
}

// FUNCTION: LEGORACERS 0x0047da50
LegoBool32 EditDriverScreen::HandleKeyDown(
	MenuWidget* p_source,
	InputEventQueue::Event* p_event,
	undefined4 p_x,
	undefined4 p_y
)
{
	if (m_navPending) {
		return TRUE;
	}

	// [library:config] LegoRacers4K: clicks on the tabs and the grid; the arrows (stick, d-pad) move
	// the pick in the grid, Q / E and the shoulder buttons change tab.
	if (m_portReady) {
		LegoU32 key = p_event->m_keyCode;
		if (key == InputDevice::c_sourceMouse) {
			if (!p_event->m_isRepeat && PortClick(static_cast<LegoS32>(p_x), static_cast<LegoS32>(p_y))) {
				return TRUE;
			}
		}
		else {
			LegoS32 dx = 0;
			LegoS32 dy = 0;
			LegoS32 tab = 0;
			switch (key) {
			case InputDevice::c_sourceKeyboard | 0xcd:
			case InputDevice::c_sourceJoystickButton | 0x7:
			case InputDevice::c_sourceJoystickButton | 0xa:
			case InputDevice::c_sourceJoystickAxisButton | 0x0:
				dx = 1;
				break;
			case InputDevice::c_sourceKeyboard | 0xcb:
			case InputDevice::c_sourceJoystickButton | 0x9:
			case InputDevice::c_sourceJoystickButton | 0xb:
			case InputDevice::c_sourceJoystickAxisButton | 0x1:
				dx = -1;
				break;
			case InputDevice::c_sourceKeyboard | 0xd0:
			case InputDevice::c_sourceJoystickButton | 0x8:
			case InputDevice::c_sourceJoystickAxisButton | 0x2:
				dy = 1;
				break;
			case InputDevice::c_sourceKeyboard | 0xc8:
			case InputDevice::c_sourceJoystickButton | 0x6:
			case InputDevice::c_sourceJoystickAxisButton | 0x3:
				dy = -1;
				break;
			case InputDevice::c_sourceKeyboard | 0x10: // Q
			case InputDevice::c_sourceJoystickButton | 0x4:
				tab = -1;
				break;
			case InputDevice::c_sourceKeyboard | 0x12: // E
			case InputDevice::c_sourceJoystickButton | 0x5:
				tab = 1;
				break;
			case InputDevice::c_sourceKeyboard | 0x32: // M
			case InputDevice::c_sourceKeyboard | 0x13: // R
			case InputDevice::c_sourceJoystickButton | 0x2:
				if (!p_event->m_isRepeat) {
					m_randomButton.PlayPressSound(); // [library:audio] a press without the button's own release
					OnIconUnfocused(&m_randomButton);
				}
				return TRUE;
			}
			if (dx || dy) {
				PortStep(dx, dy);
				return TRUE;
			}
			if (tab) {
				if (!p_event->m_isRepeat) {
					PortSetTab((m_portTab + tab + c_portTabs) % c_portTabs);
				}
				return TRUE;
			}
		}
	}

	for (LegoS32 i = 0; i < 4; i++) {
		if (p_source == &m_cosmeticCarousels[i]) {
			OnWidgetValueChanged(&m_cosmeticSelectors[i]);
			return TRUE;
		}
	}

	return FALSE;
}

// FUNCTION: LEGORACERS 0x0047dab0
void EditDriverScreen::OnWidgetValueChanged(MenuWidget* p_source)
{
	m_cosmeticsDirty = TRUE;

	if (p_source == &m_cosmeticSelectors[0]) {
		LegoU32 index = m_cosmeticCarousels[0].GetSelectedValue();
		m_driverCosmetics.m_components[0] = static_cast<LegoU8>(index);
		index &= 0xff;
		m_modelSlot.SetHat(index);
		m_pendingAnimTextId = 0x83;
		return;
	}
	else if (p_source == &m_cosmeticSelectors[1]) {
		LegoU32 index = m_cosmeticCarousels[1].GetSelectedValue();
		m_driverCosmetics.m_components[1] = static_cast<LegoU8>(index);
		index &= 0xff;
		m_modelSlot.SetFace(index, 0);
		m_pendingAnimTextId = 0x83;
		return;
	}
	else if (p_source == &m_cosmeticSelectors[2]) {
		LegoU32 index = m_cosmeticCarousels[2].GetSelectedValue();
		m_driverCosmetics.m_components[2] = static_cast<LegoU8>(index);
		index &= 0xff;
		m_modelSlot.SetTorso(index);
		m_pendingAnimTextId = 0x84;
		return;
	}
	else if (p_source == &m_cosmeticSelectors[3]) {
		LegoU32 index = m_cosmeticCarousels[3].GetSelectedValue();
		m_driverCosmetics.m_components[3] = static_cast<LegoU8>(index);
		index &= 0xff;
		m_modelSlot.SetLegs(index);

		g_randomTableIndex = (g_randomTableIndex + 1) & 0x3ff;
		LegoU16 random = g_randomTable[g_randomTableIndex];
		m_pendingAnimTextId = (static_cast<LegoS32>(random) % 2) ? 0xd4 : 0x85;
		return;
	}
	else {
		m_cosmeticsDirty = FALSE;
	}
}

// FUNCTION: LEGORACERS 0x0047dbf0
void EditDriverScreen::OnIconUnfocused(MenuWidget* p_source)
{
	if (p_source == &m_randomButton) {
		// [library:config] LegoRacers4K: a random part on every tab's grid (the rows are hidden).
		LegoS32 i;
		for (i = 0; i < 4; i++) {
			g_randomTableIndex = (g_randomTableIndex + 1) & 0x3ff;
			LegoU16 random = g_randomTable[g_randomTableIndex];
			LegoS32 count = m_portGrids[i].GetItemCount();
			if (count > 0) {
				m_portChosen[i] = static_cast<LegoS32>(random) % count;
				m_driverCosmetics.m_components[i] = static_cast<LegoU8>(m_portGrids[i].GetValue(m_portChosen[i]));
			}
		}
		m_portGrids[m_portTab].ShowPage(m_portChosen[m_portTab] / c_portCells);
		m_cosmeticsDirty = TRUE;

		m_modelSlot.SetCosmetics(&m_driverCosmetics);
	}
	else if (p_source == &m_backButton) {
		// [library:config] LegoRacers4K: no "are you sure": BACK (ESC) leaves at once.
		m_confirmYesButton.PlayPressSound(); // [library:audio] a press without the button's own release
		OnIconUnfocused(&m_confirmYesButton);
		return;
	}
	else if (p_source == &m_backButton) {
		if (HasUnsavedChanges()) {
			CreateTextButton(&m_confirmYesButton, 0x99, 0x46, 0x20);
			CreateTextButton(&m_confirmNoButton, 0x99, 0x45, 0x1f);
			ShowConfirmDialog(&m_confirmYesButton, &m_confirmNoButton, 0x7b);
		}
		else if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
			CreateTextButton(&m_confirmYesButton, 0x99, 0x46, 0x73);
			CreateTextButton(&m_confirmNoButton, 0x99, 0x45, 0x74);
			ShowConfirmDialog(&m_confirmYesButton, &m_confirmNoButton, 0x77);
		}
		else {
			m_confirmYesButton.PlayPressSound(); // [library:audio] a press without the button's own release
			OnIconUnfocused(&m_confirmYesButton);
		}
	}
	else if (p_source == &m_doneButton) {
		SaveCosmetics();
		PlayExitAnimation();

		if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
			m_nextMenuId = 0x10;
		}
		else {
			m_nextMenuId = 3;
		}
	}
	else if (p_source == &m_confirmYesButton) {
		if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
			RemoveSelectedRecord();
		}

		GolAnimatedEntity* entity = m_modelSlot.GetDriverEntity();
		entity->SetFlags(entity->GetFlags() & ~0x10000);

		if (m_dialog->GetOpenCount() > 0) {
			m_dialog->DismissTop();
		}

		m_nextMenuId = 3;
	}
	else if (p_source == &m_confirmNoButton) {
		m_dialog->DismissTop();
	}

	if (m_nextMenuId != 0xffff) {
		m_navPending = TRUE;
		m_clickedWidget = p_source;
	}
}

// FUNCTION: LEGORACERS 0x0047de30
LegoBool32 EditDriverScreen::Update(undefined4 p_source)
{
	if (!m_navPending && m_modelSlot.GetDriverEntity()->IsPartAnimationDone()) {
		PlayNextAnimation();
	}

	return MenuGameScreen::Update(p_source);
}

// [library:config] LegoRacers4K: Build Driver's part tabs and grids (see editdriverscreen.h). Layout
// in the 852 x 480 mock-up's units (narrower screens scale it down).
namespace
{
const LegoU32 c_grey = 0xff9a9a9a;
const LegoU32 c_white = 0xffffffff;
const LegoU32 c_cellFill = 0x59000028;
const LegoU32 c_cellLitFill = 0x29ffffff;
const LegoS32 c_tabTop = 56;
const LegoS32 c_tabWidth = 104;
const LegoS32 c_tabGap = 6;
const LegoS32 c_gridLeft = 24;
const LegoS32 c_gridTop = 98;
const LegoS32 c_cell = 66;
const LegoS32 c_gap = 7;
const LegoChar* const c_tabNames[4] = {"HAT", "FACE", "BODY", "LEGS"};

LegoBool32 Inside(const Rect& p_rect, LegoS32 p_x, LegoS32 p_y)
{
	return p_x >= p_rect.m_left && p_x < p_rect.m_right && p_y >= p_rect.m_top && p_y < p_rect.m_bottom;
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

void Arrow(const Rect& p_rect, LegoS32 p_dir, LegoU32 p_color)
{
	LegoFloat cx = static_cast<LegoFloat>(p_rect.m_left + p_rect.m_right) * 0.5f;
	LegoFloat cy = static_cast<LegoFloat>(p_rect.m_top + p_rect.m_bottom) * 0.5f;
	LegoFloat h = static_cast<LegoFloat>(p_rect.m_bottom - p_rect.m_top) * 0.3f;
	LegoFloat w = h * 0.85f;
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

void EditDriverScreen::PortLayoutGrids()
{
	LegoS32 extra = MiniwinGetWideExtra();
	LegoS32 left = -extra; // [library:config] wider than the 852-wide layout (21:9): centred below
	LegoFloat s = static_cast<LegoFloat>(640 + 2 * extra) / 852.0f;
	if (s > 1.0f) {
		s = 1.0f;
	}
	m_portScale = s;
	LegoFloat top = (480.0f - 480.0f * s) * 0.5f;
	// Ultrawide: the layout keeps its size and is centred; BACK (ESC) stays in the real corner.
	left += static_cast<LegoS32>((static_cast<LegoFloat>(640 + 2 * extra) - 852.0f * s) * 0.5f) & ~1;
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
	for (LegoS32 i = 0; i < c_portTabs; i++) {
		m_portTabRects[i] =
			R(static_cast<LegoFloat>(c_gridLeft + i * (c_tabWidth + c_tabGap)), c_tabTop, c_tabWidth, 30);
	}
	for (LegoS32 i = 0; i < c_portCells; i++) {
		LegoS32 column = i % c_portColumns;
		LegoS32 row = i / c_portColumns;
		m_portCellRects[i] =
			R(static_cast<LegoFloat>(c_gridLeft + column * (c_cell + c_gap)),
			  static_cast<LegoFloat>(c_gridTop + row * (c_cell + c_gap)),
			  c_cell,
			  c_cell);
	}
	LegoFloat gridWidth = static_cast<LegoFloat>(c_portColumns * c_cell + (c_portColumns - 1) * c_gap);
	LegoFloat gridBottom = static_cast<LegoFloat>(c_gridTop + c_portRows * c_cell + (c_portRows - 1) * c_gap);
	LegoFloat middle = c_gridLeft + gridWidth * 0.5f;
	m_portPageRects[0] = R(middle - 62, gridBottom + 4, 28, 28);
	m_portPageRects[1] = R(middle + 34, gridBottom + 4, 28, 28);

	// The preview, right-aligned with the screen's right side; the title centred over everything;
	// RANDOMIZE under the grid; BUILD CAR (or OK) in the bottom-right corner, opposite BACK (ESC).
	// The preview at the game's own size (any resize changes how its camera draws the figure),
	// right-aligned with the screen's right side between the title and BUILD CAR. Only when it does
	// not fit there (4:3 screens) is it made smaller, keeping its shape.
	MenuWidget* frame = m_sceneView.GetFrame();
	Rect frameRect = *frame->GetGlobalRect();
	Rect viewRect = *m_sceneView.GetGlobalRect();
	LegoS32 frameW = frameRect.m_right - frameRect.m_left;
	LegoS32 frameH = frameRect.m_bottom - frameRect.m_top;
	LegoS32 areaTop = Y(48);
	LegoS32 areaBottom = Y(440);
	if (frameH <= areaBottom - areaTop && X(830) - frameW >= X(470)) {
		Rect local = *frame->GetRect();
		PortLayout::MoveBy(
			frame,
			X(830) - (local.m_right),
			areaTop + ((areaBottom - areaTop - frameH) >> 1) - local.m_top
		);
		PortLayout::FitCamera(&m_sceneView); // the whole frame, widescreen sides too
	}
	else {
		LegoFloat oldAspect = m_sceneView.GetCamera() ? m_sceneView.GetCamera()->m_aspectRatio : 1.0f;
		LegoS32 borderW = frameW - (viewRect.m_right - viewRect.m_left);
		LegoS32 borderH = frameH - (viewRect.m_bottom - viewRect.m_top);
		LegoFloat aspect = static_cast<LegoFloat>(viewRect.m_right - viewRect.m_left) /
						   static_cast<LegoFloat>(viewRect.m_bottom - viewRect.m_top);
		LegoS32 viewH = Y(392) - Y(62) - borderH;
		LegoS32 viewW = static_cast<LegoS32>(static_cast<LegoFloat>(viewH) * aspect + 0.5f);
		Rect newFrame = *frame->GetRect();
		newFrame.m_right = newFrame.m_left + viewW + borderW;
		newFrame.m_bottom = newFrame.m_top + viewH + borderH;
		frame->SetRect(&newFrame);
		PortLayout::MoveBy(frame, X(830) - newFrame.m_right, Y(62) - newFrame.m_top);
		Rect sceneRect = *m_sceneView.GetRect();
		sceneRect.m_right = sceneRect.m_left + viewW;
		sceneRect.m_bottom = sceneRect.m_top + viewH;
		m_sceneView.SetRect(&sceneRect);
		PortLayout::FitCamera(&m_sceneView); // the whole frame, widescreen sides too
		(void) oldAspect; // same shape, smaller: the camera keeps its aspect (matches the game's own 4:3 look)
	}
	// The tabs, the grid and RANDOMIZE are centred between the real left screen edge and the preview.
	LegoS32 contentLeft = m_portTabRects[0].m_left;
	LegoS32 contentRight = m_portTabRects[c_portTabs - 1].m_right;
	if (m_portCellRects[c_portColumns - 1].m_right > contentRight) {
		contentRight = m_portCellRects[c_portColumns - 1].m_right;
	}
	LegoS32 previewLeft = frame->GetGlobalRect()->m_left + 14; // 14: the frame art's margin
	LegoS32 dx = (PortLayout::ScreenLeft() + previewLeft) / 2 - (contentLeft + contentRight) / 2;
	for (LegoS32 i = 0; i < c_portTabs; i++) {
		m_portTabRects[i].m_left += dx;
		m_portTabRects[i].m_right += dx;
	}
	for (LegoS32 i = 0; i < c_portCells; i++) {
		m_portCellRects[i].m_left += dx;
		m_portCellRects[i].m_right += dx;
	}
	for (LegoS32 i = 0; i < 2; i++) {
		m_portPageRects[i].m_left += dx;
		m_portPageRects[i].m_right += dx;
	}
	// With the camera covering the whole frame (PortLayout::FitCamera) the racer and its stand are
	// centred: no sideways move is needed (measured at 16:9 and 4:3).

	PortLayout::ScaleTitle(&m_infoLabel, 0.7f, 320);
	const Rect* title = m_infoLabel.GetRect();
	PortLayout::MoveBy(&m_infoLabel, 0, Y(30) - ((title->m_top + title->m_bottom) >> 1));
	if (m_context->m_saveSystem.GetLanguageIndex() == 0) {
		static GolString s_randomText;
		static undefined2 s_randomBuffer[16];
		PortLayout::SetAscii(&s_randomText, s_randomBuffer, "RANDOMIZE"); // was MIX (Master)
		m_randomButton.SetText(&s_randomText);
	}
	const Rect* mix = m_randomButton.GetRect();
	PortLayout::MoveTo(
		&m_randomButton,
		m_portCellRects[0].m_left - m_randomButton.GetImageWidth(),
		Y(gridBottom + 24) - ((mix->m_bottom - mix->m_top) >> 1)
	);
	const Rect* done = m_doneButton.GetRect();
	LegoS32 doneRight = done->m_left + m_doneButton.GetLabelRect()->m_right;
	// The real bottom-right corner, opposite BACK (ESC) (the same place as X(830) below 21:9).
	PortLayout::MoveBy(
		&m_doneButton,
		640 + extra - static_cast<LegoS32>(22.0f * s) - doneRight,
		m_backButton.GetRect()->m_bottom - done->m_bottom
	);
}

void EditDriverScreen::PortCreateGrids()
{
	// The four rows stay (they keep what the original code expects) but are not shown.
	for (LegoS32 i = 0; i < c_portTabs; i++) {
		m_cosmeticCarousels[i].ClearFlags(2);
		m_cosmeticSelectors[i].ClearFlags(2);
		m_cosmeticSelectors[i].Disable(0);
	}
	PortLayoutGrids();

	MenuModelCarousel::CreateParams* binding = static_cast<MenuModelCarousel::CreateParams*>(GetBindingEntry(0xcd));
	MenuStyleTable::CarouselStyle* style = static_cast<MenuStyleTable::CarouselStyle*>(GetStyleEntry(0x3b));
	if (!binding || !style) {
		return;
	}
	Rect gridRect;
	gridRect.m_left = m_portCellRects[0].m_left;
	gridRect.m_top = m_portCellRects[0].m_top;
	gridRect.m_right = m_portCellRects[c_portCells - 1].m_right;
	gridRect.m_bottom = m_portCellRects[c_portCells - 1].m_bottom;
	Rect slots[c_portCells];
	for (LegoS32 i = 0; i < c_portCells; i++) {
		// A little bigger than the cell, so the parts fill it.
		slots[i] = m_portCellRects[i];
		LegoS32 grow = (slots[i].m_right - slots[i].m_left) / 10;
		slots[i].m_left -= grow + gridRect.m_left;
		slots[i].m_right += grow - gridRect.m_left;
		slots[i].m_top -= grow + gridRect.m_top;
		slots[i].m_bottom += grow - gridRect.m_top;
	}
	for (LegoS32 t = 0; t < c_portTabs; t++) {
		MenuRacerCarousel::CreateParams params;
		::memset(&params, 0, sizeof(params));
		::memcpy(&params, binding, sizeof(MenuModelCarousel::CreateParams));
		params.m_flags &= ~1; // no parent: the screen draws it over the cell backgrounds
		params.m_parent = NULL;
		params.m_parentId = 0;
		ApplyWidgetDefaults(&params);
		params.m_slotCount = c_portCells;
		params.m_slotRects = slots;
		params.m_focusedSlot = 0;
		params.m_viewportIndex = 10 + t;
		params.m_aspectScale = GetAspectScale();
		params.m_rect = gridRect;
		params.m_rect.m_left = 0;
		params.m_rect.m_right = gridRect.m_right - gridRect.m_left;
		params.m_context = m_context;
		params.m_headBuilder = &m_headBuilder;
		params.m_partType = static_cast<LegoU32>(t);
		m_portGrids[t].CreateGrid(&params, style, &gridRect);
		LegoS32 chosen = m_portGrids[t].FindValue(m_driverCosmetics.m_components[t]);
		m_portChosen[t] = chosen >= 0 ? chosen : 0;
		SDL_Log("Build driver: %s has %d parts", c_tabNames[t], static_cast<int>(m_portGrids[t].GetItemCount()));
	}
	m_portReady = TRUE;
	m_portTab = -1;
	PortSetTab(1);
	m_doneButton.Select(4);
}

LegoS32 EditDriverScreen::PortPages(LegoS32 p_tab)
{
	return (m_portGrids[p_tab].GetItemCount() + c_portCells - 1) / c_portCells;
}

// Only the open tab's grid holds models (hats share a few models between all their cells).
void EditDriverScreen::PortSetTab(LegoS32 p_tab)
{
	if (p_tab == m_portTab) {
		return;
	}
	m_portTab = p_tab;
	m_portGrids[p_tab].ShowPage(m_portChosen[p_tab] / c_portCells);
	if (m_soundGroupBinding) {
		MenuSound_Play(m_soundGroupBinding, e_menuSoundPage); // [library:audio]
	}
}

// The part goes on the driver at once (OnWidgetValueChanged for that row).
void EditDriverScreen::PortPick(LegoS32 p_tab, LegoS32 p_item)
{
	PartGrid* grid = &m_portGrids[p_tab];
	if (p_item < 0 || p_item >= grid->GetItemCount()) {
		return;
	}
	m_portChosen[p_tab] = p_item;
	LegoU32 value = static_cast<LegoU32>(grid->GetValue(p_item)) & 0xff;
	m_driverCosmetics.m_components[p_tab] = static_cast<LegoU8>(value);
	m_cosmeticsDirty = TRUE;
	switch (p_tab) {
	case 0:
		m_modelSlot.SetHat(value);
		m_pendingAnimTextId = 0x83;
		break;
	case 1:
		m_modelSlot.SetFace(value, 0);
		m_pendingAnimTextId = 0x83;
		break;
	case 2:
		m_modelSlot.SetTorso(value);
		m_pendingAnimTextId = 0x84;
		break;
	case 3:
		m_modelSlot.SetLegs(value);
		m_pendingAnimTextId = 0x85;
		break;
	}
	if (m_soundGroupBinding) {
		m_soundGroupBinding->PlaySoundByIndex(0x10);
	}
}

// Arrows: a step across (wrapping into the next row) or a row up or down; the page follows.
void EditDriverScreen::PortStep(LegoS32 p_dx, LegoS32 p_dy)
{
	PartGrid* grid = &m_portGrids[m_portTab];
	LegoS32 count = grid->GetItemCount();
	if (count == 0) {
		return;
	}
	LegoS32 item = m_portChosen[m_portTab] + p_dx + p_dy * c_portColumns;
	if (item < 0 || item >= count) {
		item = p_dy ? m_portChosen[m_portTab] : (item + count) % count;
	}
	if (item / c_portCells != grid->GetPage()) {
		grid->ShowPage(item / c_portCells);
	}
	PortPick(m_portTab, item);
}

void EditDriverScreen::PortUpdateHover(LegoS32 p_x, LegoS32 p_y)
{
	m_portHoverTab = -1;
	m_portHoverCell = -1;
	m_portHoverPage = -1;
	for (LegoS32 i = 0; i < c_portTabs; i++) {
		if (Inside(m_portTabRects[i], p_x, p_y)) {
			m_portHoverTab = i;
		}
	}
	PartGrid* grid = &m_portGrids[m_portTab];
	for (LegoS32 i = 0; i < c_portCells; i++) {
		if (Inside(m_portCellRects[i], p_x, p_y) && grid->GetPage() * c_portCells + i < grid->GetItemCount()) {
			m_portHoverCell = i;
		}
	}
	if (PortPages(m_portTab) > 1) {
		for (LegoS32 i = 0; i < 2; i++) {
			if (Inside(m_portPageRects[i], p_x, p_y)) {
				m_portHoverPage = i;
			}
		}
	}
}

LegoBool32 EditDriverScreen::PortClick(LegoS32 p_x, LegoS32 p_y)
{
	PortUpdateHover(p_x, p_y);
	if (m_portHoverTab >= 0) {
		PortSetTab(m_portHoverTab);
		return TRUE;
	}
	PartGrid* grid = &m_portGrids[m_portTab];
	if (m_portHoverCell >= 0) {
		PortPick(m_portTab, grid->GetPage() * c_portCells + m_portHoverCell);
		return TRUE;
	}
	if (m_portHoverPage >= 0) {
		LegoS32 pages = PortPages(m_portTab);
		grid->ShowPage((grid->GetPage() + (m_portHoverPage ? 1 : pages - 1)) % pages);
		if (m_soundGroupBinding) {
			MenuSound_Play(m_soundGroupBinding, e_menuSoundPage); // [library:audio]
		}
		return TRUE;
	}
	return FALSE;
}

LegoBool32 EditDriverScreen::Draw(Rect* p_arg1, Rect* p_arg2)
{
	LegoBool32 result = MenuGameScreen::Draw(p_arg1, p_arg2);
	if (!m_initialized || !m_portReady) {
		return result;
	}
	if (m_cursor && m_cursor->IsCursorEnabled()) {
		PortUpdateHover(m_cursor->m_cursorX + m_cursor->m_originX, m_cursor->m_cursorY + m_cursor->m_originY);
	}
	LegoFloat s = m_portScale;
	GolFont* font = m_renderer->FindFontByName("font_ths");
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

	for (LegoS32 i = 0; i < c_portTabs; i++) {
		const Rect& rect = m_portTabRects[i];
		LegoBool32 on = m_portTab == i;
		LegoBool32 bright = on || m_portHoverTab == i;
		Fill(rect, on ? 0x24ffffff : c_cellFill);
		Frame(rect, on ? 2.5f * s : 1.2f * s, on ? c_white : c_grey);
		text(
			c_tabNames[i],
			(rect.m_left + rect.m_right) >> 1,
			(rect.m_top + rect.m_bottom) >> 1,
			17.0f,
			bright ? c_white : c_grey
		);
	}

	PartGrid* grid = &m_portGrids[m_portTab];
	LegoS32 first = grid->GetPage() * c_portCells;
	for (LegoS32 i = 0; i < c_portCells; i++) {
		const Rect& rect = m_portCellRects[i];
		if (first + i >= grid->GetItemCount()) {
			continue;
		}
		LegoBool32 on = first + i == m_portChosen[m_portTab];
		LegoBool32 hover = i == m_portHoverCell;
		Fill(rect, on ? c_cellLitFill : c_cellFill);
		Frame(rect, on ? 3.0f * s : (hover ? 2.0f * s : 1.2f * s), on || hover ? c_white : c_grey);
		if (m_portTab == 0 && grid->GetValue(first + i) == 0) {
			text(
				"NO HAT",
				(rect.m_left + rect.m_right) >> 1,
				(rect.m_top + rect.m_bottom) >> 1,
				12.0f,
				on || hover ? c_white : c_grey
			);
		}
	}
	grid->Draw();

	LegoS32 pages = PortPages(m_portTab);
	if (pages > 1) {
		Arrow(m_portPageRects[0], -1, m_portHoverPage == 0 ? c_white : c_grey);
		Arrow(m_portPageRects[1], 1, m_portHoverPage == 1 ? c_white : c_grey);
		LegoChar label[16];
		SDL_snprintf(label, sizeof(label), "%d / %d", static_cast<int>(grid->GetPage() + 1), static_cast<int>(pages));
		const Rect& a = m_portPageRects[0];
		const Rect& b = m_portPageRects[1];
		text(label, (a.m_right + b.m_left) >> 1, (a.m_top + a.m_bottom) >> 1, 15.0f, c_white);
	}
	return result;
}

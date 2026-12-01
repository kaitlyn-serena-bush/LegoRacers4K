#include "menu/screens/editcarscreen.h"

#include "app/cheatflags.h"
#include "cmbmodelpart.h"
#include "core/gol.h"
#include "golerror.h"
#include "golhashtable.h"
#include "golmodelbase.h"
#include "golscenenode.h"
#include "golstream.h"
#include "material/golimagedefinitionlist.h"
#include "menu/menudialog.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreencreateparams.h"
#include "menu/menuscreenid.h"
#include "menu/portlayout.h"
#include "racer/drivercosmetics.h"
#include "racer/drivermodelbuilder.h"
#include "surface/color.h"

#include <ctype.h>
#include <float.h>
#include <miniwin/miniwinapp.h>
#include <miniwin/touch.h>
#include <string.h>

DECOMP_SIZE_ASSERT(EditCarScreen, 0x36c4)

// GLOBAL: LEGORACERS 0x004b3290
static const LegoFloat g_editCarMaxFloat = FLT_MAX;

// GLOBAL: LEGORACERS 0x004c766c
static GolImageDefinitionList* g_editCarImageList = NULL;

// FUNCTION: LEGORACERS 0x0047bc50
EditCarScreen::EditCarScreen()
{
	Reset();
}

// FUNCTION: LEGORACERS 0x0047be00
EditCarScreen::~EditCarScreen()
{
	Destroy();
}

// FUNCTION: LEGORACERS 0x0047bf70
void EditCarScreen::Reset()
{
	m_activeRecord = NULL;
	m_driverModel = NULL;
	m_bodySceneNode = NULL;
	m_partCategoryUnlockFlags = 0;

	::memset(m_partCategoryAvailable, 0, sizeof(m_partCategoryAvailable));
	::memset(m_carBuildSaveBuffer, 0, sizeof(m_carBuildSaveBuffer));
	m_savePending = FALSE;
	::memset(m_portName, 0, sizeof(m_portName)); // [library:config]
	m_nameLength = 0;
	m_nameFlashMs = 0;
	m_caretMs = 0;

	MenuGameScreen::Reset();
}

// FUNCTION: LEGORACERS 0x0047bfc0
void EditCarScreen::CreateCarScene()
{
	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA\\GARAGE");
	}

	CreateFramedSceneView(&m_sceneView, 0, 3);

	if (g_hashTable) {
		g_hashTable->SetCurrentEntryFromString("MENUDATA");
	}

	RacerModelSlot::CreateParams createParams;
	::memset(&createParams, 0, sizeof(createParams));
	createParams.m_golExport = m_golExport;
	createParams.m_renderer = m_renderer;
	createParams.m_sceneView = &m_sceneView;
	createParams.m_position.m_x = 0.0f;
	createParams.m_position.m_y = 0.0f;
	createParams.m_position.m_z = 1.0f;
	createParams.m_spinSpeed = 0.001f;

	m_modelSlot.Create(&createParams);
	m_sceneView.AddElement(&m_modelSlot);
}

// FUNCTION: LEGORACERS 0x0047c080
void EditCarScreen::CreateCategoryCarousel()
{
	CreateCarousel(&m_categoryCarousel, 0x3e, 0x3b);
	CreateSelector(&m_categorySelector, &m_categoryCarousel, 0x95, 0x4d);

	for (LegoU32 i = 0; i < sizeOfArray(m_categoryIcons); i++) {
		CreateImage(&m_categoryIcons[i], 0x9d, static_cast<undefined2>(0x9e + i));
	}
}

// FUNCTION: LEGORACERS 0x0047c0e0
void EditCarScreen::CreateWidgets()
{
	CreateImage(&m_photoImage, 0x49, 0x49);
	CreateCarScene();
	CreateTextLabel(&m_infoLabel, 0x3a, 0x3a, 0x0b);
	m_infoLabel.WrapText(0x14);

	CreateTextButton(&m_buildButton, 0x9a, 0x42, 0x25);
	CreateTextButton(&m_newCarButton, 0x9b, 0x42, 0x3c);
	CreateTextButton(&m_quickBuildButton, 0x9c, 0x42, 0x3d);

	if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
		CreateTextButton(&m_doneButton, 0x40, 0x46, 0x1e);
		CreateTextButton(&m_backButton, 0x3f, 0x43, 0x0a);
	}
	else {
		CreateTextButton(&m_doneButton, 0x40, 0x46, 0x72);
		CreateTextButton(&m_backButton, 0x3f, 0x45, 0x1f);
	}

	CreateCategoryCarousel();
	CreateTextButton(&m_nameButton, 0x9a, 0x42, 0x25); // [library:config] restyled in LayoutPort
}

// FUNCTION: LEGORACERS 0x0047c1d0
void EditCarScreen::SetupLighting()
{
	ColorRGBA materialColor;
	ColorRGBA lightColor;

	materialColor.m_blu = 0x78;
	materialColor.m_grn = 0x78;
	materialColor.m_red = 0x78;
	materialColor.m_alp = 0x78;
	lightColor.m_blu = 0x78;
	lightColor.m_grn = 0x78;
	lightColor.m_red = 0x78;
	lightColor.m_alp = 0x78;

	SetLighting(&materialColor, &lightColor);
}

// FUNCTION: LEGORACERS 0x0047c210
LegoBool32 EditCarScreen::Initialize(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	LoadBuilderImages(p_context, p_createParams);

	if (!p_context->m_carBuildModel.IsInitialized()) {
		LoadPieceResources(p_context, TRUE);
	}

	if (!p_context->m_modelBuilder.HasMenuResources()) {
		LoadPartResources(p_context, FALSE);
	}

	p_context->m_partResources.SetResourceIndex(1);

	if (!MenuGameScreen::Initialize(p_context, p_createParams)) {
		return FALSE;
	}

	CreateDriverModel();
	LoadCarData();
	UpdateButtonStates();

	m_buildButton.Select(5);
	m_recordCursor.SetSaveSystem(&p_context->m_saveSystem);
	m_recordCursor.Begin(4);
	LayoutPort(); // [library:config]

	return TRUE;
}

// FUNCTION: LEGORACERS 0x0047c2c0
LegoBool32 EditCarScreen::Destroy()
{
	if (!m_initialized) {
		return TRUE;
	}

	m_driverEntity.ResetModelState();

	if (m_bodySceneNode) {
		m_golExport->DestroySceneNode(m_bodySceneNode);
	}

	if (m_driverModel) {
		m_golExport->DestroyModel(m_driverModel);
	}

	return MenuGameScreen::Destroy();
}

// FUNCTION: LEGORACERS 0x0047c320
void EditCarScreen::PopulateCategoryCarousel()
{
	LegoS32 i;
	LegoU32 mask = 1;

	SaveSystem* saveSystem = &m_context->m_saveSystem;
	m_partCategoryUnlockFlags = saveSystem->GetGameState().GetPartUnlockFlags();

	for (i = 0; i < 4; i++) {
		m_partCategoryAvailable[i] = TRUE;
	}

	LegoBool32* available = &m_partCategoryAvailable[4];
	for (i = 8; i; i--) {
		if (m_partCategoryUnlockFlags & mask) {
			*available = TRUE;
		}
		available++;
		mask <<= 1;
	}

	for (i = 0; i < m_context->m_carBuildModel.GetPlacedPieceCount(); i++) {
		LegoS32 index = m_context->m_partSet.FindEntryIndex(m_context->m_carBuildModel.GetPiecePartType(i));
		m_partCategoryAvailable[index] = TRUE;
	}

	for (i = 0; i < 12; i++) {
		if (m_partCategoryAvailable[i]) {
			m_categoryCarousel.AddItem(&m_categoryIcons[i]);
		}
	}
}

// FUNCTION: LEGORACERS 0x0047c400
void EditCarScreen::LoadBuilderImages(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	if (g_editCarImageList != NULL) {
		return;
	}

	g_editCarImageList = p_createParams->m_golExport->CreateImageList();
	if (g_editCarImageList == NULL) {
		GOL_FATALERROR(c_golErrorOutOfMemory);
	}

	g_editCarImageList->LoadImageDefinitions(
		p_createParams->m_renderer,
		"Builder",
		static_cast<LegoBool32>(p_context->m_context->m_useBinaryFiles)
	);
}

// FUNCTION: LEGORACERS 0x0047c450
void EditCarScreen::LoadCarData()
{
	m_activeRecord = &m_context->m_saveSystem.GetActiveRecord();
	m_activeRecord->CopyCarData(m_carBuildSaveBuffer);
	m_context->m_carBuildModel.Deserialize(m_carBuildSaveBuffer);
	PopulateCategoryCarousel();

	if (m_context->m_carBuildModel.GetPlacedPieceCount()) {
		LegoChar name[9];

		m_context->m_carBuildModel.UpdateOffset(0);
		m_context->m_carBuildModel.RebuildModel(1, 0x7f);
		m_context->m_saveSystem.GetActiveRecord().GetChassisName(m_chassisName);

		::strncpy(name, m_chassisName, 8);
		name[8] = '\0';

		LegoPieceLibrary::PieceRecord* pieceRecord = m_context->m_pieceLibrary.FindPieceRecordByName(name);
		LegoS32 pieceType = pieceRecord->m_pieceType;
		m_context->m_partSet.SetSelectedEntry(m_context->m_partSet.FindEntry(pieceType));

		LegoS32 index = m_context->m_partSet.GetSelectedEntry()->GetIndex();
		if (m_partCategoryAvailable[index]) {
			m_categoryCarousel.SelectChild(&m_categoryIcons[index]);
		}

		CreateCarGroup();
	}
	else {
		m_categoryCarousel.SetSelection(0);
		OnWidgetValueChanged(&m_categorySelector);
	}
}

// FUNCTION: LEGORACERS 0x0047c5a0
void EditCarScreen::SaveCarData()
{
	::memset(m_carBuildSaveBuffer, 0, sizeof(m_carBuildSaveBuffer));
	m_context->m_carBuildModel.Serialize(m_carBuildSaveBuffer);
	m_context->m_saveSystem.GetActiveRecord().SetCarData(m_carBuildSaveBuffer);
	m_context->m_saveSystem.GetActiveRecord().GetSelectedRecord()->CopyFrom(&m_context->m_saveSystem.GetActiveRecord());

	m_savePending = TRUE;
}

// FUNCTION: LEGORACERS 0x0047c610
void EditCarScreen::CreateDriverModel()
{
	DriverCosmetics cosmetics;

	m_context->m_modelBuilder.SetExpressionMask(0xffff);
	m_context->m_saveSystem.GetActiveRecord().GetCosmetics(&cosmetics);
	m_driverModel = m_context->m_modelBuilder.BuildDriverModel(&cosmetics, NULL, 0);
	if (m_driverModel == NULL) {
		GOL_FATALERROR(c_golErrorOutOfMemory);
	}

	m_context->m_modelBuilder.ApplyFaceExpression(m_driverModel, &cosmetics);

	m_bodySceneNode = m_golExport->CreateSceneNode();
	m_bodySceneNode->CopyFrom(m_context->m_modelBuilder.GetBodySceneNode(&cosmetics));
	if (m_bodySceneNode == NULL) {
		GOL_FATALERROR(c_golErrorOutOfMemory);
	}

	m_bodyModelPart = m_context->m_modelBuilder.GetBodyModelPart(&cosmetics);
	m_driverEntity.SetModel(m_driverModel, m_bodySceneNode, m_bodyModelPart, g_editCarMaxFloat);
}

// FUNCTION: LEGORACERS 0x0047c720
void EditCarScreen::CreateCarGroup()
{
	AwardCinematicScreen::SceneEntityGroup::CreateParams createParams;
	createParams.m_chassisModels = &m_context->m_chassisModels;
	createParams.m_buildModel = &m_context->m_carBuildModel;
	createParams.m_carEntity = m_context->m_carBuildModel.GetModelEntity();
	createParams.m_driverEntity = &m_driverEntity;
	m_context->m_saveSystem.GetActiveRecord().GetChassisName(createParams.m_chassisName);

	m_carGroup.Create(&createParams);
	m_modelSlot.SetEntity(&m_carGroup);
}

// FUNCTION: LEGORACERS 0x0047c790
void EditCarScreen::UpdateButtonStates()
{
	if (m_context->m_carBuildModel.GetPlacedPieceCount() > 1) {
		if (!m_activeRecord->IsCarSaved()) {
			m_categorySelector.Disable(5);
		}
		else {
			m_categorySelector.Enable(5);
		}

		m_newCarButton.Enable(5);
	}
	else {
		m_categorySelector.Enable(5);
		m_newCarButton.Disable(5);
	}
}

// FUNCTION: LEGORACERS 0x0047c810
void EditCarScreen::LoadQuickBuildCar()
{
	LegoS32 remaining = m_recordCursor.CountRecords(4);
	remaining += 5;

	GolName name;
	while (remaining != 0) {
		SaveRecordList::Record* record = m_recordCursor.SelectNext();
		remaining--;
		record->GetChassisName(name);
		if (::strncmp(m_chassisName, name, sizeof(name)) == 0) {
			record->CopyCarData(m_carBuildSaveBuffer);

			CarBuildModel* model = &m_context->m_carBuildModel;
			model->GetPieceList().RemoveAllEntries();
			model->SetPlacedPieceCount(0);
			m_context->m_carBuildModel.Deserialize(m_carBuildSaveBuffer);
			m_context->m_carBuildModel.UpdateOffset(0);
			m_context->m_carBuildModel.RebuildModel(1, 0x7f);

			m_activeRecord->MarkCarSaved();
			UpdateButtonStates();
			return;
		}
	}
}

// FUNCTION: LEGORACERS 0x0047c900
LegoBool32 EditCarScreen::HasUnsavedChanges()
{
	LegoU8* buffer = new LegoU8[sizeof(m_carBuildSaveBuffer)];
	if (buffer == NULL) {
		GOL_FATALERROR(c_golErrorOutOfMemory);
	}

	::memset(buffer, 0, sizeof(m_carBuildSaveBuffer));
	m_context->m_carBuildModel.Serialize(buffer);
	m_activeRecord->CopyCarData(m_carBuildSaveBuffer);

	LegoBool32 result = ::memcmp(buffer, m_carBuildSaveBuffer, sizeof(m_carBuildSaveBuffer));
	delete[] buffer;
	return result;
}

// FUNCTION: LEGORACERS 0x0047c980
void EditCarScreen::OnIconUnfocused(MenuWidget* p_source)
{
	if (p_source == &m_buildButton) {
		m_nextMenuId = c_menuCarBuild;
	}
	else if (p_source == &m_quickBuildButton) {
		if (TRUE) { // [library:config] LegoRacers4K: no "are you sure"
			m_quickBuildYesButton.PlayPressSound(); // [library:audio] a press without the button's own release
			OnIconUnfocused(&m_quickBuildYesButton);
		}
		else {
			CreateTextButton(&m_quickBuildYesButton, 0x99, 0x46, 0x20);
			CreateTextButton(&m_confirmNoButton, 0x99, 0x45, 0x1f);
			ShowConfirmDialog(&m_quickBuildYesButton, &m_confirmNoButton, 0x7b);
		}
	}
	else if (p_source == &m_newCarButton) {
		if (TRUE) { // [library:config] LegoRacers4K: no "are you sure"
			m_newCarYesButton.PlayPressSound(); // [library:audio] a press without the button's own release
			OnIconUnfocused(&m_newCarYesButton);
		}
		else {
			CreateTextButton(&m_newCarYesButton, 0x99, 0x46, 0x20);
			CreateTextButton(&m_confirmNoButton, 0x99, 0x45, 0x1f);
			ShowConfirmDialog(&m_newCarYesButton, &m_confirmNoButton, 0x7b);
		}
		UpdateButtonStates();
	}
	else if (p_source == &m_nameButton) {
		MiniwinTouch_TextFieldFocus(true); // [library:input] the on-screen keyboard, on touch screens
		return;
	}
	else if (p_source == &m_doneButton) {
		// [library:config] NAME & FINISH: the racer needs a name.
		if (!StoreName()) {
			m_nameFlashMs = 600;
			m_nameButton.Select(5);
			return;
		}
		if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
			m_context->m_modelBuilder.SetMenuFlowFlags(
				m_context->m_modelBuilder.GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowNewRacer
			);
			SetPlayerOneRecord();
		}
		SaveCarData();
		m_nextMenuId = c_menuGarage;
	}
	else if (p_source == &m_backButton) {
		if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
			m_nextMenuId = c_menuEditDriver; // [library:config] back to the driver (the licence is gone)
		}
		else if (FALSE) { // [library:config] LegoRacers4K: no "are you sure"
			CreateTextButton(&m_discardYesButton, 0x99, 0x46, 0x20);
			CreateTextButton(&m_confirmNoButton, 0x99, 0x45, 0x1f);
			ShowConfirmDialog(&m_discardYesButton, &m_confirmNoButton, 0x7b);
		}
		else {
			m_discardYesButton.PlayPressSound(); // [library:audio] a press without the button's own release
			OnIconUnfocused(&m_discardYesButton);
		}
	}
	else if (p_source == &m_discardYesButton) {
		m_nextMenuId = c_menuGarage;
		if (m_dialog->GetOpenCount() > 0) {
			m_dialog->DismissTop();
		}
	}
	else if (p_source == &m_confirmNoButton) {
		m_dialog->DismissTop();
	}
	else if (p_source == &m_quickBuildYesButton) {
		LoadQuickBuildCar();
		if (m_dialog->GetOpenCount() > 0) {
			m_dialog->DismissTop();
		}
	}
	else if (p_source == &m_newCarYesButton) {
		OnWidgetValueChanged(&m_categorySelector);
		if (m_dialog->GetOpenCount() > 0) {
			m_dialog->DismissTop();
		}
	}

	if (m_nextMenuId != 0xffff) {
		m_navPending = TRUE;
	}
	m_clickedWidget = p_source;
}

// FUNCTION: LEGORACERS 0x0047cbc0
void EditCarScreen::OnWidgetValueChanged(MenuWidget* p_source)
{
	if (p_source != &m_categorySelector) {
		return;
	}

	CarBuildModel* model = &m_context->m_carBuildModel;
	model->GetPieceList().RemoveAllEntries();
	model->SetPlacedPieceCount(0);

	MenuWidget* selectedChild = m_categoryCarousel.GetSelectedChild();
	for (LegoU32 i = 0; i < sizeOfArray(m_categoryIcons); i++) {
		if (selectedChild == &m_categoryIcons[i]) {
			m_context->m_partSet.SetSelectedEntry(&m_context->m_partSet.GetEntries()[i]);
			break;
		}
	}

	CarPartSet::Entry* entry = m_context->m_partSet.GetSelectedEntry();
	::strncpy(m_chassisName, entry->GetName(), sizeof(m_chassisName));

	LegoChar name[9];
	::strncpy(name, m_chassisName, sizeof(m_chassisName));
	name[8] = '\0';

	m_context->m_saveSystem.GetActiveRecord().SetChassisName(m_chassisName);
	LegoPieceLibrary::PieceRecord* pieceRecord = m_context->m_pieceLibrary.FindPieceRecordByName(name);
	m_context->m_carBuildModel.PlacePiece(pieceRecord, 0, 0, 0, 3, 0);
	m_context->m_carBuildModel.UpdateOffset(0);
	m_context->m_carBuildModel.RebuildModel(1, 0x7f);

	m_activeRecord->MarkCarSaved();
	CreateCarGroup();
	UpdateButtonStates();
}

// FUNCTION: LEGORACERS 0x0047ccf0
void EditCarScreen::Navigate()
{
	switch (m_nextMenuId) {
	case c_menuEditDriver: // [library:config]
	case c_menuDriverLicense:
		m_context->m_menuStack.Pop();
		m_context->m_partResources.SetResourceIndex(0);
		if (g_editCarImageList) {
			m_golExport->DestroyImageList(g_editCarImageList);
			g_editCarImageList = NULL;
		}
		m_context->m_carBuildModel.Serialize(m_carBuildSaveBuffer);
		m_activeRecord->SetCarData(m_carBuildSaveBuffer);
		// Fall through.
	case c_menuCarBuild:
		m_context->m_menuStack.Push(m_nextMenuId);
		break;
	case c_menuGarage:
		m_context->m_menuStack.Pop();
		if (m_savePending) {
			m_context->m_menuStack.Push(c_menuSaveAll);
		}
		m_context->m_partResources.SetResourceIndex(0);
		if (g_editCarImageList) {
			m_golExport->DestroyImageList(g_editCarImageList);
			g_editCarImageList = NULL;
		}
		break;
	}
}

// FUNCTION: LEGORACERS 0x0047cde0
void EditCarScreen::SetPlayerOneRecord()
{
	MenuGameContext* context = m_context;
	SaveRecordList::Record* record = context->m_saveSystem.GetActiveRecord().GetSelectedRecord();
	GameState& state = context->m_saveSystem.GetGameState();
	LegoU32 value = record->m_recordSource;
	state.GetState().m_inputBindings.m_players[0].m_selectedRecordSource = static_cast<LegoU8>(value);
	state.SetDirty(1);
	value = record->m_saveIndex;
	state.GetState().m_inputBindings.m_players[0].m_selectedSaveIndex = static_cast<LegoU8>(value);
	state.SetDirty(1);
	value = record->m_recordId;
	state.GetState().m_inputBindings.m_players[0].m_selectedRecordId = static_cast<LegoU8>(value);
	state.SetDirty(1);
}

// [library:config] LegoRacers4K: the car preview is centred with a smaller title over it, BUILD /
// REMOVE BRICKS / QUICK BUILD sit between the real left screen edge and the preview, and the racer's
// name is typed into a box under the preview (the licence screen is gone), with NAME & FINISH
// beside it. BACK (ESC) is in the real bottom-left corner.
static GolString s_nameText;
static undefined2 s_nameBuffer[20];
static GolString s_finishText;
static undefined2 s_finishBuffer[20];

static const LegoS32 c_nameBoxGap = 4; // preview frame bottom to box top
static const LegoS32 c_nameBoxHeight = 34;
static const LegoS32 c_nameBoxPad = 8;     // box edge to text
static const LegoS32 c_nameMaxLength = 14; // as the save record holds

void EditCarScreen::LayoutPort()
{
	// The preview, centred.
	MenuWidget* frame = m_sceneView.GetFrame();
	const Rect* view = frame->GetRect();
	PortLayout::MoveBy(frame, 320 - ((view->m_left + view->m_right) >> 1), 0);
	m_sceneView.RefreshViewport();
	const Rect* selector = m_categorySelector.GetRect();
	PortLayout::MoveBy(&m_categorySelector, 320 - ((selector->m_left + selector->m_right) >> 1), 0);
	view = frame->GetRect();

	// The title, smaller, centred over the preview.
	PortLayout::ScaleTitle(&m_infoLabel, 0.7f, 320);

	// The options column, centred between the real left edge and the preview.
	MenuTextButton* buttons[] = {&m_buildButton, &m_newCarButton, &m_quickBuildButton};
	LegoS32 columnLeft = 0x7fffffff;
	LegoS32 columnRight = -0x7fffffff;
	for (MenuTextButton* button : buttons) {
		const Rect* r = button->GetRect();
		LegoS32 textLeft = r->m_left + button->GetImageWidth();
		LegoS32 textRight = r->m_left + button->GetLabelRect()->m_right;
		columnLeft = textLeft < columnLeft ? textLeft : columnLeft;
		columnRight = textRight > columnRight ? textRight : columnRight;
	}
	LegoS32 space = (PortLayout::ScreenLeft() + view->m_left) / 2;
	LegoS32 shift = space - (columnLeft + columnRight) / 2;
	for (MenuTextButton* button : buttons) {
		PortLayout::MoveBy(button, shift, 0);
	}

	PortLayout::PlaceBack(&m_backButton);

	// The name box under the preview; its text is a text-only button.
	LegoS32 boxTop = view->m_bottom + c_nameBoxGap;
	ActiveRecordBuffer& record = m_context->m_saveSystem.GetActiveRecord();
	GolString name;
	undefined2 buffer[24];
	::memset(buffer, 0, sizeof(buffer));
	name.CopyFromBufSelection(buffer, 0x17);
	record.GetName(&name);
	m_nameLength = 0;
	for (LegoS32 i = 0; i < c_nameMaxLength && buffer[i]; i++) {
		m_portName[m_nameLength++] = static_cast<LegoChar>(buffer[i]);
	}
	m_portName[m_nameLength] = '\0';

	m_nameButton.UseStandardTextColors();
	RefreshNameText();
	m_nameButton.UseTextOnly();
	const Rect* nameRect = m_nameButton.GetRect();
	LegoS32 nameHeight = nameRect->m_bottom - nameRect->m_top;
	Rect rect;
	rect.m_left = view->m_left + c_nameBoxPad;
	rect.m_right = view->m_right - c_nameBoxPad;
	rect.m_top = boxTop + ((c_nameBoxHeight - nameHeight) >> 1);
	rect.m_bottom = rect.m_top + nameHeight;
	m_nameButton.SetRect(&rect);

	// NAME & FINISH beside the box.
	PortLayout::SetAscii(&s_finishText, s_finishBuffer, "NAME & FINISH");
	m_doneButton.SetText(&s_finishText);
	m_doneButton.UseTextOnly();
	LegoS32 finishHeight = m_doneButton.GetRect()->m_bottom - m_doneButton.GetRect()->m_top;
	PortLayout::MoveTo(&m_doneButton, view->m_right + 14, boxTop + ((c_nameBoxHeight - finishHeight) >> 1));
	m_doneButton.FitTextRight(640 + MiniwinGetWideExtra() - 6);
}

void EditCarScreen::RefreshNameText()
{
	PortLayout::SetAscii(&s_nameText, s_nameBuffer, m_portName);
	m_nameButton.SetText(&s_nameText);
}

// The typed name goes to the record (and may be a cheat code, as on the licence); FALSE if empty.
LegoBool32 EditCarScreen::StoreName()
{
	if (m_nameLength == 0) {
		return FALSE;
	}
	PortLayout::SetAscii(&s_nameText, s_nameBuffer, m_portName);
	m_context->m_saveSystem.GetActiveRecord().SetName(&s_nameText);
	ApplyNameCheat();
	return TRUE;
}

// The licence screen's cheat names (DriverLicenseScreen::ApplyCheatCode), typed as the racer's name.
extern const LegoChar* g_cheatNames[];

void EditCarScreen::ApplyNameCheat()
{
	static const LegoS32 c_cheatCount = 13;
	LegoU32& flags = m_context->m_context->m_cheatFlags;
	for (LegoS32 i = 0; i < c_cheatCount; i++) {
		if (::strcmp(g_cheatNames[i], m_portName) != 0) {
			continue;
		}
		if (i == c_cheatCount - 1) {
			flags = 0;
			return;
		}
		LegoU32 flag = 1u << i;
		if (flags & flag) {
			flags &= ~flag;
			return;
		}
		flags |= flag;
		switch (flag) {
		case c_pgllrd:
			flags &= ~(c_pgllyll | c_pgllgrn | c_rpcrnly);
			break;
		case c_pgllyll:
			flags &= ~(c_pgllrd | c_pgllgrn | c_rpcrnly);
			break;
		case c_pgllgrn:
			flags &= ~(c_pgllrd | c_pgllyll | c_rpcrnly);
			break;
		case c_rpcrnly:
			flags &= ~(c_pgllrd | c_pgllyll | c_pgllgrn | c_mxpmx);
			break;
		case c_mxpmx:
			flags &= ~c_rpcrnly;
			break;
		case c_nwhls:
			if ((flags & c_nchsss) && (flags & c_ndrvr)) {
				flags &= ~c_ndrvr;
			}
			break;
		case c_nchsss:
			if ((flags & c_nwhls) && (flags & c_ndrvr)) {
				flags &= ~c_nwhls;
			}
			break;
		case c_ndrvr:
			if ((flags & c_nchsss) && (flags & c_nwhls)) {
				flags &= ~c_nchsss;
			}
			break;
		}
		return;
	}
}

// Typing anywhere on this screen edits the name (the font has capitals only).
void EditCarScreen::OnChar(undefined4 p_char)
{
	LegoU32 ch = p_char & 0xffff;
	if (ch == '\b') {
		if (m_nameLength > 0) {
			m_portName[--m_nameLength] = '\0';
			RefreshNameText();
		}
		m_caretMs = 0;
		return;
	}
	if (ch >= 'a' && ch <= 'z') {
		ch -= 'a' - 'A';
	}
	LegoBool32 allowed = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' ||
						 (ch < 0x80 && ::strchr("!&'()*+,-./:;=?", static_cast<LegoChar>(ch)) && ch);
	if (!allowed || m_nameLength >= c_nameMaxLength || (ch == ' ' && m_nameLength == 0)) {
		return;
	}
	m_portName[m_nameLength++] = static_cast<LegoChar>(ch);
	m_portName[m_nameLength] = '\0';
	RefreshNameText();
	m_caretMs = 0;
}

LegoBool32 EditCarScreen::Update(undefined4 p_elapsed)
{
	m_caretMs = (m_caretMs + p_elapsed) % 1000;
	m_nameFlashMs = m_nameFlashMs > static_cast<LegoS32>(p_elapsed) ? m_nameFlashMs - p_elapsed : 0;
	return MenuGameScreen::Update(p_elapsed);
}

// The name box: a thin border (white while its text is selected, red while it asks for a name)
// and a blinking caret after the text.
LegoBool32 EditCarScreen::Draw(Rect* p_arg1, Rect* p_arg2)
{
	LegoBool32 result = MenuGameScreen::Draw(p_arg1, p_arg2);
	if (!m_initialized) {
		return result;
	}
	const Rect* view = m_sceneView.GetFrame()->GetRect();
	LegoFloat left = static_cast<LegoFloat>(view->m_left);
	LegoFloat right = static_cast<LegoFloat>(view->m_right);
	LegoFloat top = static_cast<LegoFloat>(view->m_bottom + c_nameBoxGap);
	LegoFloat bottom = top + c_nameBoxHeight;
	LegoBool32 lit = (m_nameButton.GetStateFlags() & MenuIcon::c_flagSelected) != 0;
	LegoU32 color = m_nameFlashMs ? 0xffe03030 : lit ? 0xffffffff : 0xff9a9a9a;
	LegoFloat t = lit || m_nameFlashMs ? 2.5f : 1.5f;
	MiniwinStill_Fill(left - t, top - t, right + t, top, color);
	MiniwinStill_Fill(left - t, bottom, right + t, bottom + t, color);
	MiniwinStill_Fill(left - t, top, left, bottom, color);
	MiniwinStill_Fill(right, top, right + t, bottom, color);
	if (m_caretMs < 550) {
		const Rect* name = m_nameButton.GetRect();
		LegoFloat x =
			static_cast<LegoFloat>(name->m_left + (m_nameLength ? m_nameButton.GetLabelRect()->m_right : 0)) + 2.0f;
		MiniwinStill_Fill(x, top + 7.0f, x + 2.0f, bottom - 7.0f, 0xffffffff);
	}
	return result;
}

// [library:config] LegoRacers4K: Build Car loads and frees the builder's pictures itself now (this
// screen is skipped).
void PortLoadBuilderImages(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	if (g_editCarImageList != NULL) {
		return;
	}
	g_editCarImageList = p_createParams->m_golExport->CreateImageList();
	if (g_editCarImageList == NULL) {
		GOL_FATALERROR(c_golErrorOutOfMemory);
	}
	g_editCarImageList->LoadImageDefinitions(
		p_createParams->m_renderer,
		"Builder",
		static_cast<LegoBool32>(p_context->m_context->m_useBinaryFiles)
	);
}

void PortReleaseBuilderImages(GolExport* p_golExport)
{
	if (g_editCarImageList) {
		p_golExport->DestroyImageList(g_editCarImageList);
		g_editCarImageList = NULL;
	}
}

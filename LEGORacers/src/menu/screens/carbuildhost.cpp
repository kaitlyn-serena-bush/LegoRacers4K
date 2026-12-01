// [library:config] LegoRacers4K: the brick builder is the whole Build Car screen. The chassis
// screen that came before it (EditCarScreen) is skipped: this file does its work here. It loads the
// racer's car, picks the chassis (the CHASSIS tab), QUICK BUILD and CLEAR CAR (all three undo with
// Ctrl+Z), the name box, TEST DRIVE, NAME & FINISH and BACK (ESC).

#include "app/cheatflags.h"
#include "audio/soundgroupbinding.h"
#include "golstring.h"
#include "menu/menugamecontext.h"
#include "menu/menuscreencreateparams.h"
#include "menu/menuscreenid.h"
#include "menu/menusounds.h"
#include "menu/portlayout.h"
#include "menu/screens/carbuildscreen.h"
#include "race/data/racenameentry.h"
#include "racer/drivermodelbuilder.h"

#include <SDL3/SDL_log.h>
#include <string.h>

// The racer a TEST DRIVE from here drove (its save list, save and id: the records are loaded again
// after the race): the Build Menu opens Build Car for it again when the drive ends
// (GarageScreen::Initialize).
PortRecordId g_portTestDriveRecord = {FALSE, 0, 0, 0, {0}, 0};

LegoU32 PortRecordCarHash(SaveRecordList::Record* p_record)
{
	LegoU8 car[0x202];
	::memset(car, 0, sizeof(car));
	p_record->CopyCarData(car);
	LegoU32 hash = 2166136261u;
	for (LegoU32 i = 0; i < sizeof(car); i++) {
		hash = (hash ^ car[i]) * 16777619u;
	}
	return hash;
}

// The builder's pictures (EditCarScreen keeps them in its own list).
void PortLoadBuilderImages(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams);
void PortReleaseBuilderImages(GolExport* p_golExport);
extern const LegoChar* g_cheatNames[];

// Before the screen's widgets are made: the pieces, the builder's pictures and the racer's car
// (what EditCarScreen::Initialize and LoadCarData did).
void CarBuildScreen::PortPrepareCar(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams)
{
	PortLoadBuilderImages(p_context, p_createParams);
	if (!p_context->m_carBuildModel.IsInitialized()) {
		LoadPieceResources(p_context, TRUE);
	}
	if (!p_context->m_modelBuilder.HasMenuResources()) {
		LoadPartResources(p_context, FALSE);
	}
	p_context->m_partResources.SetResourceIndex(1);

	CarBuildModel* model = &p_context->m_carBuildModel;
	ActiveRecordBuffer* record = &p_context->m_saveSystem.GetActiveRecord();
	LegoU8 buffer[c_carBuildSaveBufferSize];
	record->CopyCarData(buffer);
	model->Deserialize(buffer);
	if (model->GetPlacedPieceCount()) {
		model->UpdateOffset(0);
		model->RebuildModel(1, 0x7f);
		GolName chassis;
		record->GetChassisName(chassis);
		LegoChar name[9];
		::strncpy(name, chassis, 8);
		name[8] = '\0';
		LegoPieceLibrary::PieceRecord* piece = p_context->m_pieceLibrary.FindPieceRecordByName(name);
		if (piece) {
			p_context->m_partSet.SetSelectedEntry(p_context->m_partSet.FindEntry(piece->m_pieceType));
		}
	}
	else {
		m_context = p_context;
		PortSetChassis(0, FALSE); // a new car starts on the first chassis
	}
	m_portAskOpen = FALSE;
	m_portAskChoice = 1;
	m_portAskHover = -1;
	::memset(m_portStartCar, 0, sizeof(m_portStartCar));
	p_context->m_carBuildModel.Serialize(m_portStartCar);
	m_portQuickCursor.SetSaveSystem(&p_context->m_saveSystem);
	m_portQuickCursor.Begin(4);
	m_portSavePending = FALSE;
	m_portExit = c_portExitNone;
	m_portUndoCarCount = 0;
	m_portRedoCarCount = 0;
	m_portNoticeMs = 0;
	m_portTyping = FALSE;
	m_portNameFlashMs = 0;
	m_portCaretMs = 0;
	m_portHoverBottom = -1;
	m_portHoverCarTool = -1;
	m_portHoverName = FALSE;
}

// The first four sets are always there; the rest come with the game's unlocks (all open from the
// start, GameState::UnlockEverything).
LegoBool32 CarBuildScreen::PortChassisUnlocked(LegoS32 p_set)
{
	if (p_set < 0 || p_set >= c_partCategoryCount || p_set >= m_context->m_partSet.GetEntryCount()) {
		return FALSE;
	}
	if (p_set < c_alwaysAvailablePartCategoryCount) {
		return TRUE;
	}
	LegoU32 flags = m_context->m_saveSystem.GetGameState().GetPartUnlockFlags();
	return (flags & (1u << (p_set - c_alwaysAvailablePartCategoryCount))) != 0;
}

LegoS32 CarBuildScreen::PortCurrentSet()
{
	CarPartSet::Entry* entry = m_context->m_partSet.GetSelectedEntry();
	return entry ? entry->GetIndex() : 0;
}

void CarBuildScreen::PortTakeSnapshot(PortSnapshot* p_snapshot)
{
	::memset(p_snapshot->m_car, 0, sizeof(p_snapshot->m_car));
	m_context->m_carBuildModel.Serialize(p_snapshot->m_car);
	m_context->m_saveSystem.GetActiveRecord().GetChassisName(p_snapshot->m_chassis);
}

void CarBuildScreen::PortRestoreSnapshot(const PortSnapshot* p_snapshot)
{
	CarBuildModel* model = &m_context->m_carBuildModel;
	LegoU8 buffer[c_carBuildSaveBufferSize];
	::memcpy(buffer, p_snapshot->m_car, sizeof(buffer));
	model->GetPieceList().RemoveAllEntries();
	model->SetPlacedPieceCount(0);
	model->Deserialize(buffer);
	GolName chassis;
	::memcpy(chassis, p_snapshot->m_chassis, sizeof(chassis));
	m_context->m_saveSystem.GetActiveRecord().SetChassisName(chassis);
	LegoChar name[9];
	::strncpy(name, chassis, 8);
	name[8] = '\0';
	LegoPieceLibrary::PieceRecord* piece = m_context->m_pieceLibrary.FindPieceRecordByName(name);
	if (piece) {
		m_context->m_partSet.SetSelectedEntry(m_context->m_partSet.FindEntry(piece->m_pieceType));
	}
	m_portChassisCursor = PortCurrentSet();
	PortCarChanged();
}

// Everything that looked at the old car looks again.
void CarBuildScreen::PortCarChanged()
{
	CarBuildModel* model = &m_context->m_carBuildModel;
	// The offset comes from the chassis brick (its ride height and centre): work it out again for
	// the car as it is now. The cached one is the old chassis's, which left a new chassis floating or
	// sunk against its wheels and the driver off the seat.
	model->UpdateOffset(FALSE);
	model->RebuildModel(1, 0x7f);
	PortClearPaintPreview();
	m_partPlacement.RebuildCarGroup(); // the new chassis's wheels and height
	m_portShapesPieceCount = -1;
	m_portGridSignature = -1;
	m_nextMode = c_modeResetView;
}

// Before a whole-car change: the car as it is goes on the undo list (Ctrl+Z puts it back).
void CarBuildScreen::PortPushCarAction()
{
	if (m_portUndoCarCount == c_portSnapshotMax) {
		::memmove(m_portUndoCars, m_portUndoCars + 1, sizeof(PortSnapshot) * (c_portSnapshotMax - 1));
		m_portUndoCarCount--;
	}
	PortTakeSnapshot(&m_portUndoCars[m_portUndoCarCount++]);
	PortPushHistory(c_portCarAction, 0, 0);
	m_portRedoCount = 0;
	m_portRedoCarCount = 0;
}

LegoBool32 CarBuildScreen::PortUndoCar()
{
	if (m_portUndoCarCount == 0) {
		return FALSE;
	}
	if (m_portRedoCarCount == c_portSnapshotMax) {
		::memmove(m_portRedoCars, m_portRedoCars + 1, sizeof(PortSnapshot) * (c_portSnapshotMax - 1));
		m_portRedoCarCount--;
	}
	PortTakeSnapshot(&m_portRedoCars[m_portRedoCarCount++]);
	PortRestoreSnapshot(&m_portUndoCars[--m_portUndoCarCount]);
	SDL_Log("Build car: undo whole car");
	m_portNoticeMs = 0;
	return TRUE;
}

LegoBool32 CarBuildScreen::PortRedoCar()
{
	if (m_portRedoCarCount == 0) {
		return FALSE;
	}
	if (m_portUndoCarCount == c_portSnapshotMax) {
		::memmove(m_portUndoCars, m_portUndoCars + 1, sizeof(PortSnapshot) * (c_portSnapshotMax - 1));
		m_portUndoCarCount--;
	}
	PortTakeSnapshot(&m_portUndoCars[m_portUndoCarCount++]);
	PortRestoreSnapshot(&m_portRedoCars[--m_portRedoCarCount]);
	return TRUE;
}

// A new chassis: the car starts again on it (EditCarScreen::OnWidgetValueChanged).
void CarBuildScreen::PortSetChassis(LegoS32 p_set, LegoBool32 p_undoable)
{
	CarPartSet* set = &m_context->m_partSet;
	if (p_set < 0 || p_set >= set->GetEntryCount()) {
		return;
	}
	CarBuildModel* model = &m_context->m_carBuildModel;
	LegoBool32 hadBricks = model->GetPlacedPieceCount() > 1;
	if (p_undoable) {
		PortPushCarAction();
	}
	model->GetPieceList().RemoveAllEntries();
	model->SetPlacedPieceCount(0);
	set->SetSelectedEntry(&set->GetEntries()[p_set]);
	CarPartSet::Entry* entry = set->GetSelectedEntry();
	GolName chassis;
	::memset(chassis, 0, sizeof(chassis));
	::strncpy(chassis, entry->GetName(), sizeof(chassis));
	m_context->m_saveSystem.GetActiveRecord().SetChassisName(chassis);
	LegoChar name[9];
	::strncpy(name, chassis, 8);
	name[8] = '\0';
	LegoPieceLibrary::PieceRecord* piece = m_context->m_pieceLibrary.FindPieceRecordByName(name);
	model->PlacePiece(piece, 0, 0, 0, 3, 0);
	SDL_Log("Build car: chassis %d (%s)", static_cast<int>(p_set), name);
	if (p_undoable) {
		PortCarChanged();
		m_portNoticeMs = hadBricks ? 6000 : 0;
		m_soundGroupBinding->PlaySoundByIndex(0x10);
	}
	else {
		model->UpdateOffset(0);
		model->RebuildModel(1, 0x7f);
	}
}

// One of the game's own cars on this chassis (each press, the next one).
void CarBuildScreen::PortQuickBuild()
{
	LegoS32 remaining = static_cast<LegoS32>(m_portQuickCursor.CountRecords(4)) + 5;
	GolName chassis;
	m_context->m_saveSystem.GetActiveRecord().GetChassisName(chassis);
	while (remaining-- > 0) {
		SaveRecordList::Record* record = m_portQuickCursor.SelectNext();
		if (!record) {
			continue;
		}
		GolName name;
		record->GetChassisName(name);
		if (::strncmp(chassis, name, sizeof(name)) != 0) {
			continue;
		}
		PortPushCarAction();
		LegoU8 buffer[c_carBuildSaveBufferSize];
		record->CopyCarData(buffer);
		CarBuildModel* model = &m_context->m_carBuildModel;
		model->GetPieceList().RemoveAllEntries();
		model->SetPlacedPieceCount(0);
		model->Deserialize(buffer);
		PortCarChanged();
		SDL_Log("Build car: quick build (%d pieces)", static_cast<int>(model->GetPlacedPieceCount()));
		m_soundGroupBinding->PlaySoundByIndex(0x10);
		return;
	}
	MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
}

// Just the chassis again.
void CarBuildScreen::PortClearCar()
{
	if (m_context->m_carBuildModel.GetPlacedPieceCount() <= 1) {
		MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
		return;
	}
	PortSetChassis(PortCurrentSet(), TRUE);
	m_portNoticeMs = 0;
}

void CarBuildScreen::PortLoadName()
{
	GolString name;
	undefined2 buffer[24];
	::memset(buffer, 0, sizeof(buffer));
	name.CopyFromBufSelection(buffer, 0x17);
	m_context->m_saveSystem.GetActiveRecord().GetName(&name);
	m_portNameLength = 0;
	for (LegoS32 i = 0; i < c_portNameMax && buffer[i]; i++) {
		m_portName[m_portNameLength++] = static_cast<LegoChar>(buffer[i]);
	}
	m_portName[m_portNameLength] = '\0';
	::memcpy(m_portStartName, m_portName, sizeof(m_portStartName));
	SDL_Log("Build car: racer '%s'", m_portName);
}

// The typed name goes to the record (and may be a cheat code, as on the licence); FALSE if empty.
LegoBool32 CarBuildScreen::PortStoreName()
{
	if (m_portNameLength == 0) {
		return FALSE;
	}
	static GolString s_name;
	static undefined2 s_buffer[20];
	PortLayout::SetAscii(&s_name, s_buffer, m_portName);
	m_context->m_saveSystem.GetActiveRecord().SetName(&s_name);
	PortApplyNameCheat();
	return TRUE;
}

// The licence screen's cheat names (as EditCarScreen::ApplyNameCheat).
void CarBuildScreen::PortApplyNameCheat()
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

// The car and name into the racer's record (EditCarScreen::SaveCarData; a new racer becomes
// player one's racer, as before).
void CarBuildScreen::PortSaveRacer()
{
	DriverModelBuilder* builder = &m_context->m_modelBuilder;
	if (builder->GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
		builder->SetMenuFlowFlags(builder->GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowNewRacer);
		ActiveRecordBuffer* active = &m_context->m_saveSystem.GetActiveRecord();
		SaveRecordList::Record* record = active->GetSelectedRecord();
		GameState& state = m_context->m_saveSystem.GetGameState();
		if (record) {
			state.GetState().m_inputBindings.m_players[0].m_selectedRecordSource =
				static_cast<LegoU8>(record->m_recordSource);
			state.GetState().m_inputBindings.m_players[0].m_selectedSaveIndex =
				static_cast<LegoU8>(record->m_saveIndex);
			state.GetState().m_inputBindings.m_players[0].m_selectedRecordId = static_cast<LegoU8>(record->m_recordId);
			state.SetDirty(1);
		}
	}
	::memset(m_carBuildSaveBuffer, 0, c_carBuildSaveBufferSize);
	m_context->m_carBuildModel.Serialize(m_carBuildSaveBuffer);
	ActiveRecordBuffer* active = &m_context->m_saveSystem.GetActiveRecord();
	active->SetCarData(m_carBuildSaveBuffer);
	if (active->GetSelectedRecord()) {
		active->GetSelectedRecord()->CopyFrom(active);
	}
	m_portSavePending = TRUE;
}

// BACK, NAME & FINISH and TEST DRIVE. The last two need a name: the box flashes and takes the
// keys instead.
void CarBuildScreen::PortExit(LegoS32 p_exit)
{
	if (m_navPending) {
		return;
	}
	// [library:audio] Every way out (BACK, FINISH, TEST DRIVE, Esc, pad buttons, the question's
	// answer) is a button press, with the one shared press sound.
	MenuSound_PlayPress(m_soundGroupBinding, p_exit == c_portExitBack ? MenuSound_c_back : 0);
	PortClearPaintPreview();
	if (p_exit == c_portExitBack && !m_portAskOpen && PortHasUnsavedChanges()) {
		m_portAskOpen = TRUE;
		m_portAskChoice = 1; // KEEP BUILDING first: a stray Enter loses nothing
		PortSetTyping(FALSE);
		return;
	}
	m_portAskOpen = FALSE;
	if (p_exit != c_portExitBack) {
		if (!PortStoreName()) {
			m_portNameFlashMs = 4000; // the box turns red and a note asks for a name
			PortSetTyping(TRUE);
			MenuSound_PlayDeny(m_soundGroupBinding); // [library:audio]
			return;
		}
		PortSaveRacer();
	}
	PortSetTyping(FALSE);
	SDL_Log("Build car: exit %d, name '%s'", static_cast<int>(p_exit), m_portName);
	m_portExit = p_exit;
	m_nextMenuId = 0x11; // Navigate looks at m_portExit
	m_navPending = TRUE;
}

void CarBuildScreen::PortSetTyping(LegoBool32 p_typing)
{
	m_portTyping = p_typing;
	m_portCaretMs = 0;
}

void CarBuildScreen::Navigate()
{
	MenuGameContext* context = m_context;
	LegoS32 exit = m_portExit;
	m_portExit = c_portExitNone;

	context->m_partResources.SetResourceIndex(0);
	PortReleaseBuilderImages(m_golExport);

	if (exit == c_portExitBack) {
		if (context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
			// Back to the driver; the car so far stays with the racer being made.
			::memset(m_carBuildSaveBuffer, 0, c_carBuildSaveBufferSize);
			context->m_carBuildModel.Serialize(m_carBuildSaveBuffer);
			context->m_saveSystem.GetActiveRecord().SetCarData(m_carBuildSaveBuffer);
			context->m_menuStack.Pop();
			context->m_menuStack.Push(c_menuEditDriver);
		}
		else {
			context->m_menuStack.Pop(); // the changes are dropped
		}
		return;
	}

	if (exit == c_portExitTestDrive) {
		// GarageScreen::StartTestDrive with this racer; the Build Menu brings it back here after.
		LegoRacers::Context* game = context->m_context;
		GolName name;
		::strcpy(name, "test");
		RaceNameEntry* race = static_cast<RaceNameEntry*>(context->m_raceNames.GetName(name));
		ActiveRecordBuffer* active = &context->m_saveSystem.GetActiveRecord();
		SaveRecordList::Record* record = active->GetSelectedRecord();
		if (race && record) {
			game->m_circuitName[0] = '\0';
			game->m_raceMode = LegoRacers::Context::c_raceModeSingle;
			::memcpy(game->m_raceSlots[0].m_folderName, race->GetFolderName(), sizeof(GolName));
			::memcpy(game->m_raceSlots[0].m_raceName, race->GetName(), sizeof(GolName));
			game->m_raceSlots[0].m_enabled = TRUE;
			game->m_raceSlots[0].m_mirror = race->GetMirror();
			game->m_racerCount = 1;
			game->m_flags |= LegoRacers::Context::c_flagReturnToGarage;
			active->SetSelectedRecordCount(1);
			context->m_modelBuilder.SetMenuFlowFlags(
				context->m_modelBuilder.GetMenuFlowFlags() & ~DriverModelBuilder::c_menuFlowVersus
			);
			active->SetSelectedRecord(record);
			GameState& state = context->m_saveSystem.GetGameState();
			state.GetState().m_inputBindings.m_players[0].m_selectedRecordSource =
				static_cast<LegoU8>(record->m_recordSource);
			state.GetState().m_inputBindings.m_players[0].m_selectedSaveIndex =
				static_cast<LegoU8>(record->m_saveIndex);
			state.GetState().m_inputBindings.m_players[0].m_selectedRecordId = static_cast<LegoU8>(record->m_recordId);
			state.SetDirty(1);
			g_portTestDriveRecord.m_pending = TRUE;
			g_portTestDriveRecord.m_source = record->m_recordSource;
			g_portTestDriveRecord.m_saveIndex = record->m_saveIndex;
			g_portTestDriveRecord.m_id = record->m_recordId;
			::memset(g_portTestDriveRecord.m_name, 0, sizeof(g_portTestDriveRecord.m_name));
			record->GetName(g_portTestDriveRecord.m_name);
			g_portTestDriveRecord.m_carHash = PortRecordCarHash(record);
			SDL_Log("Build car: test drive");
			context->m_menuStack.ResetSize();
			context->m_menuStack.Push(c_menuSaveAll); // saves, then the race starts
			return;
		}
		// No test track: finish instead.
	}

	// NAME & FINISH: back to the Build Menu, saving on the way.
	context->m_menuStack.Pop();
	if (m_portSavePending) {
		context->m_menuStack.Push(c_menuSaveAll);
	}
}

// Typing edits the name while the box has the keys (the font has capitals only).
void CarBuildScreen::OnChar(undefined4 p_char)
{
	if (!m_portTyping || m_portHelpOpen) {
		return;
	}
	LegoU32 ch = p_char & 0xffff;
	if (ch == '\b') {
		if (m_portNameLength > 0) {
			m_portName[--m_portNameLength] = '\0';
		}
		m_portCaretMs = 0;
		return;
	}
	if (ch >= 'a' && ch <= 'z') {
		ch -= 'a' - 'A';
	}
	LegoBool32 allowed = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' ||
						 (ch < 0x80 && ch && ::strchr("!&'*+,-./:;=?", static_cast<LegoChar>(ch)));
	if (!allowed || m_portNameLength >= c_portNameMax || (ch == ' ' && m_portNameLength == 0)) {
		return;
	}
	m_portName[m_portNameLength++] = static_cast<LegoChar>(ch);
	m_portName[m_portNameLength] = '\0';
	m_portCaretMs = 0;
	m_portNameFlashMs = 0; // the "please enter a name" note goes once there is one
}

// Unsaved: editing a racer whose car or name changed since Build Car opened. A new racer's BACK
// goes to Build Driver and keeps the car, so it loses nothing.
LegoBool32 CarBuildScreen::PortHasUnsavedChanges()
{
	if (m_context->m_modelBuilder.GetMenuFlowFlags() & DriverModelBuilder::c_menuFlowNewRacer) {
		return FALSE;
	}
	LegoU8 car[c_carBuildSaveBufferSize];
	::memset(car, 0, sizeof(car));
	m_context->m_carBuildModel.Serialize(car);
	return ::memcmp(car, m_portStartCar, sizeof(car)) != 0 || ::strcmp(m_portName, m_portStartName) != 0;
}

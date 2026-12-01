#ifndef CARBUILDSCREEN_H
#define CARBUILDSCREEN_H

#include "compat.h"
#include "decomp.h"
#include "golstringtable.h"
#include "menu/screens/carmodelscreenbase.h"
#include "menu/screens/saverecordcursor.h"
#include "menu/widgets/brickgrid.h"
#include "menu/widgets/menubutton.h"
#include "menu/widgets/menuhotspotbutton.h"
#include "model/legopiecelibrary.h"

// [library:config] LegoRacers4K: the racer a TEST DRIVE from Build Car drove (pointers to records do
// not survive a race).
struct PortRecordId {
	LegoBool32 m_pending;
	LegoU32 m_source;
	LegoU32 m_saveIndex;
	LegoU32 m_id;
	LegoChar m_name[24]; // the racer's name and car find it again (a new racer's slot moves when saved)
	LegoU32 m_carHash;
};
LegoU32 PortRecordCarHash(SaveRecordList::Record* p_record);
extern PortRecordId g_portTestDriveRecord;

// VTABLE: LEGORACERS 0x004b2a38
// SIZE 0x3c34
class CarBuildScreen : public CarModelScreenBase {
public:
	CarBuildScreen();

	LegoBool32 HandleKeyDown(MenuWidget*, InputEventQueue::Event*, undefined4, undefined4) override; // vtable+0x18
	LegoBool32 HandleKeyUp(MenuWidget*, InputEventQueue::Event*, undefined4, undefined4) override;   // vtable+0x1c
	void OnWidgetFocused(MenuWidget*) override;                                                      // vtable+0x20
	void OnWidgetUnfocused(MenuWidget*) override;                                                    // vtable+0x24
	undefined4 OnWidgetKeyDown(MenuWidget*, void*, undefined4, undefined4) override;                 // vtable+0x28
	void OnIconFocused(MenuIcon*) override;                                                          // vtable+0x34
	void OnIconUnfocused(MenuWidget*) override;                                                      // vtable+0x38
	void OnWidgetValueChanged(MenuWidget*) override;                                                 // vtable+0x44
	void CreateWidgets() override;                                                                   // vtable+0x4c
	void Reset() override;                                                                           // vtable+0x54
	~CarBuildScreen() override;                                                                      // vtable+0x68
	LegoBool32 Destroy() override;                                                                   // [library:input]
	LegoBool32 Update(undefined4) override;                                                          // vtable+0x78
	LegoBool32 Initialize(MenuGameContext*, MenuScreenCreateParams*) override;                       // vtable+0x8c
	GolString* GetHelpString(undefined4) override;                                                   // vtable+0x98
	GolFont* GetHelpFont(undefined4) override;                                                       // vtable+0x9c
	LegoBool32 Draw(Rect*, Rect*) override;
	void Navigate() override;      // [library:config]
	void OnChar(undefined4) override; // [library:config]                                                          // [library:config]

	// FUNCTION: LEGORACERS 0x00474be0
	void GetTooltipLayout(LegoS32*, LegoS32*, LegoS32* p_wrapWidth, LegoS32*) override
	{
		*p_wrapWidth = 0;
	} // vtable+0xa0

	void EnterBrowseMode() override;    // vtable+0xa4
	void ExitBrowseMode() override;     // vtable+0xa8
	void EnterCarViewMode() override;   // vtable+0xac
	void ExitCarViewMode() override;    // vtable+0xb0
	void EnterPieceViewMode() override; // vtable+0xb4
	void ExitPieceViewMode() override;  // vtable+0xb8
	void EnterBusyMode() override;      // vtable+0xbc
	void ExitBusyMode() override;       // vtable+0xc0

	// SYNTHETIC: LEGORACERS 0x00473790
	// CarBuildScreen::`scalar deleting destructor'

protected:
	enum {
		c_carBuildRegionSource = 0x50000000,
		c_carBuildDragThreshold = 5,
		c_carBuildDragDelay = 100,
		c_carBuildClickDelay = 500,
		c_carBuildKeyboardA = InputDevice::c_sourceKeyboard | 0x1e,
		c_carBuildKeyboardS = InputDevice::c_sourceKeyboard | 0x1f,
		c_carBuildKeyboardD = InputDevice::c_sourceKeyboard | 0x20,
		c_carBuildKeyboardX = InputDevice::c_sourceKeyboard | 0x2d,
		c_carBuildKeyboardNumpad7 = InputDevice::c_sourceKeyboard | 0x47,
		c_carBuildKeyboardUp = InputDevice::c_sourceKeyboard | 0x48,
		c_carBuildKeyboardPageUpNum = InputDevice::c_sourceKeyboard | 0x49,
		c_carBuildKeyboardMinus = InputDevice::c_sourceKeyboard | 0x4a,
		c_carBuildKeyboardLeft = InputDevice::c_sourceKeyboard | 0x4b,
		c_carBuildKeyboardNumpad5 = InputDevice::c_sourceKeyboard | 0x4c,
		c_carBuildKeyboardRight = InputDevice::c_sourceKeyboard | 0x4d,
		c_carBuildKeyboardPlus = InputDevice::c_sourceKeyboard | 0x4e,
		c_carBuildKeyboardEnd = InputDevice::c_sourceKeyboard | 0x4f,
		c_carBuildKeyboardDown = InputDevice::c_sourceKeyboard | 0x50,
		c_carBuildKeyboardPageDownNum = InputDevice::c_sourceKeyboard | 0x51,
		c_carBuildKeyboardPageUp = InputDevice::c_sourceKeyboard | 0xc9,
		c_carBuildKeyboardPageDown = InputDevice::c_sourceKeyboard | 0xd1,
		c_carBuildKeyboardInsert = InputDevice::c_sourceKeyboard | 0xd2,
		c_carBuildKeyboardDelete = InputDevice::c_sourceKeyboard | 0xd3,
		c_carBuildMouseButton0 = InputDevice::c_sourceMouse,
		c_carBuildMouseButton1 = InputDevice::c_sourceMouse | 1
	};

	LegoBool32 HandleSceneClick(InputEventQueue::Event* p_event, undefined4 p_cursorX, undefined4 p_cursorY);
	LegoBool32 PointInRect(Rect* p_rect, LegoS32 p_x, LegoS32 p_y);
	void HandleCursorDrag(LegoS32 p_deltaX, LegoS32 p_deltaY);
	LegoBool32 HandleBuildKey(
		MenuWidget* p_source,
		InputEventQueue::Event* p_event,
		undefined4 p_cursorX,
		undefined4 p_cursorY
	);
	LegoBool32 HandleViewModeKey(
		MenuWidget* p_source,
		InputEventQueue::Event* p_event,
		undefined4 p_cursorX,
		undefined4 p_cursorY
	);
	LegoBool32 HandleMouseButton(InputEventQueue::Event* p_event, undefined4 p_cursorX, undefined4 p_cursorY);
	LegoBool32 RouteWidgetKeyUp(
		MenuWidget* p_source,
		InputEventQueue::Event* p_event,
		undefined4 p_cursorX,
		undefined4 p_cursorY
	);
	void UpdateHoverRegions();
	void HandleViewDrag(LegoS32 p_deltaX, LegoS32 p_deltaY);
	LegoBool32 UndoPiece();

	// [library:input] LegoRacers4K: the brick follows the mouse, left click / Space / Enter places,
	// right drag turns the camera, WASD and arrows move, Q/E rotate, Ctrl+Z / Ctrl+Y undo and redo;
	// pads are read directly (see carbuildscreen.cpp). The move and camera pads are gone.
	LegoS32 HandlePortKey(MenuWidget* p_source, InputEventQueue::Event* p_event, undefined4 p_x, undefined4 p_y);
	void PortPlace();
	void PortUndo();
	void PortRedo();
	void PortRotate(LegoS32 p_turns);
	void PortMove(LegoU32 p_arrowKey, LegoBool32 p_repeat);
	void PortFollowMouse();
	void PortUpdatePads(LegoU32 p_elapsed);
	LegoBool32 CursorInScene(LegoS32* p_x, LegoS32* p_y);

	struct RedoEntry {
		LegoPieceLibrary::PieceRecord* m_record;
		LegoS32 m_x;
		LegoS32 m_y;
		LegoS32 m_rotation;
		LegoS32 m_colorRecordIndex;
		LegoS32 m_partType;
		LegoS32 m_paintIndex;  // [library:config] >= 0: a paint (m_x old colour, m_colorRecordIndex new)
		LegoS32 m_removeIndex; // [library:config] >= 0: a right-click removal of that piece
	};
	enum {
		c_portRedoMax = 64
	};
	RedoEntry m_portRedo[c_portRedoMax];
	LegoS32 m_portRedoCount;
	LegoS32 m_portLastX;
	LegoS32 m_portLastY;
	LegoU32 m_portPadButtons; // last frame's pad buttons (bit per SDL gamepad button), triggers at bits 30/31
	LegoU32 m_portPadArrow;   // the arrow key the pad's stick / d-pad holds (0: none)
	LegoS32 m_portPadRepeatMs;
	LegoBool32 m_portPadCamera; // the right stick turned the camera (snap when it lets go)
	LegoBool32 m_portRightHeld; // the right button is down (one removal per press)
	LegoBool32 m_portShift;     // a Shift key is held (from the game's own key events)
	LegoBool32 m_portCtrl;      // a Ctrl key is held (from the game's own key events)
	enum {
		c_portQueuedUndo = 1,
		c_portQueuedRedo = 2
	};
	LegoS32 m_portQueued; // undo / redo asked for during an animation

	// [library:config] LegoRacers4K: the left column has BRICKS and PAINT tabs. BRICKS: the brick
	// set slider and a 5 x 6 grid of the set's shapes in the paint colour (dimmed when the shape
	// doesn't come in it). PAINT: colour swatches; clicking a brick on the car paints it (undoable).
	// The build window is bigger, right of centre (carbuildport.cpp).
	enum {
		c_portTabBricks = 0,
		c_portTabPaint = 1,
		c_portTabChassis = 2, // drawn first (left of BRICKS)
		c_portTabCount = 3,
		c_portCarAction = -2, // PortAction::m_paintIndex of a whole-car change (m_portUndoCars)
		c_portColors = 10,
		c_portMaxShapes = 200,
		c_portShapeChoices = 24,
		c_portHistoryMax = 128
	};
	struct PortAction {
		LegoS32 m_paintIndex; // -1: a placed brick; else the painted piece
		LegoS32 m_oldColor;
		LegoS32 m_newColor;
		LegoS32 m_removeIndex; // >= 0: a removed piece (m_removed), put back at that index
		CarBuildModel::PieceList::Entry m_removed;
	};
	void PortCreateColumn();
	void PortLayoutColumn();
	void PortRefreshGrid();
	void PortSelectCell(LegoS32 p_cell);
	void PortStepCell(LegoS32 p_delta);
	void PortStepColumn(LegoS32 p_dx, LegoS32 p_dy);
	LegoS32 PortPaintValue(LegoS32 p_index) const;
	void PortRemoveAt(LegoS32 p_x, LegoS32 p_y);
	LegoBool32 PortRemovePiece(LegoS32 p_index);
	void PortSetTab(LegoS32 p_tab);
	void PortSetPaintColor(LegoS32 p_color);
	void PortUpdateHover(LegoS32 p_x, LegoS32 p_y);
	LegoBool32 PortClickColumn(LegoS32 p_x, LegoS32 p_y);
	void PortPaintHovered();
	void PortSetPieceColor(LegoS32 p_index, LegoS32 p_color);
	void PortClearPaintPreview();
	void PortPushHistory(LegoS32 p_paintIndex, LegoS32 p_oldColor, LegoS32 p_newColor);
	void PortBuildShapes();
	LegoBool32 PortShapePick(LegoS32 p_shape, LegoS32 p_color, LegoS32* p_entry, LegoS32* p_pieceColor);
	LegoS32 PortSelectedShape();
	LegoBool32 PortSelectPiece(LegoS32 p_partType, LegoS32 p_pieceType, LegoS32 p_color);
	LegoBool32 PortUndoPiece();
	void PortDrawColumn();

	BrickGrid m_portGrid;
	Rect m_portGridRect;
	Rect m_portCellRects[BrickGrid::c_cells];
	Rect m_portTabRects[c_portTabCount];
	Rect m_portSwatchRects[c_portColors];
	Rect m_portPageRects[2];
	LegoFloat m_portScale;
	LegoS32 m_portTab;
	LegoS32 m_portPaintColor;
	LegoS32 m_portPage;
	LegoS32 m_portShapeCount;
	// One cell per piece type over every brick set (patterned pieces are their own types); each
	// lists the sets and colours it comes in.
	struct PortShape {
		LegoS32 m_type;
		LegoS32 m_count;
		LegoU8 m_entry[c_portShapeChoices];
		LegoU8 m_color[c_portShapeChoices];
	};
	PortShape m_portShapes[c_portMaxShapes];
	LegoS32 m_portShapesPieceCount; // placed pieces when the list was made (-1: make it again)
	LegoS32 m_portGridSignature;
	LegoS32 m_portPendingPaint; // a redone brick lands, then gets this colour (-1: none)
	LegoS32 m_portHoverCell;
	LegoS32 m_portHoverTab;
	LegoS32 m_portHoverSwatch;
	LegoS32 m_portHoverPage;
	LegoS32 m_portPreviewIndex; // the piece shown in the paint colour under the cursor (-1: none)
	LegoS32 m_portPreviewOld;   // its own colour
	PortAction m_portHistory[c_portHistoryMax];
	LegoS32 m_portHistoryCount;

	// [library:config] LegoRacers4K: HELP (top right, F1 / H / right stick click) dims the screen
	// and shows every control (carbuildport.cpp, c_helpSections: add a section or row there).
	void PortSetHelp(LegoBool32 p_open);
	LegoBool32 PortHelpKey(InputEventQueue::Event* p_event);
	void PortDrawHelp();
	LegoBool32 m_portHelpOpen;
	LegoBool32 m_portHelpHover;
	LegoBool32 m_portHelpMouseHeld; // the click that closed the sheet: its button is still down
	Rect m_portHelpRect;
	LegoFloat m_portOriginX; // game x of the 852 x 480 layout's left edge
	LegoFloat m_portOriginY;

	// [library:config] LegoRacers4K: this screen is the whole car (the chassis screen before it is
	// gone): it loads the racer's car, and the CHASSIS tab, QUICK BUILD, CLEAR CAR, the name box,
	// TEST DRIVE, NAME & FINISH and BACK (ESC) are here (carbuildhost.cpp).
	enum {
		c_portExitNone = 0,
		c_portExitBack,
		c_portExitFinish,
		c_portExitTestDrive,
		c_portSnapshotMax = 16,
		c_portNameMax = 14, // as the save record holds
		c_portBottomButtons = 3 // TEST DRIVE, NAME & FINISH, BACK (ESC)
	};
	struct PortSnapshot {
		LegoU8 m_car[0x202];
		GolName m_chassis;
	};
	void PortPrepareCar(MenuGameContext* p_context, MenuScreenCreateParams* p_createParams);
	LegoBool32 PortChassisUnlocked(LegoS32 p_set);
	LegoS32 PortCurrentSet();
	void PortTakeSnapshot(PortSnapshot* p_snapshot);
	void PortRestoreSnapshot(const PortSnapshot* p_snapshot);
	void PortPushCarAction(); // a whole-car change (chassis, quick build, clear) Ctrl+Z can undo
	LegoBool32 PortUndoCar();
	LegoBool32 PortRedoCar();
	void PortSetChassis(LegoS32 p_set, LegoBool32 p_undoable);
	void PortCarChanged();
	void PortQuickBuild();
	void PortClearCar();
	void PortLoadName();
	LegoBool32 PortStoreName();
	void PortApplyNameCheat();
	void PortSaveRacer();
	void PortExit(LegoS32 p_exit);
	void PortSetTyping(LegoBool32 p_typing);
	void PortDrawHost(GolFont* p_font);
	LegoBool32 PortClickHost(LegoS32 p_x, LegoS32 p_y);
	void PortUpdateHostHover(LegoS32 p_x, LegoS32 p_y);

	SaveRecordCursor m_portQuickCursor;
	PortSnapshot m_portUndoCars[c_portSnapshotMax];
	LegoS32 m_portUndoCarCount;
	PortSnapshot m_portRedoCars[c_portSnapshotMax];
	LegoS32 m_portRedoCarCount;
	LegoS32 m_portExit;
	LegoBool32 m_portSavePending;
	LegoChar m_portName[16];
	LegoS32 m_portNameLength;
	LegoBool32 m_portTyping;
	LegoS32 m_portNameFlashMs;
	LegoU32 m_portCaretMs;
	LegoS32 m_portNoticeMs; // "CTRL + Z BRINGS YOUR BRICKS BACK" after a chassis change
	Rect m_portNameRect;
	Rect m_portBottomRects[c_portBottomButtons];
	Rect m_portQuickRect;
	Rect m_portClearRect;
	LegoS32 m_portHoverBottom;  // -1 or a c_portBottomButtons index
	LegoS32 m_portHoverCarTool; // -1, 0 QUICK BUILD, 1 CLEAR CAR
	LegoS32 m_portHoverName;
	LegoS32 m_portChassisCursor; // the cell the keys and pads are on in the CHASSIS tab
	LegoS32 m_portHoverChassis;  // the CHASSIS tab's cell under the mouse (-1: none)
	// Esc / BACK with unsaved changes asks first (Master: only when there really are changes).
	LegoBool32 PortHasUnsavedChanges();
	LegoBool32 PortAskKey(InputEventQueue::Event* p_event);
	void PortDrawAsk(GolFont* p_font);
	LegoBool32 m_portAskOpen;
	LegoS32 m_portAskChoice; // 0 DISCARD CHANGES, 1 KEEP BUILDING
	LegoS32 m_portAskHover;
	Rect m_portAskRects[2];
	LegoU8 m_portStartCar[0x202];
	LegoChar m_portStartName[16];
	LegoBool32 PortTypingKey(InputEventQueue::Event* p_event);
	void PortPickChassisCell(LegoS32 p_cell);

	MenuHotspotButton m_movePad;  // 0x2b20
	MenuHotspotButton m_viewPad;  // 0x2d48
	MenuButton m_placeButton;     // 0x2f70
	MenuButton m_rotateButton;    // 0x318c
	MenuButton m_undoButton;      // 0x33a8
	MenuButton m_pieceViewRegion; // 0x35c4
	MenuButton m_carViewRegion;   // 0x37e0
	MenuButton m_doneButton;      // 0x39fc
	LegoU32 m_doubleClickMs;      // 0x3c18
	LegoU32 m_dragDelayMs;        // 0x3c1c
	GolStringTable m_helpStrings; // 0x3c20
};

#endif // CARBUILDSCREEN_H

#ifndef SINGLERACESELECTBASE_H
#define SINGLERACESELECTBASE_H

#include "golanimatedentity.h"
#include "golstringtable.h"
#include "menu/screens/menuscenescreen.h"
#include "menu/widgets/menucarousel.h"
#include "menu/widgets/menucarouselnavigator.h"
#include "menu/widgets/menuframe.h"
#include "menu/widgets/menuselector.h"
#include "menu/widgets/menutextbutton.h"
#include "menu/widgets/menutextlabel.h"
#include "race/data/circuitdefinitionlist.h"

class GolWorldEntity;

class GolModelBase;

// VTABLE: LEGORACERS 0x004b3f00
// SIZE 0x1908
class SingleRaceSelectBase : public MenuSceneScreen {
public:
	SingleRaceSelectBase();

	void CreateWidgets() override;                                                                   // vtable+0x4c
	~SingleRaceSelectBase() override;                                                                // vtable+0x68
	LegoBool32 Destroy() override;                                                                   // vtable+0x74
	LegoBool32 HandleKeyDown(MenuWidget*, InputEventQueue::Event*, undefined4, undefined4) override; // [library:input]
	LegoBool32 HandleKeyUp(MenuWidget*, InputEventQueue::Event*, undefined4, undefined4) override;   // [library:input]
	LegoBool32 Initialize(MenuGameContext*, MenuScreenCreateParams*) override;                       // vtable+0x8c
	LegoBool32 Draw(Rect*, Rect*) override;                                                          // [library:config]

	// SYNTHETIC: LEGORACERS 0x00488820
	// SingleRaceSelectBase::`scalar deleting destructor'

protected:
	void SetPreviewDriver(const LegoChar* p_name);
	void ApplyThemeColor(LegoS32 p_index);
	void CreateModeSelector();                                    // [library:config]
	void LayoutModeSelector(MenuWidget* p_title, LegoS32 p_mode); // [library:config]
	LegoBool32 HandleModeChanged(MenuWidget* p_source);           // [library:config]
	LegoBool32 NavigateModeSwitch();                              // [library:config]

	LegoChar m_driverName[8];                                 // 0x0658
	GolAnimatedEntity m_driverEntity;                         // 0x0660
	GolModelBase* m_driverModel;                              // 0x0754
	MenuFrame m_borderFrame;                                  // 0x0758
	MenuCarouselNavigator m_trackCarousel;                    // 0x0b54
	MenuSelector m_trackSelector;                             // 0x0be8
	MenuImage m_trackIcons[7];                                // 0x15dc
	MenuTriangle m_sceneOverlay;                              // 0x1860
	CircuitDefinitionList::CircuitDefinition* m_circuitEntry; // 0x1904

	// [library:config] LegoRacers4K: SINGLE PLAYER is one menu; arrows either side of the title
	// cycle Circuit Race -> Single Race -> Time Trial (menus 5, 6, 0x1d).
	MenuCarouselNavigator m_modeCarousel;
	MenuSelector m_modeSelector;
	MenuTextLabel m_modeLabels[3];
	LegoU16 m_modeSwitchMenuId = 0;
	LegoS32 m_modeCurrent = 0;
	LegoBool32 m_modeSelectorActive = FALSE;
	LegoBool32 m_modeVersus = FALSE;
	// The race screens' start button (an invisible area over the preview): Enter, gamepad A or a
	// click on the preview starts, whichever widget has the focus.
	MenuTextButton* m_previewStartButton = NULL;
	LegoU32 m_previewStartKey = 0;

	// [library:input] Keyboard/pad focus order: title (mode picker) -> preview -> players -> laps
	// (Multiplayer) -> back. Up/Down walk it; Left/Right act on the focused row.
	MenuWidget* m_modeTitle = NULL;
	MenuTextButton* m_focusBackButton = NULL;
	LegoU32 m_titleBaseColor = 0;
	LegoBool32 m_titleLit = FALSE;
	LegoBool32 m_previewLit = FALSE;
	LegoS32 m_themeIndex = 0;
	MenuSelector* m_previewArrows = NULL; // the big arrows beside the preview
	MenuTriangle m_previewEdges[4];       // white strips just outside the preview frame while it is lit
	void SelectInitialFocus();
	void UpdateFocusLook();
	void StepFocus(LegoS32 p_direction);
	MenuIcon* GetFocusedRow();

	// Multiplayer: players and laps pickers on the race screens.
	enum {
		c_versusTextCount = 8
	};
	MenuCarouselNavigator m_playersCarousel;
	MenuSelector m_playersSelector;
	MenuTextLabel m_playersLabels[3];
	MenuCarouselNavigator m_lapsCarousel;
	MenuSelector m_lapsSelector;
	MenuTextLabel m_lapsLabels[5];
	GolString m_versusStrings[c_versusTextCount];
	undefined2 m_versusBuffers[c_versusTextCount][12];

	// [library:config] LegoRacers4K click grid: every race (7 + 6) or circuit (4 + 3) on screen at
	// once, each a still picture of its preview with its name below. Hovering a cell lights it
	// (white border and name); a click, Enter or pad A picks it; the arrow keys and the stick move
	// the light around the grid. The pictures are captured once from the live preview scene (the
	// subclass renders cell by cell in PrepareGridCapture) and kept; PickGridCell starts the pick.

public:
	enum {
		c_gridMax = 16,
		c_gridNameLines = 2
	};

protected:

public:
	struct GridStillCache {
		LegoS32 m_ids[c_gridMax]; // MiniwinStill handles, kept between visits
		LegoS32 m_width;
		LegoS32 m_height;
		const LegoChar* m_name; // the pictures are kept on disk under this name (MiniwinStill_Load)
	};

protected:
	static LegoS32 ChampionStartMs(CutsceneDefinition::Frame* p_frame, GolWorldEntity* p_driver, LegoS32 p_staggerMs);
	void CreateGridWidgets();
	void BeginGrid(LegoS32 p_count, LegoBool32 p_circuits, LegoBool32 p_timeLines);
	void SetGridName(LegoS32 p_index, const LegoChar* p_name);
	void SetGridTimeLine(LegoS32 p_index, const LegoChar* p_text);
	void PlaceGrid();
	LegoS32 GridSpan(LegoS32 p_lastLines);
	LegoS32 GridTopLimit();
	LegoS32 GridBottomLimit();
	void PlaceTitleAndBack(MenuWidget* p_title);
	void LayoutBottomRow();
	LegoS32 GridCellAt(LegoS32 p_x, LegoS32 p_y);
	void MoveGridFocus(LegoS32 p_dx, LegoS32 p_dy);
	void UpdateGridLook();
	void StartGridCapture(GridStillCache* p_cache);
	void AdvanceGridCapture(LegoS32 p_from);
	void GridStillName(LegoS32 p_index, LegoChar* p_out, LegoS32 p_size);
	void UpdateGridCapture();
	void UpdateGridLive();
	virtual void PickGridCell(LegoS32 p_index) {}
	virtual void PrepareGridCapture(LegoS32 p_index) {}                   // render cell p_index's preview in its rect
	virtual void FinishGridCapture() {}                                   // hide the preview scenes again
	virtual void DrawGridCellOver(LegoS32 p_index, const Rect* p_rect) {} // over the picture or live scene
	LegoBool32 m_gridActive = FALSE;
	LegoBool32 m_gridCircuits = FALSE;
	LegoBool32 m_gridTimeLines = FALSE;
	LegoS32 m_gridCount = 0;
	LegoS32 m_gridFirstRow = 0; // cells in the top row
	LegoS32 m_gridGap = 0;
	Rect m_gridPreview[c_gridMax];
	LegoS32 m_gridSelected = 0; // the cell the keyboard light is on
	LegoS32 m_gridLit = -1;     // the cell drawn lit (-1: none)
	LegoS32 m_gridHover = -1;   // the cell under the cursor
	LegoS32 m_gridCellW = 0;
	LegoS32 m_gridCellH = 0;
	LegoS32 m_gridNameCap = 7;
	GridStillCache* m_gridCache = NULL;
	LegoS32 m_capIndex = -1; // the cell whose preview is being captured
	LegoS32 m_capWait = 0;
	LegoS32 m_capTries = 0;
	LegoBool32 m_capPending = FALSE;
	LegoBool32 m_capCursorHidden = FALSE;
	LegoS32 m_liveCell = -1; // the lit cell plays its preview live (the scene renders in its rect)
	LegoS32 m_liveDelay = 0; // frames the light has to rest on a cell before it goes live
	LegoS32 m_gridNameLineCount[c_gridMax];
	MenuTextLabel m_gridNames[c_gridMax][c_gridNameLines];
	MenuTextLabel m_gridTimes[c_gridMax];
	GolString m_gridNameStrings[c_gridMax][c_gridNameLines];
	undefined2 m_gridNameBuffers[c_gridMax][c_gridNameLines][48];
	GolString m_gridTimeStrings[c_gridMax];
	undefined2 m_gridTimeBuffers[c_gridMax][48];
	GolString m_gridProbeString;
	undefined2 m_gridProbeBuffer[64];
};

#endif // SINGLERACESELECTBASE_H

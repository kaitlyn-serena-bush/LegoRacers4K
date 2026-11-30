#ifndef GARAGESCREEN_H
#define GARAGESCREEN_H

#include "compat.h"
#include "decomp.h"
#include "menu/screens/racerpickscreenbase.h"
#include "menu/widgets/menuimage.h"
#include "menu/widgets/menutextbutton.h"

// VTABLE: LEGORACERS 0x004b33dc
// SIZE 0x6410
class GarageScreen : public RacerPickScreenBase {
public:
	GarageScreen();

	void OnIconUnfocused(MenuWidget*) override;                                // vtable+0x38
	void CreateWidgets() override;                                             // vtable+0x4c
	void Reset() override;                                                     // vtable+0x54
	~GarageScreen() override;                                                  // vtable+0x68
	LegoBool32 Update(undefined4) override;                                    // vtable+0x78
	void Navigate() override;                                                  // vtable+0x84
	LegoBool32 Initialize(MenuGameContext*, MenuScreenCreateParams*) override; // vtable+0x8c
	LegoBool32 HandleKeyDown(MenuWidget*, InputEventQueue::Event*, undefined4, undefined4) override; // [library:config]
	LegoBool32 Draw(Rect*, Rect*) override;                                                          // [library:config]
	LegoBool32 Destroy() override;                                                                   // [library:config]

	// SYNTHETIC: LEGORACERS 0x0047e3e0
	// GarageScreen::`scalar deleting destructor'

protected:
	void CreateMainButtons();
	void CreateEditButtons();
	void ShowMainButtons();
	void HideMainButtons();
	void ShowEditButtons();
	void HideEditButtons();
	void RefreshRecordAvailability(MenuGameContext* p_context);
	void DeleteSelectedRecord();
	void StartTestDrive();
	void ApplyPageChange();

	MenuImage m_photoImage;            // 0x3ff4
	MenuTextLabel m_infoLabel;         // 0x4050
	MenuTextButton m_newRacerButton;   // 0x40c8
	MenuTextButton m_editButton;       // 0x43b8
	MenuTextButton m_loadButton;       // 0x46a8
	MenuTextButton m_deleteButton;     // 0x4998
	MenuTextButton m_testDriveButton;  // 0x4c88
	MenuTextButton m_editCarButton;    // 0x4f78
	MenuTextButton m_editDriverButton; // 0x5268
	MenuTextButton m_licenseButton;    // 0x5558
	MenuTextButton m_backButton;       // 0x5848
	MenuTextButton m_confirmYesButton; // 0x5b38
	MenuTextButton m_confirmNoButton;  // 0x5e28
	MenuTextButton m_unk0x6118;        // 0x6118
	undefined4 m_page;                 // 0x6408
	undefined4 m_nextPage;             // 0x640c

	// [library:config] LegoRacers4K: every racer is a card in a click grid (NEW RACER first); the
	// picked racer's preview and its actions (BUILD DRIVER, BUILD CAR, TEST DRIVE, COPY, DELETE)
	// are on the right. The Edit Racer page is not used. Card pictures are stills of the preview,
	// kept on disk by the racer's look (see garagescreen.cpp).
	enum {
		c_portMaxRacers = 64,
		c_portCards = 9, // card 0 is NEW RACER
		c_portRacersPerPage = c_portCards - 1
	};
	void PortArrange();
	void PortShowPage();
	void PortBuildList();
	void PortSelectRacer(LegoS32 p_index);
	void PortCopyRacer();
	void PortUpdateCapture();
	void PortStillName(LegoS32 p_index, LegoChar* p_out, LegoS32 p_size);
	LegoS32 PortCardAt(LegoS32 p_x, LegoS32 p_y);
	SaveRecordList::Record* m_portRecords[c_portMaxRacers];
	LegoS32 m_portStills[c_portMaxRacers];
	LegoS32 m_portCount;
	LegoS32 m_portSelected;
	LegoS32 m_portPage;
	Rect m_portCards[c_portCards];
	Rect m_portPageRects[2];
	LegoS32 m_portHoverCard;
	LegoS32 m_portHoverPage;
	LegoS32 m_portCapIndex;
	LegoS32 m_portCapWait;
	LegoS32 m_portCapTries;
	LegoBool32 m_portCapPending;
	LegoU32 m_portLastClickMs;
	LegoS32 m_portLastClickCard;
	LegoFloat m_portScale;
	LegoBool32 m_portReady;
};

#endif // GARAGESCREEN_H

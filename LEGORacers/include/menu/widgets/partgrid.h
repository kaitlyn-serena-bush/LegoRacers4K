#ifndef PARTGRID_H
#define PARTGRID_H

// [library:config] LegoRacers4K: Build Driver's grid of one part type (hats, faces, bodies or
// legs), each cell a small 3D model of the part, like the car builder's BrickGrid. It is not part
// of the widget tree: the screen lays it out and draws it over its own cell backgrounds (see
// editdriverscreen.cpp).

#include "compat.h"
#include "decomp.h"
#include "menu/widgets/menuracercarousel.h"

class PartGrid : public MenuRacerCarousel {
public:
	PartGrid();
	~PartGrid() override;

	void SetSelection(undefined4 p_firstItem) override; // shows the page starting at that item
	void RefreshItemModel(LegoS32 p_slot) override;

	// p_createParams: a racer carousel binding with the cells as slot rects (widget-local) and the
	// widget's rect; p_screenRect is where it really draws.
	LegoBool32 CreateGrid(
		CreateParams* p_createParams,
		MenuStyleTable::CarouselStyle* p_style,
		const Rect* p_screenRect
	);
	void ShowPage(LegoS32 p_page);
	LegoS32 GetPage() const { return m_page; }
	LegoS32 GetCellCount() const { return m_slotCount; }
	LegoS32 GetValue(LegoS32 p_item) const { return m_itemValues[p_item]; }
	LegoS32 FindValue(LegoS32 p_value) const;
	void Draw();
	LegoBool32 IsCreated() const { return m_created; }

private:
	LegoS32 m_page;
	LegoBool32 m_created;
};

#endif // PARTGRID_H

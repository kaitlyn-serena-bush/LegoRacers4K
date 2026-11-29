#ifndef BRICKGRID_H
#define BRICKGRID_H

// [library:config] LegoRacers4K: the brick building screen's grid of brick shapes (5 x 7 cells),
// each cell a small 3D model of one piece. It is not part of the widget tree: the screen lays it
// out, feeds it pieces and draws it over its own cell backgrounds (see carbuildport.cpp).

#include "compat.h"
#include "decomp.h"
#include "menu/widgets/menumodelcarousel.h"
#include "model/legopiecelibrary.h"

class CarBuildModel;

class BrickGrid : public MenuModelCarousel {
public:
	enum {
		c_columns = 5,
		c_rows = 7,
		c_cells = c_columns * c_rows
	};

	BrickGrid();
	~BrickGrid() override;

	void SetSelection(undefined4) override {}
	void LayoutItem(undefined4, GolModelEntity*) override;
	void RefreshItemModel(LegoS32) override;
	undefined4 OnEvent(undefined4) override;

	// p_createParams: a model carousel binding with c_cells slot rects (widget-local) and the
	// widget's rect; p_screenRect is where it really draws (it may reach into the widescreen sides).
	LegoBool32 CreateGrid(
		CreateParams* p_createParams,
		MenuStyleTable::CarouselStyle* p_style,
		CarBuildModel* p_buildModel,
		LegoPieceLibrary* p_library,
		const Rect* p_screenRect
	);
	// Shows piece p_pieceType (-1: empty) in colour p_color in cell p_cell; dimmed draws it see-through.
	void SetCell(LegoS32 p_cell, LegoS32 p_pieceType, LegoS32 p_color, LegoBool32 p_dimmed);
	void SetSpinning(LegoS32 p_cell) { m_spinCell = p_cell; }
	void Draw();
	LegoBool32 IsCreated() const { return m_created; }

private:
	static LegoFloat PrintYaw(LegoPieceLibrary::PieceRecord* p_record);

	CarBuildModel* m_buildModel;
	LegoPieceLibrary* m_library;
	LegoS32 m_pieceType[c_cells];
	LegoS32 m_color[c_cells];
	LegoBool32 m_dimmed[c_cells];
	LegoFloat m_yaw[c_cells]; // turns a printed side towards the camera
	LegoS32 m_spinCell;
	LegoFloat m_spinAngle;
	LegoBool32 m_created;
};

#endif // BRICKGRID_H

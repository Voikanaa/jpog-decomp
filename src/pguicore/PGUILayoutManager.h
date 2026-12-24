#pragma once

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUILayoutManager.h"

namespace Toshi
{

// What layout managers that place widgets next to each other have in common (PGUICore.dll).
class PGUILayoutManager : public TGUILayoutManager
{
	PGUI_DECLARE_CLASS(TGUILayoutInfo, ms_layout_info)

public:
	PGUILayoutManager();
	~PGUILayoutManager() override;

	// Pixels between the widgets.
	int GetPadX() const;
	int GetPadY() const;
	void SetPadX(int x);
	void SetPadY(int y);
	void SetPad(int x, int y);
	// Whether all widgets get the size of the largest one.
	bool GetForceSameWidth() const;
	bool GetForceSameHeight() const;
	void SetForceSameWidth(bool same);
	void SetForceSameHeight(bool same);

	PGUI_DECLARE_PROPERTY(padx)
	PGUI_DECLARE_PROPERTY(pady)
	PGUI_DECLARE_PROPERTY(samewidth)
	PGUI_DECLARE_PROPERTY(sameheight)
	PGUI_DECLARE_PROPERTY(fillhorizontal)
	PGUI_DECLARE_PROPERTY(fillvertical)

protected:
	PGUILayoutManager(const PGUILayoutManager& other);

	std::int16_t m_iPadX = 0;
	std::int16_t m_iPadY = 0;
	bool m_bSameWidth = false;
	bool m_bSameHeight = false;
	// Whether widgets of a free size share the space that is left.
	bool m_bFillHorizontal = true;
	bool m_bFillVertical = true;
};

JPOG_ASSERT_SIZE(PGUILayoutManager, 0x14);

} // namespace Toshi

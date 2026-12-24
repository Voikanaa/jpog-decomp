#pragma once

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUILayoutManager.h"

// Places widgets on top of each other (PGUICore.dll).
class PGUIOverlayLayout : public Toshi::TGUILayoutManager
{
	PGUI_DECLARE_CLASS(TGUILayoutInfo, ms_layout_info)

public:
	PGUIOverlayLayout();
	~PGUIOverlayLayout() override;

	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	PGUIOverlayLayout* Clone() const override;
	void DoPack(Toshi::TGUIWidget* widget) const override;
	void DoLayout(Toshi::TGUIWidget* widget, int& width, int& height) const override;

	Alignment GetJustifyHoriz() const;
	Alignment GetJustifyVert() const;
	void SetJustifyHoriz(Alignment alignment);
	void SetJustifyVert(Alignment alignment);
	// Whether widgets of a free size get the size of the largest one.
	bool GetForceSameWidth() const;
	bool GetForceSameHeight() const;
	void SetForceSameWidth(bool same);
	void SetForceSameHeight(bool same);

	PGUI_DECLARE_PROPERTY(samewidth)
	PGUI_DECLARE_PROPERTY(sameheight)
	PGUI_DECLARE_PROPERTY(fillhorizontal)
	PGUI_DECLARE_PROPERTY(fillvertical)
	PGUI_DECLARE_PROPERTY(justifyhoriz)
	PGUI_DECLARE_PROPERTY(justifyvert)

protected:
	PGUIOverlayLayout(const PGUIOverlayLayout& other);

private:
	bool m_bSameWidth = false;
	bool m_bSameHeight = false;
	// Whether they get all the space there is.
	bool m_bFillHorizontal = false;
	bool m_bFillVertical = false;
	Alignment m_eJustifyHoriz = JUSTIFY_START;
	Alignment m_eJustifyVert = JUSTIFY_START;
};

JPOG_ASSERT_SIZE(PGUIOverlayLayout, 0x18);

#pragma once

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUILayoutManager.h"

namespace Toshi
{
class TGUIRectangle;
}

// Places widgets around an ellipse (PGUICore.dll).
class PGUIDiscLayout : public Toshi::TGUILayoutManager
{
	PGUI_DECLARE_CLASS(TGUILayoutInfo, ms_layout_info)

public:
	enum FlowDirection : int // the values' names are ours, after those in files
	{
		FLOW_CLOCKWISE,
		FLOW_ANTICLOCKWISE,
		FLOW_COUNT,
	};
	enum SlotAllocation : int // without an effect in the original
	{
		SLOTS_SEQUENTIAL,
		SLOTS_DISTRIBUTED,
		SLOTS_COUNT,
	};

	PGUIDiscLayout();
	~PGUIDiscLayout() override;

	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	PGUIDiscLayout* Clone() const override;
	void DoPack(Toshi::TGUIWidget* widget) const override;
	void DoLayout(Toshi::TGUIWidget* widget, int& width, int& height) const override;

	SlotAllocation GetSlotAllocation() const;
	FlowDirection GetFlowDirection() const;
	int GetSlotCount() const;
	float GetOffsetAngle() const;
	float GetRadiusX() const;
	float GetRadiusY() const;
	bool GetForceSameWidth() const;
	bool GetForceSameHeight() const;
	void SetSlotAllocation(SlotAllocation allocation);
	void SetFlowDirection(FlowDirection direction);
	void SetSlotCount(int count);     // 0 for as many as there are widgets
	void SetOffsetAngle(float angle); // of the first widget, in radians; files have degrees
	void SetRadiusX(float radius);
	void SetRadiusY(float radius);
	// Whether widgets of a free size get the size of the largest one.
	void SetForceSameWidth(bool same);
	void SetForceSameHeight(bool same);

	PGUI_DECLARE_PROPERTY(samewidth)
	PGUI_DECLARE_PROPERTY(sameheight)
	PGUI_DECLARE_PROPERTY(fullwidth)
	PGUI_DECLARE_PROPERTY(fullheight)
	PGUI_DECLARE_PROPERTY(radiusx)
	PGUI_DECLARE_PROPERTY(radiusy)
	PGUI_DECLARE_PROPERTY(offsetangle)
	PGUI_DECLARE_PROPERTY(slotcount)
	PGUI_DECLARE_PROPERTY(flowdirection)
	PGUI_DECLARE_PROPERTY(slotallocation)

protected:
	PGUIDiscLayout(const PGUIDiscLayout& other);
	// The space the widgets need, from the center, and the largest one's size.
	void CalculateLayoutSizes(Toshi::TGUIWidget* widget, Toshi::TGUIRectangle& box, int& maxWidth, int& maxHeight,
	                          int& count) const;

private:
	bool m_bSameWidth = false;
	bool m_bSameHeight = false;
	// Whether slots without a widget need space too.
	bool m_bFullWidth = false;
	bool m_bFullHeight = false;
	float m_fRadiusX = 100.0f;
	float m_fRadiusY = 100.0f;
	float m_fOffsetAngle = 0.0f;
	int m_iSlotCount = 0;
	FlowDirection m_eFlow = FLOW_CLOCKWISE;
	SlotAllocation m_eSlotAllocation = SLOTS_SEQUENTIAL;
};

JPOG_ASSERT_SIZE(PGUIDiscLayout, 0x28);

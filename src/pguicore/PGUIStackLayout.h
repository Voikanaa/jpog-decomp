#pragma once

#include "pguicore/PGUILayoutManager.h"

// Places widgets in a row or a column (PGUICore.dll).
class PGUIStackLayout : public Toshi::PGUILayoutManager
{
	PGUI_DECLARE_CLASS(TGUILayoutInfo, ms_layout_info)

public:
	enum FlowDirection : int // the values' names are ours
	{
		FLOW_HORIZONTAL,
		FLOW_VERTICAL,
		FLOW_COUNT,
	};

	PGUIStackLayout();
	~PGUIStackLayout() override;

	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	PGUIStackLayout* Clone() const override;
	void DoPack(Toshi::TGUIWidget* widget) const override;
	void DoLayout(Toshi::TGUIWidget* widget, int& width, int& height) const override;

protected:
	// Adds up the sizes of the children. With `sameSize` the fixed size is that of all children at the largest one's
	// size, else it leaves out those of a free size, which are in the free one.
	virtual void CalculateLayoutSizes(Toshi::TGUIWidget* widget, bool sameSize, int& maxWidth, int& maxHeight,
	                                  int& fixedWidth, int& fixedHeight, int& freeWidth, int& freeHeight,
	                                  int& freeCount, int& count, int& invalidCount) const;

public:
	FlowDirection GetFlowDirection() const;
	Alignment GetJustifyHoriz() const;
	Alignment GetJustifyVert() const;
	void SetFlowDirection(FlowDirection direction);
	void SetJustifyHoriz(Alignment alignment);
	void SetJustifyVert(Alignment alignment);

	PGUI_DECLARE_PROPERTY(justifyhoriz)
	PGUI_DECLARE_PROPERTY(justifyvert)
	PGUI_DECLARE_PROPERTY(flow)

protected:
	PGUIStackLayout(const PGUIStackLayout& other);

private:
	FlowDirection m_eFlow = FLOW_HORIZONTAL;
	Alignment m_eJustifyHoriz = JUSTIFY_START;
	Alignment m_eJustifyVert = JUSTIFY_START;
};

JPOG_ASSERT_SIZE(PGUIStackLayout, 0x20);

#pragma once

#include "game/AHudElement.h"
#include "game/AUnitProxy.h"
#include "game/AUnitSelection.h"
#include "game/DeclareClass.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TViewport.h"

namespace Toshi
{
class TGUIDisplayContext;
class TGUIFont;
class TGUITextureSection;
} // namespace Toshi

// The brackets around the selected unit in the small games (SimJP.exe).
class AUnitSelectionHudElement : public AHudElement
{
	JPOG_DECLARE_GAME_CLASS()

public:
	class SelectedItem // the names of the members are ours
	{
	public:
		enum Type : int
		{
			TYPE_NONE,
			TYPE_BOX
		};

		SelectedItem() = default;
		SelectedItem(const SelectedItem& other) { *this = other; }
		SelectedItem& operator=(const SelectedItem& other)
		{
			m_eType = other.m_eType;
			m_pUnit = other.m_pUnit;
			m_oColour = other.m_oColour;
			m_sText = other.m_sText.GetString(0);
			return *this;
		}

		Type m_eType = TYPE_NONE;
		Toshi::TManagedPtr<AUnitProxy> m_pUnit;
		Toshi::TGUIColour m_oColour;
		Toshi::TCString m_sText;
	};
	using SelectionListener =
	    Toshi::TListener<AUnitSelectionHudElement, AUnitSelection, AUnitSelection::UnitSelectionEvent>;

	AUnitSelectionHudElement();
	// Unused. Quirk `selection-copy`: the copy has the links of the other one in the lists.
	AUnitSelectionHudElement(const AUnitSelectionHudElement& other);
	~AUnitSelectionHudElement() override;

	bool Init() override;
	int GetWidth() const override; // it has no place of its own
	int GetHeight() const override;
	void GetPosition(int& x, int& y) const override;
	void GetBBox(Toshi::TGUIRectangle& rectangle) const override;
	void SetPosition(int x, int y) override;
	void SetSize(int width, int height) override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void ResetSelection();
	// The text is in the corner of the box.
	SelectedItem* AddBoxSelectionUnit(const Toshi::TManagedPtr<AUnitProxy>& unit, const Toshi::TGUIColour& colour,
	                                  const Toshi::TCString& text);
	void DrawSelectionBoxItem(const SelectedItem& item, Toshi::TGUIDisplayContext& context);

	// For OnUnitSelection, which shows the unit that the player selects.
	SelectionListener& GetUnitSelectionListener();
	static bool TSTDCALL OnUnitSelection(AUnitSelectionHudElement* element, AUnitSelection* selection,
	                                     AUnitSelection::UnitSelectionEvent* event);

protected:
	void OnChangeVisibility(bool isShown) override;
	virtual bool OnWorldRender(Toshi::TViewport* viewport, Toshi::TViewport::RenderEvent* event); // does nothing
	virtual bool OnGuiPaint(Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event);

private:
	static bool TSTDCALL OnGuiPaintHandler(AUnitSelectionHudElement* element, Toshi::TGUIScreen* screen,
	                                       Toshi::TGUIScreenPaintEvent* event);
	static bool TSTDCALL OnWorldRender(AUnitSelectionHudElement* element, Toshi::TViewport* viewport,
	                                   Toshi::TViewport::RenderEvent* event);

	static const Toshi::TCString m_scoEmpty;

	Toshi::TArray<SelectedItem> m_oItems{10, 0};
	Toshi::TGUITextureSection* m_pTopLeft = nullptr;
	Toshi::TGUITextureSection* m_pTopRight = nullptr;
	Toshi::TGUITextureSection* m_pBottomLeft = nullptr;
	Toshi::TGUITextureSection* m_pBottomRight = nullptr;
	Toshi::TGUIFont* m_pFont = nullptr;
	SelectionListener m_oSelectionListener;
	Toshi::TListener<AUnitSelectionHudElement, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oPaintListener;
	// Never connected: the renderer's viewport isn't there yet, and OnWorldRender does nothing.
	Toshi::TListener<AUnitSelectionHudElement, Toshi::TViewport, Toshi::TViewport::RenderEvent> m_oRenderListener;
};

JPOG_ASSERT_SIZE(AUnitSelectionHudElement, 0x74);

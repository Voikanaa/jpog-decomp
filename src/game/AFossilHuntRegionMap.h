#pragma once

#include "game/DeclareWidget.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/containers/TNodeList.h"

class AFossilHuntDialog;
class AFossilHuntRegion;

// A map with places for fossil hunts, one of which can be selected (SimJP.exe): the world's or a hunting ground's.
class AFossilHuntRegionMap : public Toshi::TGUIWidget
{
	JPOG_DECLARE_GAME_WIDGET()

public:
	AFossilHuntRegionMap();
	~AFossilHuntRegionMap() override;

	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	AFossilHuntRegionMap* Clone() const override;

	bool AcceptsFocus() const override;
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRelease(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnPointerMove(int x, int y) override; // selects the nearest place
	bool OnPointerEnter() override;
	bool OnPointerExit() override;
	void Pack() override;
	void Layout(short width, short height) override;

	virtual void SetSelectedRegion(AFossilHuntRegion* region); // null for none
	virtual void OnUpdate(float deltaTime);
	virtual int GetXOffset() const; // where the map is in the dialog
	virtual int GetYOffset() const;

	void SetRegionList(Toshi::TNodeList<AFossilHuntRegion>& regions); // selects the first one
	AFossilHuntRegion* GetSelectedRegion() const { return m_pSelectedRegion; }
	void SetFixedSelectedRegion(bool isFixed); // the pointer doesn't change it
	void SetOwnerDialog(AFossilHuntDialog* dialog) { m_pOwnerDialog = dialog; }

protected:
	AFossilHuntRegionMap(const AFossilHuntRegionMap& other); // without the places
	void MoveRecticle(const Toshi::TVector2& direction);     // to the next place there

	Toshi::TGUIWidget* m_pReticle = nullptr; // marks the selected place
	Toshi::TNodeList<AFossilHuntRegion>* m_pRegions = nullptr;
	AFossilHuntRegion* m_pSelectedRegion = nullptr;
	bool m_bIsSelectionFixed = false;
	AFossilHuntDialog* m_pOwnerDialog = nullptr;
};

namespace jpog
{

// Makes what marks the selected place of a map.
Toshi::TGUIWidget* CreateMapReticle();
// Draws a picture with its middle at a point.
void DrawCentred(Toshi::TGUIDisplayContext& context, const Toshi::TGUITextureSection& picture, int x, int y);

} // namespace jpog

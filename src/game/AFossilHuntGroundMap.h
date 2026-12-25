#pragma once

#include "game/AFossilHuntRegionMap.h"

class AFossilHuntGround;

// The dig sites of a hunting ground and the teams there (SimJP.exe).
class AFossilHuntGroundMap : public AFossilHuntRegionMap
{
	JPOG_DECLARE_GAME_WIDGET()

public:
	AFossilHuntGroundMap();
	~AFossilHuntGroundMap() override;

	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	AFossilHuntGroundMap* Clone() const override;
	bool OnPaint(Toshi::TGUIDisplayContext* context) override;

	void SetSelectedRegion(AFossilHuntRegion* region) override;
	int GetXOffset() const override;
	int GetYOffset() const override;

	void SetHuntGround(AFossilHuntGround* ground) { m_pHuntGround = ground; }

	// At the selected dig site; both always give true.
	bool OnAddTeam();
	bool OnRemoveTeam();

protected:
	struct PositionOffset
	{
		int m_iX;
		int m_iY;
	};

	AFossilHuntGroundMap(const AFossilHuntGroundMap& other);
	void UpdateWidgetActions();

	// Where the tents are: by the most teams that the site can have, then for the first team, the second...
	static const PositionOffset sm_caTentOffsets[5][5];

private:
	AFossilHuntGround* m_pHuntGround = nullptr;
	Toshi::TGUITextureSection* m_pSite = nullptr;
	Toshi::TGUITextureSection* m_pSelectedSite = nullptr;
	Toshi::TGUITextureSection* m_pMissingTeam = nullptr;
	Toshi::TGUITextureSection* m_pTeam = nullptr;
	Toshi::TGUIWidgetAction* m_pAddAction = nullptr;
	Toshi::TGUIWidgetAction* m_pRemoveAction = nullptr;
};

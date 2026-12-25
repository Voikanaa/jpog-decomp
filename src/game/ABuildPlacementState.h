#pragma once

#include "common/layout.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCString.h"

namespace Toshi
{
class TTerrainDecal;
class TVector2;
} // namespace Toshi

class AUnit;
class AUnitBuilding;

// The player chooses a place for a building (SimJP.exe); then for the building that is linked to it, if there is one.
// Pictures on the ground show which cells are free. Cells are the terrain's UI cells of 8x8.
class ABuildPlacementState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit ABuildPlacementState(const char* unitType);
	~ABuildPlacementState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;

protected:
	// What a point outside the building is for; our names.
	enum PointType : int
	{
		POINT_ARROW,          // and three more, turned to the right
		POINT_ARROW_BLOCKING, // likewise from 4 on; the place must be free
		POINT_ROAD = 8,
		POINT_SAFARI
	};
	struct PlacementPoint // our name
	{
		int iX; // in cells, from the middle
		int iY;
		int iType;
	};
	struct PlacementInfo
	{
		PlacementInfo();
		PlacementInfo(const PlacementInfo&) = delete;
		PlacementInfo& operator=(const PlacementInfo&) = delete;
		~PlacementInfo();

		Toshi::TCString m_sUnitType;
		int m_iFootPrintX = 0; // in cells
		int m_iFootPrintY = 0;
		int m_iCost = 0;
		int m_iNumPoints = 0;
		PlacementPoint* m_pPoints = nullptr;
		// The cells below it.
		int m_iLeft = 0;
		int m_iTop = 0;
		int m_iRight = 0;
		int m_iBottom = 0;
		signed char m_iWidth = 0; // of the building as it is turned now
		signed char m_iDepth = 0;
		signed char m_iRotation = 0;      // in quarters
		signed char m_iLastRotation = -2; // when the place was checked
		float m_fLastX = 0.0f;
		float m_fLastZ = 0.0f;
		int m_iNumDecals = 0;
		Toshi::TTerrainDecal** m_apDecals = nullptr; // always null
		unsigned int m_uiBlockFlags = 0;             // of the cells, then of the points
		float m_fMaxLinkDistanceSq = 0.0f;           // to the linked building; 0 for any
		int m_iRoadAttachment = 0;                   // stands on a road
		Toshi::TLString m_oScreenName;
		bool m_bCanRotate = false;
	};
	static const unsigned int BLOCKFLAGS_ALL_BLOCKED;

	// Builds it; null if there is nothing yet. `isDone` tells whether that was the last one.
	virtual AUnitBuilding* PlaceThing(bool& isDone);
	virtual bool DeterminePosition(const Toshi::TVector3& position); // false if it can't be there
	virtual void CalculateBlockFlags();
	virtual bool LoadTraits(); // false if the type isn't a building
	virtual bool CanRotateThing();
	virtual void RotateThing(int quarters);
	virtual bool DoRemoveState(); // whether the player can't place another one

	AUnitBuilding* PlaceBuilding();
	void PrePlaceBuilding(Toshi::TVector3& position); // pays and levels the ground
	void PostPlaceBuilding(AUnit* unit, const Toshi::TVector3& position);
	void CreateDecalArray();
	void GetRotatedRoadPoint(signed char point, Toshi::TVector2& position, PlacementInfo* info);
	void GetRotatedUV(int rotation, Toshi::TVector2* const uvs); // of four corners
	void RenderUIMeshes();
	void RenderUIMesh(const PlacementInfo& info, bool isLinked);
	void MakeCursor(); // does nothing

	PlacementInfo* m_pInfo; // of the building that the player places now
	Toshi::TLString m_oMessage;
	Toshi::TLString m_oDefaultMessage;
	PlacementInfo m_oInfo;
	PlacementInfo m_oLinkedInfo;

private:
	struct // what was shown last; our names
	{
		bool bIsValid = false;
		int iLeft;
		int iTop;
		int iRight;
		int iBottom;
		signed char iWidth;
		signed char iDepth;
		unsigned int uiBlockFlags;
	} m_oShown;

protected:
	float m_fMessageTime = 0.0f; // without a message, after something was built
	float m_fUpdateTime = 0.0f;
	float m_fUpdatePeriod = 0.7f;         // checks the place again even if it is the same
	const Toshi::TClass* m_pBalloonClass; // balloons are in nobody's way
};

JPOG_ASSERT_SIZE(ABuildPlacementState, 0x140);

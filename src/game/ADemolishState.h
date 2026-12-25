#pragma once

#include "common/layout.h"
#include "game/AMessagePopupState.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/strings/TCStringPool.h"

class ARoadPoint;
class AUnitBuilding;
class AWallUnitNode;

// The player removes what they point at (SimJP.exe), and gets a part of its price back. What would be removed is red.
class ADemolishState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum : unsigned int // what can be removed; our names
	{
		DEMOLISH_BUILDINGS = 1,
		DEMOLISH_TREES = 2,
		DEMOLISH_FENCES = 4,
		DEMOLISH_ROADS = 8,
		DAMAGE_BUILDINGS = 0x10 // instead of removing them; to test the game
	};

	ADemolishState(unsigned int types, bool raisesCamera);
	~ADemolishState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	// The player's answers.
	static bool TSTDCALL OnDemolishBuilding(ADemolishState* state, AMessagePopupState* popup,
	                                        AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnDemolishWallAddon(ADemolishState* state, AMessagePopupState* popup,
	                                         AMessagePopupState::ResponseEvent* event);

private:
	void DemolishBuildingRefund(AUnitBuilding* building); // half the price, less if it is damaged
	void DemolishWallRefund(AWallUnitNode* wall);
	void InitializeSelection();
	void DeinitializeSelection();
	void DestroySelection(bool isRepeated); // as the player keeps the key down
	void GetSelectedWallRegion();           // the three sections between two posts
	void DestroySelectedWallRegion();
	AUnitBuilding* GetSelectedWallAddon(); // the building in them, or null
	bool HasValidSelectedWall();
	bool HasSelectedWallAddon();

	static Toshi::TListener<ADemolishState, AMessagePopupState, AMessagePopupState::ResponseEvent> sm_oPopupListener;

	unsigned int m_uiTypes;
	AWallUnitNode* m_apWalls[4] = {};
	ARoadPoint* m_pRoadPoint = nullptr;
	// The selected cell of 8x8, which can be next to the one that the player points at.
	int m_iX = 0;
	int m_iZ = 0;
	int m_iTargetX = 0;
	int m_iTargetZ = 0;
	int m_iFieldSizeX;
	int m_iFieldSizeZ;
	unsigned int m_uiContent = 0; // of the cell, such as ASimJPTerrain::s_uiRoad
	bool m_bCanRepeat = true;
	int m_iWallBlockSize;
	int m_iNumWalls;
	AUnitBuilding* m_pBuilding; // that the player is asked about
	Toshi::TPCString m_aWallTypes[3];
	Toshi::TPCString m_sWallTraits;
	Toshi::TPCString m_sBuildCost;
	Toshi::TPCString m_sTraits;
};

JPOG_ASSERT_SIZE(ADemolishState, 0xBC);

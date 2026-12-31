#pragma once

#include "common/layout.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/math/TVector2.h"

namespace Toshi
{
class TTerrainDecal;
}

// The player plants trees and removes them (SimJP.exe), in one, four or nine cells of 8x8 at once.
class AFloraPlacementState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AFloraPlacementState(bool isPaleo = false);
	~AFloraPlacementState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	// Whether the player has planted any since the last reset.
	static void TSTDCALL ResetPlacedFlag();
	static bool TSTDCALL TreesPlaced();

	static void TSTDCALL PlayTreePlacementSound(const Toshi::TVector3& position);
	static void TSTDCALL PlayTreeRemovalSound(const Toshi::TVector3& position); // the same

private:
	enum TREETYPE : int // our names
	{
		TREETYPE_PALEO,
		TREETYPE_MODERN
	};

	bool PlaceFlora(AGUICommands::eSimJPCommandEnum command); // or removes it; false outside the park
	void RefreshSteerManager(unsigned int x, unsigned int z);
	bool PayForTree(int cost);
	void UpdateCursor();
	void PlaceTrees(unsigned int x, unsigned int z, TREETYPE type);
	void UpdateContextButtons();

	static bool sm_TreesPlaced;
	friend class AMission;
	static bool sm_bPaleo;

	Toshi::TVector2 m_vPosition;
	Toshi::TTerrainDecal* m_apDecals[9] = {}; // never used, nor are the next two
	int m_aiDecalsX[9];
	int m_aiDecalsZ[9];
	int m_iSize = 3;                // 1 for one cell, 2 for the four at one corner, 3 for all nine
	Toshi::TLString m_oPlaceModern; // the same text
	Toshi::TLString m_oPlacePaleo;
};

JPOG_ASSERT_SIZE(AFloraPlacementState, 0xE0);

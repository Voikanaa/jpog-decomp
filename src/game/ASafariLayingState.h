#pragma once

#include "game/ASafariPath.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"

#include <memory>

class APositionArrow;
class ASafariNetwork;
class AWallUnitNode;

namespace Toshi
{
class TTerrainDecal;
}

namespace jpog
{

// What a piece of a safari's way costs.
struct SafariCost : Toshi::TNodeList<SafariCost>::TNode
{
	float m_fGates = 0.0f;
	float m_fRoad = 0.0f;
};
struct SafariPathPreview; // parts of ASafariLayingState

} // namespace jpog

// The player lays the way of a safari (SimJP.exe), piece by piece from the garage until it is back there. An arrow
// shows where that is.
class ASafariLayingState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	// The way leaves `start` in the direction (as in ASafariPath) and arrives at `end` in the opposite one. The garage
	// has the same place for both; a finished way would be taken away otherwise (OnRemoval).
	ASafariLayingState(ASafariNetwork* network, Toshi::TVector2& start, Toshi::TVector2& end, unsigned int& direction);
	~ASafariLayingState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override; // takes the way away if it doesn't reach the entry
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override;

	float ComputePathLength(); // with the piece that the player is choosing

private:
	friend struct jpog::SafariPathPreview;

	class ADecalNode : public Toshi::TNodeList<ADecalNode>::TNode
	{
	public:
		Toshi::TTerrainDecal* m_pDecal = nullptr;
	};

	enum Flags : unsigned char // our names
	{
		FLAG_HAS_PATH = 1,
		FLAG_2 = 2, // set at first and with each piece, but never used
		FLAG_TARGET_MOVED = 4,
		FLAG_PATH_CHANGED = 8, // never used
		FLAG_SHOW_GATE = 0x10, // never set
		FLAG_UNDONE = 0x40,
		FLAG_TOO_LONG = 0x80
	};

	ASafariLayingState();

	void Init();
	bool IsFlag(unsigned char flag);
	void SetFlag(unsigned char flag);
	void RemoveFlag(unsigned char flag);

	// For one frame.
	void AddDecal(Toshi::TVector2& position, const Toshi::TVector3& colour);
	// Those of the terrain, of which the original doesn't make any.
	void AllocateDecals();
	void DestroyDecals();
	void MoveDecalsToEmptyList();

	// The original doesn't use these five: gates are placed as any others.
	AWallUnitNode* GetWall(unsigned int x, unsigned int z);
	AWallUnitNode* WallToGate(AWallUnitNode* wall);
	bool IsPositionObstructed(Toshi::TVector2& position);
	AWallUnitNode* GateExists(const Toshi::TVector2& position); // or null
	void PlaceGate(const Toshi::TVector2& position);

	void AllocateCostStack(); // ten more
	void CostListPush();
	void CostListPop();

	void SnapToGarageEntry(Toshi::TVector2& position);
	void UpdateGarageEntryHelper(float deltaTime);
	void RenderGarageEntryHelper();

	static const float m_fGateAnimationTime;

	ASafariNetwork* m_pNetwork = nullptr;
	unsigned char m_uiFlags = 0;
	unsigned int m_uiDirection = 0; // at m_vStart
	unsigned int m_uiEndDirection = 0;
	Toshi::TVector2 m_vTarget{0.0f, 0.0f};
	Toshi::TVector2 m_vLastTarget{0.0f, 0.0f};
	Toshi::TVector2 m_vStart{0.0f, 0.0f}; // of the next piece
	Toshi::TVector2 m_vEntry{0.0f, 0.0f};
	Toshi::TVector2 m_vFirstStart{0.0f, 0.0f};
	unsigned int m_uiFirstDirection = 0;
	ASafariPath m_oPath; // to the target
	float m_fGateCost = 0.0f;
	float m_fRoadCost = 0.0f; // the player doesn't have to pay it
	Toshi::TVector2 m_vGate{0.0f, 0.0f};
	Toshi::TNodeList<ADecalNode> m_oDecals;
	Toshi::TNodeList<ADecalNode> m_oFreeDecals;
	Toshi::TNodeList<jpog::SafariCost> m_oCosts;
	jpog::SafariCost* m_pTopCost = nullptr;
	jpog::SafariCost* m_pCost = nullptr; // of the piece that the player is choosing; the same
	bool m_bIsArrowValid = true;         // which lights it has
	std::unique_ptr<APositionArrow> m_pArrow;
};

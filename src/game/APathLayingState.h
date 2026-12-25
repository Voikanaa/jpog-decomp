#pragma once

#include "common/layout.h"
#include "game/ABlockPath.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"

namespace Toshi
{
class TTerrainDecal;
}

class ARoadPoint;

namespace jpog
{

// A picture of the way; our name.
struct PathDecal : Toshi::TNodeList<PathDecal>::TNode
{
	PathDecal();

	short m_iX; // -1 while it isn't used
	short m_iZ;
	int m_iDirection = -1;
	Toshi::TTerrainDecal* m_pDecal = nullptr;
};

} // namespace jpog

// The player builds roads (SimJP.exe): chooses the start, then the end, which is the start of the next road. The way
// between them is shown.
class APathLayingState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit APathLayingState(ARoadPoint* start = nullptr);
	~APathLayingState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override;

private:
	enum PATHDIR : int; // where the road goes on; our names are in the .cpp file

	void DestroyAllPathDecals();
	void AddDecal(float x, float z, PATHDIR direction, const Toshi::TVector3& colour, bool);
	void DrawCosts(int amount);
	void ResetAddPos();

	Toshi::TVector2 m_vEnd; // where the player points at
	Toshi::TVector2 m_vStart;
	Toshi::TVector2 m_vUnused;
	ABlockPath m_oPath;
	short m_iCost = 0;
	unsigned short m_uiFlags = 0;
	// The original made the pictures itself once: nothing is ever added to the first list.
	Toshi::TNodeList<jpog::PathDecal> m_oDecals;
	Toshi::TNodeList<jpog::PathDecal> m_oFreeDecals;
	jpog::PathDecal* m_pAddPosition = nullptr;
	bool m_bIsFirstRoad = false; // so there is nothing to delete
};

JPOG_ASSERT_SIZE(APathLayingState, 0xE4);

#pragma once

#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/math/TVector2.h"

class AAreaTrigger;
class ATriggerManager;

namespace Toshi
{
class TTerrainDecal;
} // namespace Toshi

// For the developers: shows the areas of the park's triggers and makes new ones with four clicks (SimJP.exe). Nothing
// in the game starts it. The names of the members are ours.
class ATriggerPlaceState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ATriggerPlaceState();
	~ATriggerPlaceState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override;

private:
	enum PlaceState : int
	{
		STATE_VIEW,
		STATE_PLACE
	};
	static constexpr int CORNERS = 4;
	static constexpr int POINTS = CORNERS + 1; // and where the player should go

	void RenderViewedTrigger();
	void RenderPlacingTrigger();
	AAreaTrigger* GetNextTrigger(); // null without any
	AAreaTrigger* GetPrevTrigger();
	bool ProcessCommand_Viewing(AGUICommands::eSimJPCommandEnum command);
	bool ProcessCommand_Placing(AGUICommands::eSimJPCommandEnum command);
	void SetState_View();
	void SetState_Place();
	void PlaceDecal(const Toshi::TVector3& position, const int& point);
	void SetHUDMessage(PlaceState state, int trigger);
	void DestroyDecal(const int& point);

	bool m_bSnaps = true; // to the terrain's grid
	PlaceState m_ePlaceState = STATE_VIEW;
	ATriggerManager* m_pTriggers = nullptr;
	int m_iNumPoints = 0;
	AAreaTrigger* m_pNewTrigger = nullptr;
	int m_iNewTrigger = -1;
	Toshi::TVector2 m_avPoints[POINTS];
	Toshi::TVector2 m_vCursor = Toshi::TVector2::VEC_ZERO;
	Toshi::TTerrainDecal* m_apDecals[POINTS] = {};
	int m_iUnused; // the original leaves it undefined
	AAreaTrigger* m_pViewedTrigger = nullptr;
	int m_iViewedTrigger = -1;
	bool m_bHasChanged = true;
};

JPOG_ASSERT_SIZE(ATriggerPlaceState, 0xCC);

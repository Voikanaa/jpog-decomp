#pragma once

#include "game/ARenderer.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

class AUnit;
class AUnitStaff;

// The player places the waypoints of a balloon ride (SimJP.exe). One more follows the mouse, before each picture
// (ARenderer's PreRenderEvent).
class ABalloonWaypointState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ABalloonWaypointState(AUnit& building, Toshi::TNodeList<Toshi::TNodeWrapper<AUnit>>& waypoints);
	~ABalloonWaypointState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override; // deletes the old ones
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

private:
	void MoveWaypointInput(float right, float forward); // -1 to 1; the original doesn't use it
	void SetCurrWaypointPos(const Toshi::TVector3& position);
	bool OnPreRenderEvent(ARenderer* renderer, ARenderer::PreRenderEvent* event);
	static bool TSTDCALL OnPreRenderEventHandler(ABalloonWaypointState* state, ARenderer* renderer,
	                                             ARenderer::PreRenderEvent* event);
	float CalcWaypointListDist(); // from the building to the last one
	float CalcTotalDist();        // over the current one and back to the building
	bool TooCloseToExistingWaypoint();
	bool BalloonRideTooFar();
	bool IsValidWaypointPos();
	void DeleteLastWaypoint();
	void AddCurrentWaypoint();
	AUnitStaff* CreateWaypointUnit() const;
	void UpdateContextButtons();
	void SetWaypointValid(AUnit* waypoint, bool isValid); // which lights it has
	void SetAllWaypointsVisible(bool isVisible);          // of all buildings

	static const Toshi::TCString m_scoWaypointUnitName;
	static const float m_scfMinDistBetweenWaypoints;
	static const float m_scfHeightInc;
	static const float m_scfMaxHeight; // above the ground
	static const float m_scfMinHeight;
	static const float m_scfSkyHeight;
	static const float m_scfSeaHeight;
	static const float m_scfMaxSpeed;

	Toshi::TListener<ABalloonWaypointState, ARenderer, ARenderer::PreRenderEvent> m_oPreRenderListener;
	AUnit& m_rBuilding;
	Toshi::TNodeList<Toshi::TNodeWrapper<AUnit>>& m_rWaypoints; // the component's
	AUnit* m_pCurrent = nullptr;                                // null while the state isn't on the stack
	Toshi::TVector3 m_vPosition{0.0f, 0.0f, 0.0f};              // of the current one; the original leaves it unset
	float m_fHeight;                                            // above the ground
	float m_fListDistance = 0.0f;
	int m_iMaxWaypoints;
	float m_fMaxDistance;
};

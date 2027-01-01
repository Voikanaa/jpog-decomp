#pragma once

#include "game/AParkEventSystem.h"
#include "game/AScrollingState.h"
#include "game/AUnitProxy.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

// The state in which the player is most of the time (SimJP.exe): looks around the park and selects units.
class ADefaultState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADefaultState();
	~ADefaultState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	void FlushUnitProxy() override;

	// Whether it shows the HUD and follows the selected unit when it comes back.
	static bool TSTDCALL GetChangeCameraOnActivate() { return sm_bChangeCameraOnActivate; }
	static void TSTDCALL ChangeCameraOnActivate(bool isChanged) { sm_bChangeCameraOnActivate = isChanged; }

private:
	using EventListener = Toshi::TListener<ADefaultState, AParkEventSystem, AParkEvent>;

	// Shows which units are selected and below the pointer.
	void UpdateSelectedUnit();
	static bool TSTDCALL OnParkEvent(ADefaultState* state, AParkEventSystem* system, AParkEvent* event);

	static bool sm_bChangeCameraOnActivate;

	float m_fUpdateInterval = 0.1f; // of the unit below the pointer
	float m_fUpdateTime = 0.0f;     // until the next one
	EventListener m_oEventAdded;
	EventListener m_oEventRemoved;
	const Toshi::TClass* m_pWorldCamera; // both are set by OnInsertion
	const Toshi::TClass* m_pFollowCamera;
	bool m_bHUDVisible = true;      // when the state comes back
	bool m_bHUDVisibleAfter = true; // for the state that comes over this one
	Toshi::TManagedPtr<AUnitProxy> m_pTargeted;
	Toshi::TManagedPtr<AUnitProxy> m_pSelected;
};

JPOG_ASSERT_SIZE(ADefaultState, 0xA4);

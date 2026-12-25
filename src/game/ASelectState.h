#pragma once

#include "game/AFollowState.h"
#include "game/AUnitOrders.h"

// A unit is selected (SimJP.exe): the camera follows it, and the buttons and a menu give it orders.
class ASelectState : public AFollowState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit ASelectState(Toshi::TManagedPtr<AUnitProxy> unit);
	~ASelectState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

protected:
	void UpdateSelection() override;

	// The first order of this type that the unit takes now goes on the button; none if the unit is null.
	void SetContextButtonOrder(AGUIGameHUD::ContextButton button, AUnit* unit, AUnitOrder::Type type);
	void ClearContextButtonOrders();
	const AUnitOrder* GetContextButtonOrder(AGUIGameHUD::ContextButton button) const; // or null

private:
	void ClearContextButtonOrder(AGUIGameHUD::ContextButton button);
	void TargetNextNearestUnit(); // does nothing
	bool ExecuteContextButtonOrder(AGUIGameHUD::ContextButton button);

	static const float sm_cfUpdateTime; // seconds between updates of the buttons

	float m_fUpdateTime = 0.0f;
	const AUnitOrder* m_apOrders[AGUIGameHUD::CONTEXT_BUTTON_COUNT] = {};
	bool m_bHUDVisible = true; // what it is after the state
};

JPOG_ASSERT_SIZE(ASelectState, 0x84);

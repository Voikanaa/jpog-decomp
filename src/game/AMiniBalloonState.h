#pragma once

#include "game/AMiniGameState.h"

// The player takes photos from a balloon (SimJP.exe).
class AMiniBalloonState : public AMiniGameState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AMiniBalloonState(Toshi::TManagedPtr<AUnitProxy> owner);
	explicit AMiniBalloonState(AUnit* owner);
	~AMiniBalloonState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

private:
	void SetState_TakePhoto() override;
	void ClearState_TakePhoto() override;

	void ReturnToSelectedState(); // the balloon is selected again; can delete this state

	static float sm_fDefaultFOVScale;
	static float sm_fHorizontalViewBooundry; // sic; 0 for no limit
	static float sm_fUpperViewBooundry;
	static float sm_fLowerViewBooundry;
	static const Toshi::TCString scm_sCameraAttachPoint;
};

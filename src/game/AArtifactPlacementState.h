#pragma once

#include "common/layout.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/math/TVector2.h"

namespace Toshi
{
class TTerrainDecal;
}

// The player chooses a place where a helicopter puts something for the dinosaurs (SimJP.exe).
class AArtifactPlacementState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum Artifact : int // our names
	{
		ARTIFACT_HERBIVORE_LURE,
		ARTIFACT_CARNIVORE_LURE,
		ARTIFACT_CHEW_TOY, // these two do nothing
		ARTIFACT_FUN_BALL
	};

	explicit AArtifactPlacementState(int artifact);
	~AArtifactPlacementState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override;

	static bool TSTDCALL IsPositionValid(const Toshi::TVector2& position); // whether nothing stands there

protected:
	virtual void SetPositionDecal(const Toshi::TVector2& position, Toshi::TVector3& colour);
	virtual void RemovePositionDecal();
	virtual void ProcessDeployCommand();
	virtual void DeployArtifact_HerbivoreLure(const Toshi::TVector2& position);
	virtual void DeployArtifact_CarnivoreLure(const Toshi::TVector2& position);
	virtual void DeployArtifact_DinoChewToy(const Toshi::TVector2& position);
	virtual void DeployArtifact_DinoFunBall(const Toshi::TVector2& position);

private:
	int m_iArtifact;
	Toshi::TTerrainDecal* m_pDecal = nullptr;
	Toshi::TVector2 m_vPosition;
	bool m_bIsValid : 1;
	bool m_bHasMoved : 1; // since the last frame
};

JPOG_ASSERT_SIZE(AArtifactPlacementState, 0x74);

#pragma once

#include "common/layout.h"
#include "game/ALocator.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "game/FeatureLock.h"
#include "toshi/kernel/math/TVector3.h"

class AAnimatableObject;
class ARopeParticles;
class AUnitDinosaur;

// The player moves a sleeping or dead dinosaur to another place (SimJP.exe): a helicopter that can't be seen, only
// heard, lowers a cage on a rope, lifts the dinosaur, carries it to where the player points and puts it down there.
class ADinoMoveState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit ADinoMoveState(AUnitDinosaur* dinosaur);
	~ADinoMoveState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

protected:
	void OffsetPosition(Toshi::TVector3& position, const Toshi::TVector3& bone); // does nothing
	void SetHelicopterSoundPos(const Toshi::TVector3& position);
	void SetHelicopterSoundVol(float volume);

private:
	enum Phase : int // our names
	{
		PHASE_LOWERING, // the empty cage, whose door then closes
		PHASE_LIFTING,
		PHASE_CARRYING,
		PHASE_LEAVING, // the door opens and the cage goes up
		PHASE_PUTTING_DOWN
	};

	bool IsPositionValid(const Toshi::TVector3& position);

	// Our names. Heights are positions: up is negative.
	bool IsDone() const { return m_ePhase == PHASE_LEAVING || m_ePhase == PHASE_PUTTING_DOWN; }
	void PlayDoorAnimation(const char* name, bool isNotified);
	void MoveCage(const Toshi::TVector3& dinosaurBone);
	Toshi::TVector3 GetCageBase();
	// Where the dinosaur is when it hangs on the cage's hook.
	Toshi::TVector3 GetHangingPosition(const Toshi::TVector3& dinosaurBone);
	void CheckIfAwake();
	void LowerCage(float deltaTime, const Toshi::TVector3& dinosaurBone);
	// These set where the dinosaur is.
	void LiftOrPutDown(float deltaTime, const Toshi::TVector3& dinosaurBone, Toshi::TVector3& position);
	void Carry(float deltaTime, const Toshi::TVector3& dinosaurBone, Toshi::TVector3& position);
	bool Leave(float deltaTime, const Toshi::TVector3& dinosaurBone); // false if the cage has gone
	void StartCarrying(const Toshi::TVector3& target);

	AUnitDinosaur* m_pDinosaur;
	Toshi::TVector3 m_vOriginalPosition;
	bool m_bIsValid = true; // the place that the player points at
	AAnimatableObject* m_pCage;
	ARopeParticles* m_pRope = nullptr;
	Toshi::TVector3 m_vCagePosition;
	ALocator m_oHook; // of the cage; one for each species
	ALocator m_oRopeEnd;
	ALocator m_oCageBase;
	ALocator m_oDinosaurBone; // which is at the hook
	bool m_bIsDoorMoving = false;
	bool m_bIsAwake; // nothing uses it
	bool m_bHasHook = false;
	int m_iSoundChannel = -1;
	Phase m_ePhase;
	bool m_bWasLoadAllowed = true;
	bool m_bWasSaveAllowed = true;
	jpog::FeatureLock m_oFeatureLock;
};

JPOG_ASSERT_SIZE(ADinoMoveState, 0x120);

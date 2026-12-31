#pragma once

#include "common/abi.h"
#include "game/ARootState.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{
class TCString;
class TVector3;
} // namespace Toshi

class AParam;
class AParams;
class AUnit;

// A game with the dinosaurs, such as shooting them from a helicopter (SimJP.exe). Not written yet: only what finished
// code uses.
class AMiniGameState : public ARootState
{
public:
	class MiniGameEvent
	{
	public:
		enum Type : int // our names
		{
			MINI_GAME_ENDED = 1
		};

		Type m_eType;
	};

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual AParam SetMiniGameParam(const Toshi::TCString& name, const AParams& arguments, AParams& variables);

	Toshi::TEmitter<AMiniGameState, MiniGameEvent>& GetMiniGameEvent();
	AUnit* GetOwner() const; // the car or the helicopter
	bool IsShooting();
	bool IsTakingPhoto();
	void EnableFadeIn();
	void SetGenericDestinationTarget(const Toshi::TManagedPtr<AUnitProxy>& target); // on the radar

	// The sphere in which something hits a unit.
	static void TSTDCALL GetUnitCollisionCentre(AUnit* unit, Toshi::TVector3& centre);
	static float TSTDCALL GetUnitCollisionRadius(AUnit* unit); // -1 without one
};

namespace jpog
{

// A new AMiniRgrAttackState, AMiniSafariState or AMiniBalloonState, by AMiniGameController::EnumeratedMiniGameType.
// Only the safari has the cheat of shooting.
AMiniGameState* CreateMiniGameState(AUnit* unit, int type, bool canShoot);

} // namespace jpog

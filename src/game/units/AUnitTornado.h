#pragma once

#include "game/AActiveUnit.h"
#include "game/AAnimParticleLibrary.h"
#include "game/AUnitProxy.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

class ASplashParticles;
class ATornadoParticles;

namespace jpog
{
struct TornadoSteps; // in AUnitTornado.cpp
}

// A tornado (Units.dll). It goes to a building, then wanders through the park until the weather ends it. It breaks
// fences, roads and trees, hurts buildings and vehicles, and picks up people and dinosaurs, which it throws away.
class AUnitTornado : public AActiveUnit
{
public:
	AUnitTornado();
	~AUnitTornado() override;

	JPOG_DECLARE_GAME_CLASS()

public:
	int GetNumTraits() const override;
	// Ends it, whatever the damage is: it lets everything go.
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override;

protected:
	bool OnCreate() override;
	void OnDestroy() override;
	void Imp_UpdateControl(float time) override;
	bool Imp_UpdateMovement(float time) override;
	void Imp_UpdateAesthetics(float time) override;

private:
	static constexpr int LAYER_COUNT = 4;
	static constexpr int UNITS_PER_LAYER = 4;
	static constexpr int NODE_COUNT = 40;

	// A unit that flies. Our names.
	class AUnitNode : public Toshi::TNodeList<AUnitNode>::TNode
	{
	public:
		void Reset();
		AVisibleUnit* GetUnit() const; // null if it is gone or about to go
		void UpdateInLayer(const Toshi::TVector3& centre, float time);
		// False when it lies still on the ground, or is gone.
		bool UpdateFling(float time);
		void PlayLanding(AVisibleUnit& unit); // for visitors, once

		float m_fTime = 0.0f;
		float m_fEndTime = 0.0f;  // when it is thrown away
		float m_fProgress = 0.0f; // to the path around the tornado; 1 is there
		float m_fStartHeight = 0.0f;
		Toshi::TVector3 m_vDirection{1.0f, 0.0f, 0.0f}; // from the tornado
		Toshi::TVector3 m_vVelocity{0.0f, 0.0f, 0.0f};
		Toshi::TVector3 m_vAcceleration{0.0f, 0.0f, 0.0f};
		Toshi::TVector3 m_vAngles{0.0f, 0.0f, 0.0f};
		Toshi::TManagedPtr<AUnitProxy> m_pUnit;
		float m_fDistance = 0.0f;
		float m_fStartDistance = 0.0f;
		bool m_bHasMovedUp = true;
		bool m_bHasLanded = false;
		float m_fRadius = 10.0f;
		float m_fHeight = 10.0f;
		float m_fTurnSpeed = 1.0f;
		float m_fSpinX = 1.0f;
		float m_fSpinZ = 1.0f;
	};
	using NodeList = Toshi::TNodeList<AUnitNode>;

	friend struct jpog::TornadoSteps;

	void CheckForUnitsInRange();
	void PickUpUnit(AVisibleUnit* unit);
	void MoveUnitsInLayerUp(unsigned int layer); // the one that is there longest; from the last one it is thrown away
	void InitUnitForFling(AUnitNode& node, bool isPushedOut);

	NodeList m_aoLayers[LAYER_COUNT];
	NodeList m_oFreeNodes;
	NodeList m_oFlungNodes;
	Toshi::TVector3 m_vDirection;
	Toshi::TVector3 m_vOldDirection; // while it turns
	Toshi::TVector3 m_vNewDirection;
	float m_fTurnTime = 3.0f;
	float m_fTurnProgress = 5.0f;
	float m_fDirectionTime = 0.0f; // since it chose one
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
	bool m_bWanders = false; // it has been at the target, or there is none
	ATornadoParticles* m_pParticles = nullptr;
	ASplashParticles* m_pSplash = nullptr;
	AAnimParticleLibrary::AAnimParticleSetting* m_pSplashSetting;
	float m_fWaterTime = 0.0f;
	bool m_bEnding = false;
};

JPOG_ASSERT_SIZE(AUnitTornado, 0x2BC);

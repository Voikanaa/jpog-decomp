#pragma once

#include "game/ADynamics.h"
#include "game/AVisibleUnit.h"

class ASplashParticles;

// Something that the player throws onto the ground, where it rolls until it lies still (SimJP.exe): a lure, whose gas
// attracts dinosaurs. The types of lures are in Units.dll.
class AUnitArtifact : public AVisibleUnit
{
public:
	AUnitArtifact();
	~AUnitArtifact() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnCreate() override;
	Toshi::TClass& GetSteerClass() const override;
	void InitialiseUnit(const Toshi::TVector3& position, const Toshi::TVector3& facing) override;
	bool IsSerialiseable() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

	virtual void SetVelocity(const Toshi::TVector3& velocity);
	virtual bool IsAtRest();
	virtual void EmitLureGas();

	void RefreshObject();       // after a change of the terrain's height
	void CheckForNearbyDinos(); // tells those that like the gas, every seven seconds

protected:
	void Imp_UpdateAesthetics(float time) override;

	ADynamics m_oDynamics;
	float m_fTimeUntilCheck = 0.0f; // our names
	ASplashParticles* m_pGas = nullptr;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_ASSERT_SIZE(AUnitArtifact, 0xF0);

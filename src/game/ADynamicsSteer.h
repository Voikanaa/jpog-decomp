#pragma once

#include "common/layout.h"
#include "game/ADynamics.h"
#include "game/ASteer.h"

// Steers a unit that was thrown away and tumbles over the ground (SimJP.exe).
class ADynamicsSteer : public ASteer
{
public:
	ADynamicsSteer();
	~ADynamicsSteer() override;

	Toshi::TClass& GetClass() const override;

	void SetPosition(Toshi::TVector3& position) override;
	void GetPosition(Toshi::TVector3& position) override;
	Toshi::TVector3 GetPosition() override;
	void GetFacingDir(Toshi::TVector3& direction) override; // always x: the orientation has the real one
	Toshi::TVector3 GetFacingDir() override;
	float GetSpeed() override; // these three always give 0
	float GetSpeedRatio() override;
	float GetAngularVelocity() override;
	bool HasQuaternionOrientation() override;
	void GetOrientation(Toshi::TQuaternion& orientation) override;
	void SetVelocity(const Toshi::TVector3& velocity) override; // starts the tumbling, unless it is very slow
	void SetFacingDir(Toshi::TVector3& direction) override;     // does nothing
	void SetPositionOffset(const Toshi::TVector3& offset) override;

	bool IsAtRest();
	void SetFriction(float friction);
	void SetBounceFactor(float factor);
	void SetYawSpeedRatio(float ratio);
	void SetRollSpeedRatio(float ratio);
	void SetYawSpeedBase(float speed);
	void SetRollSpeedBase(float speed);

	static Toshi::TClass m_sClass;

protected:
	bool Imp_Update(float time) override;
	bool Imp_Create(ASteer& other, int lod) override;
	bool Imp_Create(const ASteerTraits& traits, const Toshi::TVector3& position, int lod) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetRandomRatios();

	ADynamics m_oDynamics;
	bool m_bSwitchesAtRest;    // to the unit's own steering; nothing sets it
	Toshi::TVector3 m_vOffset; // of the point it turns around
};

JPOG_ASSERT_SIZE(ADynamicsSteer, 0x94);

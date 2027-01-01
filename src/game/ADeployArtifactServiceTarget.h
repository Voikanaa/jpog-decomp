#pragma once

#include "game/AServiceTarget.h"

// A place where a helicopter puts something down, such as a flare (SimJP.exe).
class ADeployArtifactServiceTarget : public AServiceTarget
{
public:
	ADeployArtifactServiceTarget();
	ADeployArtifactServiceTarget(const Toshi::TVector3& position, int artifactType);
	ADeployArtifactServiceTarget(const ADeployArtifactServiceTarget&) = delete;
	ADeployArtifactServiceTarget& operator=(const ADeployArtifactServiceTarget&) = delete;
	~ADeployArtifactServiceTarget() override;

	Toshi::TClass& GetClass() const override;
	bool Serialise(ASaveData& data) override; // Quirk `save-artifact-type`: without the artifact's type
	bool Deserialise(ASaveData& data) override;
	bool IsMatch(AUnit* unit) const override;
	bool IsMatch(AServiceTarget& other) const override;
	bool IsValid() const override;
	JPOG_CONST_RESULT Toshi::TVector3 GetTargetPos() const override;
	bool IsUnitTarget() const override;

	int GetArtifactType();
	Toshi::TVector3& GetTargetPos();

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TVector3 m_vTargetPos;
	int m_iArtifactType = 0;
};
JPOG_ASSERT_SIZE(ADeployArtifactServiceTarget, 0x38);

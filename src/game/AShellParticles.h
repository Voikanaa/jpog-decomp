#pragma once

#include "game/AParticles.h"

// An empty cartridge that flies out of a gun (SimJP.exe).
class AShellParticles : public AParticles
{
public:
	AShellParticles();
	~AShellParticles() override;

	void Initialize() override;
	bool Update(float deltaTime) override; // until it reaches the ground
	MESH GetMeshType() override;

	void SetEjectionForce(const float& force);
	void SetForceDir(const Toshi::TVector3& direction); // before Initialize
	void SetModel(MESH mesh);

protected:
	void Render() override;

	static float m_fWeight;

private:
	Toshi::TVector3 m_vForceDirection;
	Toshi::TVector3 m_vVelocity; // for each update, whatever its time
	Toshi::TVector3 m_vShellPosition;
	Toshi::TVector3 m_vSpinAxis;
	MESH m_eMesh;
	float m_fAngle;
	float m_fEjectionForce;
};

JPOG_ASSERT_SIZE(AShellParticles, 0x58);

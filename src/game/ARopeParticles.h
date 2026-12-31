#pragma once

#include "game/AParticles.h"
#include "toshi/kernel/containers/TArray.h"

// A rope between points (SimJP.exe).
class ARopeParticles : public AParticles
{
public:
	ARopeParticles();
	ARopeParticles(const ARopeParticles& other);
	~ARopeParticles() override;
	ARopeParticles& operator=(const ARopeParticles& other);

	void Initialize() override;
	void Deinitialize() override;
	unsigned int GetVertsPerNumParticles(unsigned int count) override;
	unsigned int GetMinNumParticles() override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override;

	void SetRopeWidth(float width);
	void ResetPoints();
	void AddPoint(const Toshi::TVector3& point);

protected:
	int NumSections();

private:
	// The original's also has arrays for the places, speeds and lives of particles, which a rope doesn't use.
	Toshi::TArray<Toshi::TVector3> m_aPoints;
	float m_fWidth = 0.0f; // the original leaves it undefined
};

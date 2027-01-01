#pragma once

#include "game/AFlyingModelParticles.h"

// Fish that swim around a place under water (SimJP.exe; only the name is exported).
class AFishParticles : public AFlyingModelParticles
{
public:
	AFishParticles();

	void Initialize() override;
	void SetNumParticles(unsigned int count) override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;

private:
	void PlaceFish(unsigned int first, unsigned int end);
};

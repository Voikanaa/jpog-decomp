#pragma once

#include "game/ALensFlareParticles.h"

// The lights of the lamps and fence posts in the park, up to 256 (SimJP.exe; only the name is exported). They stay
// where they are, and their models are known by a type.
class ALensFlareGroupParticles : public ALensFlareParticles
{
public:
	static constexpr int NUM_TYPES = 11;

	ALensFlareGroupParticles();

	static int FindType(const char* model); // NUM_TYPES if the model has no lights
	static void LoadLights();               // of the models of all types; the original does it with the first effect
	static void SetLight(int type, const Toshi::TVector3& position); // a type with a single white light, for tests

	void Initialize() override;
	bool Update(float deltaTime) override;
	void Render() override;

	signed char Add(int type, const Toshi::TVector3& position, float angle); // gives their number, or -1
	void Remove(int type, signed char number);
	int GetNumLights() const { return m_iNumLights; }

private:
	static std::vector<Light> s_aModelLights[NUM_TYPES];

	std::vector<unsigned char> m_aNumbers; // of the lamp each light belongs to
	int m_iNumLights;
	int m_iFirstFree; // or less
};

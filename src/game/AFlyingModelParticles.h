#pragma once

#include "game/ASwarmParticles.h"

// Birds that fly away and get faster, until the camera doesn't see them any more, or that circle around a place
// (SimJP.exe; only the name is exported). Each has a model of its own.
class AFlyingModelParticles : public ASwarmParticles
{
public:
	AFlyingModelParticles();
	~AFlyingModelParticles() override;

	void Initialize() override;
	void Deinitialize() override;
	unsigned int GetVertsPerNumParticles(unsigned int count) override;
	MESH GetMeshType() override;
	unsigned int GetMinNumParticles() override;
	void SetNumVisibleParticles(unsigned int count) override; // also takes or returns models
	float GetFadeFactor() override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override {} // the models are in the scene

	void SetMesh(MESH mesh) { m_eMesh = mesh; } // only birds fly
	void SetFlock(bool isFlock) { m_bIsFlock = isFlock; }
	void SetDirection(const Toshi::TVector3& direction) { m_vDirection = direction; }
	void SetIsCircling(bool isCircling) { m_bIsCircling = isCircling; }
	void SetFarDistance(float distance) { m_fFadeFactor = 1.0f / (distance * distance); } // see GetFadeFactor

protected:
	using Model = AParticleSystem::AAnimatableObjectNode;

	void TakeModels(); // for those that are visible, as many as there are
	void FreeModels();
	// Moves the model of a particle, if it has one. Returns the one of the next particle.
	Model* MoveModel(Model* model, float deltaTime, const Particle& particle, const Toshi::TVector3& direction);

	MESH m_eMesh;
	Toshi::TNodeList<Model> m_oModels;

private:
	void Circle(float deltaTime);
	bool FlyAway(float deltaTime); // false when they can't be seen any more
	void PlaceFlock();             // in two rows that form an arrow

	bool m_bIsFlock;
	bool m_bIsCircling = false; // stays on
	bool m_bIsSeen;
	float m_fFadeFactor = 0.0f;
	float m_fAcceleration; // for each update
};

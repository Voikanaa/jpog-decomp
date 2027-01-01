#pragma once

#include "game/ASwarmParticles.h"

// Birds that fly away and get faster, until the camera doesn't see them any more (SimJP.exe; only the name is
// exported). Each has a model of its own.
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
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override {} // the models are in the scene

	void SetMesh(MESH mesh) { m_eMesh = mesh; } // only birds fly
	void SetFlock(bool isFlock) { m_bIsFlock = isFlock; }
	void SetDirection(const Toshi::TVector3& direction) { m_vDirection = direction; }

protected:
	using Model = AParticleSystem::AAnimatableObjectNode;

	void TakeModels(); // for those that are visible, as many as there are
	void FreeModels();
	// Moves the model of a particle, if it has one. Returns the one of the next particle.
	Model* MoveModel(Model* model, float deltaTime, const Particle& particle, const Toshi::TVector3& direction);

	MESH m_eMesh;
	Toshi::TNodeList<Model> m_oModels;

private:
	void PlaceFlock(); // in two rows that form an arrow

	bool m_bIsFlock;
	bool m_bIsSeen;
	float m_fAcceleration; // for each update
};

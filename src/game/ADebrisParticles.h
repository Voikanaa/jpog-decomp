#pragma once

#include "game/AParticles.h"
#include "toshi/kernel/math/TQuaternion.h"

#include <vector>

// The pieces of a broken wall, which fall, bounce, roll and fade (SimJP.exe; only the name is exported). Each is one of
// the models of the AParticleSystem. Where they start comes from the bones of a model of the whole wall.
class ADebrisParticles : public AParticles
{
public:
	static constexpr int NUM_TYPES = 3; // of walls: small, medium and large

	static void LoadPieces(); // of all types; the original does it with the first effect

	void Initialize() override;
	void Deinitialize() override;
	MESH GetMeshType() override;
	void SetNumParticles(unsigned int count) override;
	bool Update(float deltaTime) override;
	void Render() override;

	void SetType(AParticleSystem::DEBRIS type);
	void SetVelocity(const Toshi::TVector3& velocity) { m_vVelocity = velocity; }
	void SetDirection(const Toshi::TVector3& direction) { m_vDirection = direction; } // of the wall
	// Pieces are slower the farther away they start from here; 0 is a radius of 1.
	void SetBlast(const Toshi::TVector3& centre, float radius);

private:
	struct WallPiece // of a type
	{
		Toshi::TVector3 vPosition;
		Toshi::TVector3 vUp; // one of its axes, which points up or down
		Toshi::TQuaternion qRotation;
		MESH eMesh = AParticleSystem::MESH_NONE;
	};
	struct Piece
	{
		Toshi::TVector3 vPosition;
		Toshi::TVector3 vVelocity;
		Toshi::TQuaternion qRotation;
	};

	static std::vector<WallPiece> LoadPieces(const char* model);

	void HitGround(Piece& piece, float ground, float deltaTime) const;
	static void RollDown(Piece& piece);
	void MakeDust() const;

	static std::vector<WallPiece> s_aWallPieces[NUM_TYPES];

	std::vector<Piece> m_aPieces;
	Toshi::TVector3 m_vVelocity = Toshi::TVector3::VEC_POSZ;
	Toshi::TVector3 m_vDirection = Toshi::TVector3::VEC_POSX;
	int m_eType = 2;
	Toshi::TVector3 m_vAxisOfZ = Toshi::TVector3::VEC_NEGX; // pieces roll around it when they move along z
	Toshi::TVector3 m_vAxisOfX = Toshi::TVector3::VEC_POSZ;
	float m_fFriction = 0.7f;
	Toshi::TVector3 m_vBlastCentre;
	float m_fBlastFactor = 1.0f; // one over the square of the radius
	float m_fTime = 0.0f;
	float m_fAlpha = 1.0f;
	bool m_bHasBlast = false;
	bool m_bHasDust = false; // was made already
};

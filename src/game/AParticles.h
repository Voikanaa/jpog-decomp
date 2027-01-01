#pragma once

#include "common/layout.h"
#include "game/AParticleSystem.h"
#include "toshi/kernel/math/TVector3.h"

#include <functional>

class AUnit;

// An effect of the AParticleSystem (SimJP.exe): many small pictures, or models that move by themselves. The original
// only exports ARopeParticles and AShellParticles, from which some of the names are.
class AParticles
{
public:
	using MESH = AParticleSystem::MESH;
	using MATERIAL = AParticleSystem::MATERIAL;

	AParticles() = default;
	AParticles(const AParticles&) = default;
	AParticles& operator=(const AParticles&) = default;
	virtual ~AParticles() = default;

	virtual void Initialize() = 0; // when it starts
	virtual void Deinitialize();   // when it ends and goes back to the others that wait
	virtual unsigned int GetVertsPerNumParticles(unsigned int count);
	virtual MESH GetMeshType();
	virtual AUnit* GetOwner(); // our name; see AParticleSystem::StopOwnedParticles
	virtual unsigned int GetMaxNumParticles();
	virtual unsigned int GetMinNumParticles(); // of those that are drawn when it is far away
	virtual void SetNumVisibleParticles(unsigned int count);
	virtual void SetNumParticles(unsigned int count);
	virtual float GetFadeFactor(); // one over the square of the distance at which it can't be seen any more
	virtual void SetSize(float start, float end);
	virtual bool IsVisible();
	virtual void SetMaterial(MATERIAL material);
	virtual bool IsBeforeScene();             // drawn before the park, such as clouds
	virtual bool Update(float deltaTime) = 0; // false when it has ended
	virtual void Render() = 0;

	int GetNumParticles() const { return m_uiNumParticles; }
	int GetNumVisibleParticles() const { return m_uiNumVisible; }
	MATERIAL GetMaterial() const { return m_eMaterial; }
	const Toshi::TVector3& GetPosition() const { return m_vPosition; }
	void SetPosition(const Toshi::TVector3& position) { m_vPosition = position; }

	static unsigned int GetColour(float red, float green, float blue, float alpha); // 1 is full

protected:
	using Vertex = AParticleSystem::Vertex;

	// How many pictures are in the texture. An effect shows them one after the other during the life of a particle.
	enum Frames : int // our names
	{
		FRAMES_1,
		FRAMES_3, // above each other, from the bottom
		FRAMES_4,
		FRAMES_16,
		FRAMES_49 // the first 11
	};

	// Draws pictures of four corners each, as many as there is room for.
	void DrawPictures(int count, const std::function<void(int index, Vertex* corners)>& fill);
	// The same with strips of triangles that have this many corners.
	void DrawShapes(int count, int vertices, const std::function<void(int index, Vertex* corners)>& fill);
	// Sets the corners of a picture: the left ones first, each from the top.
	static void SetTexture(Vertex* corners, Frames frames, int frame);
	static void TurnTextureOver(Vertex* corners); // top to bottom
	static void SetCorners(Vertex* corners, const Toshi::TVector3& position, float size);
	static void SetColour(Vertex* corners, unsigned int colour);

	// Whether a ball around a place can be in the camera's view.
	static bool IsBallVisible(const Toshi::TVector3& position, float radius);

	unsigned short m_uiNumParticles = 0;
	unsigned short m_uiNumVisible = 0;
	Toshi::TVector3 m_vPosition;
	int m_iFrames = 0;                                     // see AArrayParticles
	MATERIAL m_eMaterial = AParticleSystem::MATERIAL_NONE; // models have none
};

JPOG_ASSERT_SIZE(AParticles, 0x1C);

#pragma once

#include "toshi/kernel/math/TVector3.h"

#include <memory>
#include <vector>

namespace Toshi
{
class TSysMaterial;
class TSysMesh;
class TTextureResource;
} // namespace Toshi

class ACamera;
class AWeatherManager;

namespace jpog
{

// The rain around the camera: up to 90 groups of ten drops, which are drawn as long pictures (SimJP.exe, which doesn't
// export it). The wind carries them.
class RainEffect
{
public:
	RainEffect();
	RainEffect(const RainEffect&) = delete;
	RainEffect& operator=(const RainEffect&) = delete;
	~RainEffect();

	void SetAmount(float amount) { m_fAmount = amount; } // from 0 to 1
	float GetAmount() const { return m_fAmount; }
	void SetMaxGroups(float count); // at the full amount
	void SetFallSpeed(float speed) { m_fFallSpeed = speed; }

	void Update(float deltaTime, AWeatherManager& weather);
	void Render(float deltaTime, AWeatherManager& weather); // also creates groups
	int GetNumGroups() const { return static_cast<int>(m_aActive.size()); }

private:
	static constexpr int NUM_DROPS = 10; // of a group

	struct Group
	{
		Toshi::TSysMesh* pMesh = nullptr;
		Toshi::TVector3 aDrops[NUM_DROPS];
		unsigned int uiColour = 0;
	};

	// Where new drops begin, and how strong the wind is.
	struct Conditions
	{
		float height; // of the camera: 0 is low, 1 is high
		float radius;
		float top;
		float wind;
		Toshi::TVector3 windDirection;
	};

	static Conditions GetConditions(AWeatherManager& weather);
	static void PlaceDrop(Toshi::TVector3& drop, const Toshi::TVector3& centre, const Conditions& conditions,
	                      float depth, float drift);
	void PlaceGroup(Group& group, const Toshi::TVector3& centre, const Conditions& conditions);
	// False if all drops are on the ground. Those of a recycled group begin again instead.
	bool UpdateGroup(Group& group, float deltaTime, AWeatherManager& weather, const Conditions& conditions,
	                 bool isRecycled);
	void RenderGroup(Group& group, AWeatherManager& weather);

	float m_fAmount = 0.0f;
	float m_fFallSpeed = 80.0f;
	float m_fLength = 9.0f;
	float m_fMaxGroups = 10.0f;
	float m_fTimeToNextGroup = 0.0f;
	float m_fTimePerGroup = 0.0f;
	Toshi::TSysMaterial* m_pMaterial = nullptr;
	Toshi::TTextureResource* m_pTexture = nullptr;
	std::vector<std::unique_ptr<Group>> m_aFree;
	std::vector<std::unique_ptr<Group>> m_aActive; // the newest is the last one, which comes first in everything
};

} // namespace jpog

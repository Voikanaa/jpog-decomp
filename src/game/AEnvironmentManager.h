#pragma once

#include "common/abi.h"
#include "game/AUnitProxy.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"

#include <array>
#include <list>
#include <vector>

class AButterflyParticles;
class AFishParticles;
class AUnit;
class AUnitBuilding;

namespace Toshi
{
class TTerrainSection;
} // namespace Toshi

namespace jpog
{

// How nice 64x64 metres of the park are.
struct TerrainBlock
{
	static constexpr unsigned char HAS_BUTTERFLIES = 1;
	static constexpr unsigned char HAS_FISH = 2;

	short score = 0; // 16384 is the best
	unsigned char flags = 0;
};

} // namespace jpog

// How the visitors like the park's landscape (SimJP.exe). Trees and water are nice, and so are some buildings;
// excrement isn't. Nice places have butterflies and fish, and sometimes birds fly up. The particles are in a cache of
// 8x8 places, which blocks that are further apart share.
class AEnvironmentManager : public Toshi::TObject
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AEnvironmentManager();
	AEnvironmentManager(const AEnvironmentManager&) = delete;
	AEnvironmentManager& operator=(const AEnvironmentManager&) = delete;
	~AEnvironmentManager() override;

	bool Create(); // for the terrain and the units of the park
	bool Destroy();
	void Update(float deltaTime);
	void Render(Toshi::TTerrainSection* sections); // starts and stops the particles of the list of sections

	// Positions are in metres.
	void RecomputeTerrainScore(unsigned int x, unsigned int z);
	void RecomputeTerrainScore(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void AddToTerrainScore(unsigned int x, unsigned int z, float score);
	void AddToTerrainScore(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, float score);
	float GetTerrainScore(unsigned int x, unsigned int z); // -1 to 1

	void AddExcretement(AUnit* unit);
	void RemoveExcretement(AUnit* unit);
	void SetGlobalButterflyMag(float magnitude, float fadeLength); // how many butterflies there are

private:
	AUnitBuilding* GetBuildingAtPos(unsigned int x, unsigned int z); // always null
	unsigned int GetCachePosFromTerrainPos(unsigned int x, unsigned int z);

	static const unsigned int sm_uiParticleBlockShift;
	static const unsigned int sm_uiParticleBlockSize;
	static const unsigned int sm_uiParticleCacheWidth;
	static const unsigned int sm_uiParticleCacheHeight;
	static const unsigned int sm_uiParticleCacheWidthMask;
	static const float sm_fMaxTerScoreMag;
	static const float sm_fMaxTerScoreBlockMag;
	static const float sm_fOOMaxTerScoreBlockMag;
	static const float sm_fMaxButterflyParticles;
	static const float sm_fTreeTS; // of each cell of 8x8
	static const float sm_fWaterTS;
	static const float sm_fDirtyPathTS;
	static const float sm_fMinFlyTS; // unused: there are no flies
	static const float sm_fMaxFlyTS;
	static const float sm_fMinButterflyTS;
	static const float sm_fMaxButterflyTS;
	static const float sm_fMinFishTS;
	static const float sm_fMaxFishTS;

	std::vector<AButterflyParticles*> m_aButterflies; // the particle system owns them
	std::vector<AFishParticles*> m_aFish;
	float m_fButterflyMag;
	float m_fOldButterflyMag; // of the fade
	float m_fNewButterflyMag;
	float m_fFadeLength;
	float m_fFadeTime;
	bool m_bIsFading;
	unsigned int m_uiWidth; // in blocks
	unsigned int m_uiHeight;
	std::vector<jpog::TerrainBlock> m_aBlocks;
	float m_fBirdTime; // until the next birds
	std::list<Toshi::TManagedPtr<AUnitProxy>> m_oExcrement;
};

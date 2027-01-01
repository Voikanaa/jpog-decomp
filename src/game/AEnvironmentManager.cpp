#include "game/AEnvironmentManager.h"

#include "game/AButterflyParticles.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AFishParticles.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>

using namespace Toshi;

JPOG_DEFINE_CLASS(AEnvironmentManager, TObject)

const unsigned int AEnvironmentManager::sm_uiParticleBlockShift = 6;
const unsigned int AEnvironmentManager::sm_uiParticleBlockSize = 64;
const unsigned int AEnvironmentManager::sm_uiParticleCacheWidth = 8;
const unsigned int AEnvironmentManager::sm_uiParticleCacheHeight = 8;
const unsigned int AEnvironmentManager::sm_uiParticleCacheWidthMask = 7;
const float AEnvironmentManager::sm_fMaxTerScoreMag = 64.0f;
const float AEnvironmentManager::sm_fMaxTerScoreBlockMag = 16384.0f;
const float AEnvironmentManager::sm_fOOMaxTerScoreBlockMag = 1.0f / 16384.0f;
const float AEnvironmentManager::sm_fMaxButterflyParticles = 30.0f;
const float AEnvironmentManager::sm_fTreeTS = 1.0f;
const float AEnvironmentManager::sm_fWaterTS = 0.9f;
const float AEnvironmentManager::sm_fDirtyPathTS = -0.5f;
const float AEnvironmentManager::sm_fMinFlyTS = -0.15f;
const float AEnvironmentManager::sm_fMaxFlyTS = -0.6f;
const float AEnvironmentManager::sm_fMinButterflyTS = 0.3f;
const float AEnvironmentManager::sm_fMaxButterflyTS = 1.0f;
const float AEnvironmentManager::sm_fMinFishTS = 0.5f;
const float AEnvironmentManager::sm_fMaxFishTS = 0.9f;

namespace
{

constexpr int BLOCK_SHIFT = 6;
constexpr float MAX_SCORE = 16384.0f;
constexpr float MIN_BUTTERFLY_SCORE = 0.3f;
constexpr float MIN_FISH_SCORE = 0.5f;

ASimJPTerrain& GetTerrain()
{
	return *AParkManager::GetTerrain();
}

const THeightField& GetHeightField()
{
	return *GetTerrain().GetHeightField();
}

// How many particles it has room for, from 0 to 1. The original uses this for fish too.
float GetButterflyMagnitude(const jpog::TerrainBlock& block)
{
	const auto score = static_cast<float>(block.score);
	if (score <= MAX_SCORE * MIN_BUTTERFLY_SCORE)
		return 0.0f;
	if (score >= MAX_SCORE)
		return 1.0f;
	return (score * (1.0f / MAX_SCORE) - MIN_BUTTERFLY_SCORE) * (1.0f / (1.0f - MIN_BUTTERFLY_SCORE));
}

bool HasButterflies(const jpog::TerrainBlock& block)
{
	return (block.flags & jpog::TerrainBlock::HAS_BUTTERFLIES) != 0 &&
	       static_cast<float>(block.score) > MAX_SCORE * MIN_BUTTERFLY_SCORE;
}

bool HasFish(const jpog::TerrainBlock& block)
{
	return (block.flags & jpog::TerrainBlock::HAS_FISH) != 0 &&
	       static_cast<float>(block.score) > MAX_SCORE * MIN_FISH_SCORE;
}

bool GetScore(AUnit& unit, float& score)
{
	return unit.GetTypeInfo()->GetUnitAttribute(score, "TerScore", "UnitSpecific");
}

// On the ground in the middle of a block.
TVector3 GetMiddle(unsigned int blockX, unsigned int blockZ)
{
	constexpr unsigned int HALF_SIZE = 32;
	const auto x = static_cast<float>((blockX << BLOCK_SHIFT) + HALF_SIZE);
	const auto z = static_cast<float>((blockZ << BLOCK_SHIFT) + HALF_SIZE);
	return TVector3(x, -GetHeightField().GetHeight(x, z), z);
}

template <class T> void StopInvisible(T*& particles)
{
	if (particles == nullptr || particles->IsVisible())
		return;
	jpog::GetParticleSystem()->StopParticles(particles);
	particles = nullptr;
}

template <class T> void StopAll(const std::vector<T*>& all)
{
	for (T* particles : all)
		if (particles != nullptr)
			jpog::GetParticleSystem()->StopParticles(particles);
}

} // namespace

AEnvironmentManager::AEnvironmentManager()
    : m_fButterflyMag(1.0f), m_fOldButterflyMag(0.0f), m_fNewButterflyMag(0.0f), m_fFadeLength(0.0f), m_fFadeTime(0.0f),
      m_bIsFading(false), m_uiWidth(0), m_uiHeight(0), m_fBirdTime(jpog::GetGameRandom().GetFloat() * 30.0f + 30.0f)
{
}

AEnvironmentManager::~AEnvironmentManager()
{
	StopAll(m_aButterflies);
	StopAll(m_aFish);
}

bool AEnvironmentManager::Create()
{
	m_aButterflies.assign(sm_uiParticleCacheWidth * sm_uiParticleCacheHeight, nullptr);
	m_aFish.assign(sm_uiParticleCacheWidth * sm_uiParticleCacheHeight, nullptr);
	const unsigned int sizeX = GetHeightField().GetFieldSizeX();
	const unsigned int sizeZ = GetHeightField().GetFieldSizeZ();
	m_uiWidth = ((sizeX - 1) >> BLOCK_SHIFT) + 1;
	m_uiHeight = ((sizeZ - 1) >> BLOCK_SHIFT) + 1;
	m_aBlocks.assign(static_cast<std::size_t>(m_uiWidth) * m_uiHeight, {});
	RecomputeTerrainScore(0, 0, sizeX, sizeZ);
	for (jpog::TerrainBlock& block : m_aBlocks)
		if (!HasFish(block))
			block.flags |= jpog::TerrainBlock::HAS_BUTTERFLIES;

	// RecomputeTerrainScore has counted these already.
	TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!unit->IsDying())
			unit->AddToTerrainScore();
	return true;
}

bool AEnvironmentManager::Destroy()
{
	return true;
}

void AEnvironmentManager::Render(TTerrainSection* sections)
{
	if (sections == nullptr || m_aButterflies.empty())
		return;
	std::ranges::for_each(m_aButterflies, StopInvisible<AButterflyParticles>);
	std::ranges::for_each(m_aFish, StopInvisible<AFishParticles>);

	AParticleSystem& system = *jpog::GetParticleSystem();
	for (const TTerrainSection* section = sections; section != nullptr; section = section->NextSection())
	{
		constexpr int SECTION_SHIFT = 4;
		unsigned int x = 0;
		unsigned int z = 0;
		section->GetPos(x, z);
		x <<= SECTION_SHIFT;
		z <<= SECTION_SHIFT;
		const unsigned int place = GetCachePosFromTerrainPos(x, z);
		const jpog::TerrainBlock& block =
		    m_aBlocks[(x >> BLOCK_SHIFT) + (z >> BLOCK_SHIFT) * static_cast<std::size_t>(m_uiWidth)];
		const float magnitude = GetButterflyMagnitude(block);
		if (m_aButterflies[place] == nullptr && m_fButterflyMag > 0.0f && magnitude > 0.0f && HasButterflies(block))
		{
			m_aButterflies[place] = system.CreateButterflyParticles(GetMiddle(x >> BLOCK_SHIFT, z >> BLOCK_SHIFT));
			if (m_aButterflies[place] != nullptr)
				m_aButterflies[place]->SetNumParticles(static_cast<unsigned int>(
				    static_cast<int>(m_fButterflyMag * magnitude * sm_fMaxButterflyParticles)));
		}
		if (m_aFish[place] == nullptr && HasFish(block))
			m_aFish[place] =
			    system.CreateFish(GetMiddle(x >> BLOCK_SHIFT, z >> BLOCK_SHIFT), magnitude, AParticleSystem::MESH_FISH);
	}
}

void AEnvironmentManager::Update(float deltaTime)
{
	if (AParkManager::GetParkManager()->IsTimeCritical())
		return;
	if (m_bIsFading)
	{
		m_fFadeTime += deltaTime;
		if (m_fFadeTime >= m_fFadeLength)
		{
			m_bIsFading = false;
			m_fButterflyMag = m_fNewButterflyMag;
		}
		else
			m_fButterflyMag = TMath::LERP(m_fOldButterflyMag, m_fNewButterflyMag, m_fFadeTime / m_fFadeLength);
		for (AButterflyParticles* butterflies : m_aButterflies)
		{
			if (butterflies == nullptr)
				continue;
			const TVector3& position = butterflies->GetPosition();
			const jpog::TerrainBlock& block =
			    m_aBlocks[(static_cast<unsigned int>(static_cast<int>(position.x)) >> BLOCK_SHIFT) +
			              (static_cast<unsigned int>(static_cast<int>(position.z)) >> BLOCK_SHIFT) *
			                  static_cast<std::size_t>(m_uiWidth)];
			butterflies->SetNumParticles(static_cast<unsigned int>(
			    TMath::RoundToInt(GetButterflyMagnitude(block) * m_fButterflyMag * sm_fMaxButterflyParticles)));
		}
	}

	m_fBirdTime -= deltaTime;
	if (m_fBirdTime >= 0.0f)
		return;
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	if (weather != AWeatherManager::WEATHER_NORMAL && weather != AWeatherManager::WEATHER_HEAT)
		return;
	// They fly over the place the camera looks at.
	constexpr float BIRD_DISTANCE = 50.0f;
	TRandom& random = jpog::GetGameRandom();
	m_fBirdTime = random.GetFloat() * 240.0f + 120.0f;
	TVector3 position = ACameraManager::GetCameraManager()->GetActiveCamera()->GetFocalPoint();
	TVector3 direction = TVector3::VEC_POSX;
	direction.RotateY(random.GetFloat2() * TMath::PI);
	position.Subtract(direction * BIRD_DISTANCE);
	jpog::GetParticleSystem()->CreateBirds(position, direction, random.GetFloat() * 0.4f + 0.6f,
	                                       AParticleSystem::MESH_BIRD, true);
}

void AEnvironmentManager::RecomputeTerrainScore(unsigned int x, unsigned int z)
{
	constexpr float HALF_BLOCK = 32.0f;
	constexpr unsigned int MAX_UNITS = 20;
	constexpr float CELL_SCALE = 0.125f; // a cell has 8 metres
	constexpr float EXCREMENT_CELLS = 5.0f;
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	const unsigned int left = x >> BLOCK_SHIFT << BLOCK_SHIFT;
	const unsigned int top = z >> BLOCK_SHIFT << BLOCK_SHIFT;
	const unsigned int right = std::min(left + sm_uiParticleBlockSize, GetHeightField().GetFieldSizeX());
	const unsigned int bottom = std::min(top + sm_uiParticleBlockSize, GetHeightField().GetFieldSizeZ());
	jpog::TerrainBlock& block =
	    m_aBlocks[(x >> BLOCK_SHIFT) + (z >> BLOCK_SHIFT) * static_cast<std::size_t>(m_uiWidth)];

	float sum = 0.0f;
	for (unsigned int cellZ = top; cellZ < bottom; cellZ += size)
	{
		for (unsigned int cellX = left; cellX < right; cellX += size)
		{
			const unsigned int content = GetTerrain().GetUIFlags(cellX, cellZ);
			if (content == ASimJPTerrain::s_uiPaleoTree || content == ASimJPTerrain::s_uiModernTree)
			{
				block.flags |= jpog::TerrainBlock::HAS_BUTTERFLIES;
				sum += sm_fTreeTS;
			}
			else if (content == ASimJPTerrain::s_uiWater)
			{
				block.flags |= jpog::TerrainBlock::HAS_FISH;
				sum += sm_fWaterTS;
			}
			else if (content == ASimJPTerrain::s_uiRoad)
			{
				// Never finds one, as road points are in the middle of a cell.
				ARoadPoint* road =
				    AParkManager::GetRoadNetwork()->GetRoadPoint(static_cast<int>(cellX), static_cast<int>(cellZ));
				if (road != nullptr && road->IsDirty())
					sum += sm_fDirtyPathTS;
			}
		}
	}

	const auto leftEdge = static_cast<float>(left);
	const auto topEdge = static_cast<float>(top);
	const auto rightEdge = static_cast<float>(right);
	const auto bottomEdge = static_cast<float>(bottom);
	const TVector3 middle((rightEdge - leftEdge) * 0.5f + leftEdge,
	                      -AParkManager::GetParkManager()->GetBuildingFlattenHeight(),
	                      (bottomEdge - topEdge) * 0.5f + topEdge);
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(middle, HALF_BLOCK, count, false,
	                                                                             MAX_UNITS, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		float score = 0.0f;
		if (unit.IsHashExclude() || unit.IsDinosaur() || unit.IsHuman() || !GetScore(unit, score))
			continue;
		if (unit.IsBuilding())
		{
			// Counts for each cell of it in this block.
			const TVector2& half = static_cast<AUnitBuilding&>(unit).GetHalfFootPrint();
			const TVector3 position = unit.GetSteer().GetPosition();
			const float width = std::min(position.x + half.x, rightEdge) - std::max(position.x - half.x, leftEdge);
			const float depth = std::min(position.z + half.y, bottomEdge) - std::max(position.z - half.y, topEdge);
			score = CELL_SCALE * depth * (width * CELL_SCALE * score);
		}
		sum += score;
	}

	m_oExcrement.remove_if([](const TManagedPtr<AUnitProxy>& proxy) { return !proxy || proxy->GetUnit() == nullptr; });
	for (const TManagedPtr<AUnitProxy>& proxy : m_oExcrement)
	{
		AUnit& unit = *proxy->GetUnit();
		const TVector3 position = unit.GetSteer().GetPosition();
		float score = 0.0f;
		if (position.x >= leftEdge && position.x < rightEdge && position.z >= topEdge && position.z < bottomEdge &&
		    GetScore(unit, score))
			sum += score * EXCREMENT_CELLS;
	}

	sum /= sm_fMaxTerScoreMag;
	TMath::Clip(sum, -1.0f, 1.0f);
	block.score = static_cast<short>(static_cast<int>(sum * sm_fMaxTerScoreBlockMag));

	// The particles start again with the new score.
	const unsigned int place = GetCachePosFromTerrainPos(left, top);
	StopInvisible(m_aButterflies[place]);
	StopInvisible(m_aFish[place]);
}

void AEnvironmentManager::RecomputeTerrainScore(unsigned int left, unsigned int top, unsigned int right,
                                                unsigned int bottom)
{
	for (unsigned int z = top; z < bottom; z += sm_uiParticleBlockSize)
		for (unsigned int x = left; x < right; x += sm_uiParticleBlockSize)
			RecomputeTerrainScore(x, z);
}

// Quirk `environment-score`: not in the units of the other scores: the original adds only 1/16384 of the best one for
// every 0.01.
void AEnvironmentManager::AddToTerrainScore(unsigned int x, unsigned int z, float score)
{
	jpog::TerrainBlock& block =
	    m_aBlocks[(x >> BLOCK_SHIFT) + (z >> BLOCK_SHIFT) * static_cast<std::size_t>(m_uiWidth)];
	block.score = static_cast<short>(block.score + static_cast<int>(score * 100.0f));
}

// To each block, without the last ones in each direction.
void AEnvironmentManager::AddToTerrainScore(unsigned int left, unsigned int top, unsigned int right,
                                            unsigned int bottom, float score)
{
	const unsigned int firstX = left >> BLOCK_SHIFT;
	const unsigned int firstZ = top >> BLOCK_SHIFT;
	unsigned int endX = right >> BLOCK_SHIFT;
	unsigned int endZ = bottom >> BLOCK_SHIFT;
	endX = std::min(firstX == endX ? endX + 1 : endX, m_uiWidth); // the original also writes outside of the park
	endZ = std::min(firstZ == endZ ? endZ + 1 : endZ, m_uiHeight);
	for (unsigned int z = firstZ; z < endZ; ++z)
		for (unsigned int x = firstX; x < endX; ++x)
			AddToTerrainScore(x << BLOCK_SHIFT, z << BLOCK_SHIFT, score);
}

float AEnvironmentManager::GetTerrainScore(unsigned int x, unsigned int z)
{
	return static_cast<float>(
	           m_aBlocks[(x >> BLOCK_SHIFT) + (z >> BLOCK_SHIFT) * static_cast<std::size_t>(m_uiWidth)].score) *
	       sm_fOOMaxTerScoreBlockMag;
}

void AEnvironmentManager::AddExcretement(AUnit* unit)
{
	m_oExcrement.push_back(jpog::GetUnitProxy(*unit));
}

// Also forgets those that don't exist any more.
void AEnvironmentManager::RemoveExcretement(AUnit* unit)
{
	if (unit == nullptr)
		return;
	m_oExcrement.remove_if(
	    [&](const TManagedPtr<AUnitProxy>& proxy)
	    { return !proxy || proxy->GetUnit() == nullptr || proxy->GetUnit()->GetUID() == unit->GetUID(); });
}

void AEnvironmentManager::SetGlobalButterflyMag(float magnitude, float fadeLength)
{
	m_fOldButterflyMag = m_fButterflyMag;
	m_fNewButterflyMag = magnitude;
	m_fFadeLength = fadeLength;
	m_fFadeTime = 0.0f;
	m_bIsFading = true;
}

AUnitBuilding* AEnvironmentManager::GetBuildingAtPos(unsigned int, unsigned int)
{
	return nullptr;
}

unsigned int AEnvironmentManager::GetCachePosFromTerrainPos(unsigned int x, unsigned int z)
{
	return (x >> BLOCK_SHIFT & sm_uiParticleCacheWidthMask) +
	       (z >> BLOCK_SHIFT & sm_uiParticleCacheWidthMask) * sm_uiParticleCacheWidth;
}

// AWeatherManager: what each kind of weather does.
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/AEnvironmentManager.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMusicManager.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ATreeManager.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitProxy.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "game/RainEffect.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/terrain/THeightField.h"

using namespace Toshi;

namespace
{

constexpr int SOUND_WARNING = 0x21B; // of bad weather
constexpr int SOUND_FENCE_BREAKS = 0x2F1;
constexpr int MUSIC_STORM_1 = 0x12;
constexpr int MUSIC_STORM_2 = 0x14;
constexpr int MUSIC_TORNADO = 0x15;
constexpr float MUSIC_FADE = 0.25f;

constexpr int EVENT_FENCE_STRUCK = 5;
constexpr int EVENT_DINOSAUR_STRESSED = 0x50;
constexpr auto HURT_LIGHTNING = static_cast<AUnit::UnitHurtType>(8);

// How far lightning looks for something from the place where it would strike.
constexpr int WALL_RADIUS = 700;
constexpr float BUILDING_RADIUS = 350.0f;
constexpr unsigned int MAX_BUILDINGS = 100;
constexpr float DINOSAUR_RADIUS = 200.0f;
constexpr unsigned int MAX_DINOSAURS = 50;
constexpr float DINOSAUR_REACH = 400.0f; // closer dinosaurs are hit

float GetConstant(AConstantTypes::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

int GetConstant(AConstantTypes::eIntConstants constant)
{
	return AConstants::GetIntConstant(constant);
}

void PlayMusic(int music)
{
	AMusicManager::GetInstance()->PlayTrack(static_cast<AMusic::MUSICID>(music), 0, MUSIC_FADE, true);
}

// Each tornado or thunderstorm has its own number of changes of the trees.
float GetTimePerChange(float length, AConstantTypes::eIntConstants numChanges)
{
	return length / static_cast<float>(GetConstant(numChanges));
}

// Somewhere in the middle of the largest park.
TVector3 GetRandomPlace()
{
	TRandom& random = jpog::GetGameRandom();
	const float x = random.GetFloat() * 600.0f + 200.0f;
	const float z = random.GetFloat() * 600.0f + 200.0f;
	return TVector3(x, 0.0f, z);
}

// The umbrellas of the research protect against lightning.
float GetLightningDamage(AConstantTypes::eFloatConstants damage)
{
	const AResearchItem* umbrellas =
	    AParkManager::GetResearchManager()->FindItemByName(TSystem::GetCStringPool()->Get("ParkEntranceUmbrellas"));
	const bool isProtected = umbrellas != nullptr && umbrellas->GetStatus() == AResearchManager::RESEARCH_DONE;
	return isProtected ? 0.5f * GetConstant(damage) : GetConstant(damage);
}

// The functions below give whether the lightning hit something.
bool StrikeWall(AWeatherManager& weather, float chance)
{
	AWallManager& walls = *AParkManager::GetWallManager();
	// With electricity they are hit more often.
	const bool onlyElectric = chance > GetConstant(AConstantTypes::WeatherChanceOfLightningHittingFence);
	AWallUnitNode* wall = walls.GetClosestWall(GetRandomPlace(), WALL_RADIUS, onlyElectric, false);
	if (wall == nullptr)
		return false;
	const TVector3 position = wall->GetPosition();
	weather.CreateLightningAtPos(position.x, position.z);
	if (wall->GetType() >= WALLTYPE_GATE)
		return true;
	const float damage = GetLightningDamage(AConstantTypes::WeatherLightningFenceDamage);
	if (damage <= wall->GetHealth())
	{
		wall->SetHealth(wall->GetHealth() - damage);
		return true;
	}
	wall->SetHealth(0.0f);
	AParkManager::GetParkEventSystem()->AddLocationEvent(
	    EVENT_FENCE_STRUCK, position, PPropertyValue(wall->GetWallUnit()->GetTypeInfo()->GetScreenName()));
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int channel = sounds.PlaySound3D(SOUND_FENCE_BREAKS, position, ASoundManager::FLAG_START_PAUSED, 1.0f);
	if (channel >= 0)
	{
		sounds.SetVolume(channel, 1.0f);
		sounds.SetPitch(channel, jpog::GetGameRandom().GetFloat2() * 0.15f + 1.0f);
		sounds.SetPaused(channel, false);
	}
	walls.BreakWallSection(position, nullptr);
	return true;
}

bool StrikeBuilding(AWeatherManager& weather)
{
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    GetRandomPlace(), BUILDING_RADIUS, count, false, MAX_BUILDINGS, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		if (!unit.IsBuilding())
			continue;
		const TVector3 position = unit.GetSteer().GetPosition();
		weather.CreateLightningAtPos(position.x, position.z);
		unit.HurtUnit(GetLightningDamage(AConstantTypes::WeatherLightningBuildingDamage), HURT_LIGHTNING, nullptr);
		return true;
	}
	return false;
}

// Also frightens some that it doesn't hit.
bool StrikeDinosaurs(AWeatherManager& weather)
{
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    GetRandomPlace(), DINOSAUR_RADIUS, count, false, MAX_DINOSAURS, false, nullptr);
	bool isHit = false;
	for (unsigned int i = 0; i < count; ++i)
	{
		if (!units[i].m_pUnit->IsDinosaur())
			continue;
		auto& dinosaur = *static_cast<AUnitDinosaur*>(units[i].m_pUnit);
		if (units[i].m_fReach < DINOSAUR_REACH)
		{
			const TVector3 position = dinosaur.GetSteer().GetPosition();
			weather.CreateLightningAtPos(position.x, position.z);
			dinosaur.HurtUnit(GetConstant(AConstantTypes::WeatherLightningDinoDamage), HURT_LIGHTNING, nullptr);
			isHit = true;
		}
		else if (jpog::GetGameRandom().GetFloat() >= 0.25f)
		{
			continue;
		}
		if (dinosaur.IsUnitDead() || !dinosaur.CanRampage() || dinosaur.IsRampaging() || dinosaur.IsComatose())
			continue;
		dinosaur.MakeStressed();
		AParkManager::GetParkEventSystem()->AddLocationEvent(EVENT_DINOSAUR_STRESSED, dinosaur.GetSteer().GetPosition(),
		                                                     PPropertyValue(dinosaur.GetTypeInfo()->GetScreenName()));
	}
	return isHit;
}

// A fence, a building, dinosaurs or the ground that the camera looks at.
void StrikeSomething(AWeatherManager& weather)
{
	TRandom& random = jpog::GetGameRandom();
	const float chance = random.GetFloat();
	const float fenceChance = GetConstant(AConstantTypes::WeatherChanceOfLightningHittingFence) *
	                          GetConstant(AConstantTypes::WeatherLightningElecFenceMultiplier);
	// Quirk `lightning-fence`: the original only uses the chance to hit a fence to choose which.
	if (StrikeWall(weather, chance))
		return;
	if (chance - fenceChance < GetConstant(AConstantTypes::WeatherChanceOfLightningHittingStructure) &&
	    StrikeBuilding(weather))
		return;
	if (random.GetFloat() < GetConstant(AConstantTypes::WeatherChanceOfLightningHittingDino) &&
	    StrikeDinosaurs(weather))
		return;
	const TVector3& place = ACameraManager::GetCameraManager()->GetActiveCamera()->GetFocalPoint();
	const float x = random.GetFloat2() * 10.0f + place.x;
	const float z = random.GetFloat2() * 10.0f + place.z;
	weather.CreateLightningAtPos(x, z);
}

float GetRainAmount(AWeatherManager::WEATHERFADE fade, float share)
{
	switch (fade)
	{
	case AWeatherManager::WEATHERFADE_IN:
		return share;
	case AWeatherManager::WEATHERFADE_OUT:
		return 1.0f - share;
	default:
		return 1.0f;
	}
}

} // namespace

void AWeatherManager::InitNormal()
{
	m_fEndWaterHeight = sm_fWaterNormalHeight;
	m_fEndGrassModulate = sm_fGrassNormalModulate;
	AParkManager::GetEnvironmentManager()->SetGlobalButterflyMag(1.0f, m_fEndOfFade);
}

void AWeatherManager::InitLightRain()
{
	m_fEndWaterHeight = sm_fWaterNormalHeight;
	m_fEndGrassModulate = sm_fGrassNormalModulate;
	AParkManager::GetEnvironmentManager()->SetGlobalButterflyMag(0.0f, m_fEndOfFade);
	m_fDinoRage = 0.5f;
	m_fCleanerSpeed = 0.85f;
	m_pRain->SetMaxGroups(sm_fLightRainMaxDrops);
	m_pRain->SetFallSpeed(60.0f);
	jpog::SetDropletFrequency(0.15f);
	jpog::SetDropletSize(0.02f, 0.09f);
	AParkManager::GetGroupFlares()->LightUp(m_fEndOfFade);
	m_fTimeToDecTreeDensity = GetTimePerChange(m_fEndOfWeather, AConstantTypes::TreeDensityGainedInLightRain);
	m_iTreeDensityUpdates = 0;
}

void AWeatherManager::InitHeavyRain()
{
	m_fEndWaterHeight = sm_fWaterNormalHeight;
	m_fEndGrassModulate = sm_fGrassNormalModulate;
	AParkManager::GetEnvironmentManager()->SetGlobalButterflyMag(0.0f, m_fEndOfFade);
	m_fDinoRage = 2.0f;
	m_fCleanerSpeed = 0.85f;
	m_fHelicopterSpeed = 0.5f;
	m_pRain->SetMaxGroups(sm_fHeavyRainMaxDrops);
	m_pRain->SetFallSpeed(80.0f);
	jpog::SetDropletFrequency(0.3f);
	jpog::SetDropletSize(0.07f, 0.15f);
	TRandom& random = jpog::GetGameRandom();
	const float interval = GetConstant(AConstantTypes::WeatherTimeBetweenThunder);
	m_fTimeToNextThunder = random.GetFloat() * -interval - (interval + interval);
	PlayMusic(random.GetInt(2) & 1 ? MUSIC_STORM_1 : MUSIC_STORM_2);
	ASoundManager::GetInstance()->PlaySound(SOUND_WARNING);
	AParkManager::GetGroupFlares()->LightUp(m_fEndOfFade);
	m_fTimeToDecTreeDensity = GetTimePerChange(m_fEndOfWeather, AConstantTypes::TreeDensityGainedInHeavyRain);
	m_iTreeDensityUpdates = 0;
}

// The tornado comes from the edge of the park.
void AWeatherManager::InitTornado()
{
	m_fEndWaterHeight = sm_fWaterNormalHeight;
	m_fEndGrassModulate = sm_fGrassNormalModulate;
	AParkManager::GetEnvironmentManager()->SetGlobalButterflyMag(0.0f, m_fEndOfFade);
	if (!m_pTornado || m_pTornado->GetUnit() == nullptr)
	{
		TRandom& random = jpog::GetGameRandom();
		m_fEndOfWeather += random.GetFloat() * 90.0f;
		const THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
		const int sizeX = static_cast<int>(field.GetFieldSizeX());
		const int sizeZ = static_cast<int>(field.GetFieldSizeZ());
		const int range = GetConstant(AConstantTypes::TornadoBorderStartRange);
		int x = 0;
		int z = 0;
		switch (random.GetInt(4))
		{
		case 0:
			x = random.GetInt(sizeX);
			z = sizeZ - random.GetInt(range) - 1;
			break;
		case 1:
			x = random.GetInt(sizeX);
			z = random.GetInt(range);
			break;
		case 2:
			x = random.GetInt(range);
			z = random.GetInt(sizeZ);
			break;
		default:
			x = sizeX - random.GetInt(range) - 1;
			z = random.GetInt(sizeZ);
			break;
		}
		const TVector3 position(static_cast<float>(x), 0.0f, static_cast<float>(z));
		TVector3 facing(static_cast<float>(sizeX / 2), 0.0f, static_cast<float>(sizeZ / 2));
		facing.Subtract(position);
		facing.Normalise();
		// Quirk `tornado-once`: after a tornado that has gone, the original doesn't create another one.
		if (!m_pTornado)
			if (AUnit* tornado = AUnitManager::GetUnitManager()->CreateUnit("Tornado", position, facing))
				m_pTornado = jpog::GetUnitProxy(*tornado);
		AParkManager::GetParkManager()->TriggerTornadoPopup();
	}
	PlayMusic(MUSIC_TORNADO);
	ASoundManager::GetInstance()->PlaySound(SOUND_WARNING);
}

void AWeatherManager::InitHeatwave()
{
	m_fVisitorThirst = 10.0f;
	m_fVisitorFatigue = 10.0f;
	m_fDinoThirst = 2.0f;
	m_fDinoFatigue = 2.0f;
	AParkManager::GetEnvironmentManager()->SetGlobalButterflyMag(1.0f, m_fEndOfFade);
	m_fEndWaterHeight = sm_fWaterDroughtHeight;
	m_fEndGrassModulate = sm_fGrassDroughtModulate;
	m_fTimeToDecTreeDensity = GetTimePerChange(m_fEndOfWeather, AConstantTypes::TreeDensityLostInHeatwave);
	m_iTreeDensityUpdates = 0;
}

void AWeatherManager::DeinitNormal()
{
}

void AWeatherManager::DeinitLightRain()
{
	m_pRain->SetAmount(0.0f);
}

void AWeatherManager::DeinitHeavyRain()
{
	m_fLightningTimeLeft = -1.0f;
	m_fThunderTimeLeft = -1.0f;
	m_pRain->SetAmount(0.0f);
}

void AWeatherManager::DeinitTornado()
{
	if (!m_pTornado)
		return;
	if (AUnit* tornado = m_pTornado->GetUnit())
		AUnitManager::GetUnitManager()->DestroyUnit(tornado);
	m_pTornado = nullptr;
}

void AWeatherManager::DeinitHeatwave()
{
}

void AWeatherManager::UpdateNormal(float, WEATHERFADE)
{
}

void AWeatherManager::UpdateLightRain(float deltaTime, WEATHERFADE fade)
{
	m_pRain->SetAmount(GetRainAmount(fade, m_fDuration / m_fEndOfFade));
	UpdateTreeDensity(deltaTime, GetConstant(AConstantTypes::TreeDensityGainedInLightRain),
	                  GetConstant(AConstantTypes::TreeDensityUpdate), false);
}

void AWeatherManager::UpdateHeavyRain(float deltaTime, WEATHERFADE fade)
{
	UpdateTreeDensity(deltaTime, GetConstant(AConstantTypes::TreeDensityGainedInHeavyRain),
	                  GetConstant(AConstantTypes::TreeDensityUpdate), false);
	if (fade == WEATHERFADE_NONE && m_fThunderTimeLeft < m_fTimeToNextThunder)
	{
		TRandom& random = jpog::GetGameRandom();
		const float interval = GetConstant(AConstantTypes::WeatherTimeBetweenThunder);
		m_fTimeToNextThunder = random.GetFloat() * -interval - interval;
		m_fThunderTimeLeft = 0.0f;
		if (random.GetFloat() < GetConstant(AConstantTypes::WeatherChanceOfLightningWithThunder))
			StrikeSomething(*this);
		else
			CreateThunderFlash();
	}
	UpdateLightning(deltaTime);
	m_pRain->SetAmount(GetRainAmount(fade, m_fDuration / m_fEndOfFade));
}

void AWeatherManager::UpdateTornado(float deltaTime, WEATHERFADE)
{
	UpdateLightning(deltaTime);
}

void AWeatherManager::UpdateHeatWave(float deltaTime, WEATHERFADE)
{
	UpdateTreeDensity(deltaTime, GetConstant(AConstantTypes::TreeDensityLostInHeatwave),
	                  GetConstant(AConstantTypes::TreeDensityUpdate), true);
}

// The trees change `numChanges` times, and every `numUpdates` changes they show it.
void AWeatherManager::UpdateTreeDensity(float deltaTime, int numChanges, int numUpdates, bool isLess)
{
	const float timeLeft = m_fTimeToDecTreeDensity - deltaTime;
	if (timeLeft >= 0.0f)
	{
		m_fTimeToDecTreeDensity = timeLeft;
		return;
	}
	m_fTimeToDecTreeDensity = m_fEndOfWeather / static_cast<float>(numChanges);
	++m_iTreeDensityUpdates;
	const bool isShown = m_iTreeDensityUpdates >= numUpdates;
	if (isLess)
		AParkManager::GetTreeManager()->ReduceEntireDensity(1, isShown);
	else
		AParkManager::GetTreeManager()->IncreaseEntireDensity(1, isShown);
	if (isShown)
		m_iTreeDensityUpdates = 0;
}

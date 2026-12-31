#include "game/AUnitHelicopter.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimationStates.h"
#include "game/AConstants.h"
#include "game/AHelicopterSteer.h"
#include "game/ALensFlareLocatorParticles.h"
#include "game/ALocator.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/Ground.h"
#include "game/UnitLink.h"
#include "simjpterrain/APerlinNoise.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <limits>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr int SOUND_OUTSIDE = 0x2DA;
constexpr int SOUND_INSIDE = 0x2DB;

constexpr AUnit::Statistic STATISTIC_FUEL = static_cast<AUnit::Statistic>(9);

ASoundManager& GetSounds()
{
	return *ASoundManager::GetInstance();
}

int PlayOutsideSound(ASteer& steer)
{
	return GetSounds().PlaySound3D(SOUND_OUTSIDE, steer.GetPosition(), 0, 1.0f);
}

void StopChannel(int& channel)
{
	if (channel < 0)
		return;
	GetSounds().StopSound(channel);
	channel = -1;
}

// From idle to the full speed of the rotor.
float Interpolate(float idle, float rotorSpeed)
{
	return (1.0f - idle) * rotorSpeed + idle;
}

// Around the vertical axis.
float GetHeading(const TVector3& direction)
{
	return static_cast<float>(std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z)));
}

} // namespace

const TCString AUnitHelicopter::m_scoRotorLocatorName("Bone03");

JPOG_DEFINE_CLASS_WITH_VERSION(AUnitHelicopter, AUnitStaff, 0x30000)

AUnitHelicopter::AUnitHelicopter()
    : m_bInfiniteFuel(true), m_fDefaultFuelTankSize(-1.0f), m_fFuelTankSize(-1.0f), m_aPassengers(10, 0),
      m_iMaxPassengers(0), m_bInCopterView(false), m_bFlyAway(false), m_iOutsideSound(-1), m_iInsideSound(-1),
      m_vRotorOffset(0.0f, 0.0f, 0.0f), m_fRotorDistance(0.0f), m_vNoisePosition(0.0f, 0.0f),
      m_vNoiseSpeed(60.0f, 60.0f), m_vSwaySize(TMath::PI / 10.0f, 1.0f), m_vSway(0.0f, 0.0f), m_fFuelRemaining(-1.0f),
      m_iUnusedE0(0), m_pLensFlares(nullptr), m_fTimeUntilArrival(0.0f), m_bArrived(true), m_bHotWeather(false)
{
}

AUnitHelicopter::~AUnitHelicopter()
{
	DestroyAllPassengers();
}

bool AUnitHelicopter::OnCreate()
{
	SetHashing(false);
	AVisibleUnit::OnCreate();

	Toshi::TCStringPool& pool = *Toshi::TSystem::GetCStringPool();
	const Toshi::TPCString specific = pool.Get("UnitSpecific");
	if (m_pTypeInfo->GetUnitAttribute(m_fFuelTankSize, pool.Get("FuelTankSize"), specific))
	{
		m_fDefaultFuelTankSize = m_fFuelTankSize;
		m_bInfiniteFuel = !(m_fFuelTankSize >= 0.0f);
	}
	else
		m_bInfiniteFuel = true;
	RefillTank(-1.0f);
	if (!m_pTypeInfo->GetUnitAttribute(m_iMaxPassengers, pool.Get("MaxPassengers"), specific))
		m_iMaxPassengers = 0;
	m_aPassengers.Resize(0);

	ALocator* rotor = GetAnimatableObject()->GetLocatorSet()->GetLocator(m_scoRotorLocatorName);
	GetAnimatableObject()->SetRender(true, false);
	TVector3 position;
	rotor->GetTranslate(position);
	m_vRotorOffset = TVector3(-position.x, -position.z, -position.y); // the model is turned later, see UpdateVisuals
	m_fRotorDistance = m_vRotorOffset.Magnitude();
	GetAnimatableObject()->SetUpdateModel(false);
	GetAnimatableObject()->PlayAnim(OBJECT_ANIM_ROTOR, TCString("Lp"), true, false);

	m_oWeatherListener.Connect(&AParkManager::GetWeatherManager()->GetWeatherChangeEmitter(), this,
	                           OnWeatherChangedHandler, 0);
	m_iOutsideSound = PlayOutsideSound(*m_pSteer);
	UpdateWeatherFeatures();
	return true;
}

void AUnitHelicopter::OnDestroy()
{
	if (m_iInsideSound >= 0)
		GetSounds().StopSound(m_iInsideSound);
	if (m_iOutsideSound >= 0)
		GetSounds().StopSound(m_iOutsideSound);
	if (m_pLensFlares)
	{
		jpog::StopParticles(m_pLensFlares);
		m_pLensFlares = nullptr;
	}
	AVisibleUnit::OnDestroy();
}

void AUnitHelicopter::InitialiseUnit(const TVector3& position, const TVector3& facing)
{
	TVector3 inAir = position;
	GetFlyingCoordinate(inAir);
	AUnit::InitialiseUnit(inAir, facing);
}

TClass& AUnitHelicopter::GetSteerClass() const
{
	return AHelicopterSteer::m_sClass;
}

AHelicopterSteer& AUnitHelicopter::GetCopterSteer()
{
	return *static_cast<AHelicopterSteer*>(m_pSteer);
}

void AUnitHelicopter::GetFlyingCoordinate(TVector3& position)
{
	position.y = -GetCopterSteer().GetFlyingHeight(position);
}

float AUnitHelicopter::GetTerrainHeight(const TVector3& position) const
{
	return jpog::GetGroundHeight(position.x, position.z);
}

bool AUnitHelicopter::IsUnitDead() const
{
	return false;
}

float AUnitHelicopter::GetMusterRange()
{
	return 70.0f;
}

bool AUnitHelicopter::Serialise(ASaveData& data)
{
	AUnitStaff::Serialise(data);
	data.PutValue("FlyAway", m_bFlyAway);
	data.PutValue("InsideSoundChannel", m_iInsideSound);
	data.PutValue("OutsideSoundChannel", m_iOutsideSound);
	data.PutValue("InCopterView", m_bInCopterView);
	data.PutValue("InfiniteFuel", m_bInfiniteFuel);
	data.PutValue("FuelTankSize", m_fFuelTankSize);
	data.PutValue("FuelRemaining", m_fFuelRemaining);
	data.PutValue("TimeUntilIslandArrival", m_fTimeUntilArrival);
	data.PutValue("Arrived", m_bArrived);
	data.PutValue("HotWeather", m_bHotWeather);
	AUnitManager::GetUnitManager()->SerialiseUnitProxyArray(data, m_aPassengers);
	return true;
}

bool AUnitHelicopter::Deserialise(ASaveData& data)
{
	AUnitStaff::Deserialise(data);
	int insideSound = -1;
	int outsideSound = -1;
	data.GetValue("FlyAway", m_bFlyAway);
	data.GetValue("InsideSoundChannel", insideSound);
	data.GetValue("OutsideSoundChannel", outsideSound);
	data.GetValue("InCopterView", m_bInCopterView);
	data.GetValue("InfiniteFuel", m_bInfiniteFuel);
	data.GetValue("FuelTankSize", m_fFuelTankSize);
	data.GetValue("FuelRemaining", m_fFuelRemaining);

	const unsigned int version = data.GetClassVersionMajor(m_sClass);
	const auto isSaved = [&data](const char* name) { return !data.IsASCII() || data.IsLabelValid(name); };
	if (version >= 2)
	{
		data.GetValue("TimeUntilIslandArrival", m_fTimeUntilArrival);
		if (isSaved("Arrived"))
			data.GetValue("Arrived", m_bArrived);
	}
	else
		m_fTimeUntilArrival = 0.0f;
	if (isSaved("HotWeather"))
		data.GetValue("HotWeather", m_bHotWeather);
	else
		m_bHotWeather = false;
	if (version >= 3)
		AUnitManager::GetUnitManager()->DeserialiseUnitProxyArray(data, m_aPassengers);

	// The saved channels only tell which sounds played.
	StopChannel(m_iInsideSound);
	StopChannel(m_iOutsideSound);
	if (insideSound >= 0)
		m_iInsideSound = GetSounds().PlaySound(SOUND_INSIDE, 0, 1.0f);
	if (outsideSound >= 0)
		m_iOutsideSound = PlayOutsideSound(*m_pSteer);
	return true;
}

// Commands

bool AUnitHelicopter::AssignTask(const AServiceTarget*)
{
	return false;
}

void AUnitHelicopter::CmdUserControlled()
{
	GetCopterSteer().Command_SetUserControl();
}

void AUnitHelicopter::CmdFlyTo(AUnit& target, float distance, float angle)
{
	GetCopterSteer().Command_FlyTo(target, distance, angle);
}

void AUnitHelicopter::CmdFlyTo(AUnit& target, float distance)
{
	GetCopterSteer().Command_FlyTo(target, distance);
}

void AUnitHelicopter::CmdFlyTo(const TVector3& target, float distance, float angle)
{
	GetCopterSteer().Command_FlyTo(target, distance, angle);
}

void AUnitHelicopter::CmdFlyTo(const TVector3& target, float distance)
{
	GetCopterSteer().Command_FlyTo(target, distance);
}

void AUnitHelicopter::CmdFlyToStrafe(AUnit& target, float distance, float angle, float minDistance, float maxDistance)
{
	GetCopterSteer().Command_FlyToStrafe(target, distance, angle, minDistance, maxDistance);
}

// It hovers, as in the original, so it leaves the park at the next update that says it has arrived.
void AUnitHelicopter::CmdFlyAway(const TVector3&)
{
	GetCopterSteer().Command_Hover();
	m_bFlyAway = true;
}

void AUnitHelicopter::CmdHover()
{
	GetCopterSteer().Command_Hover();
}

void AUnitHelicopter::CmdLand(const AUnitBuilding& building)
{
	GetCopterSteer().Command_Land(building);
}

// The arrival on the island

void AUnitHelicopter::CmdIslandArrival(float time)
{
	m_fTimeUntilArrival = time;
	m_bArrived = false;
	GetCopterSteer().Command_Hover();
	SetVisible(false);
	m_bSelectable = false;
	SetAesthetics(false);
	StopChannel(m_iOutsideSound);
}

void AUnitHelicopter::ArrivalNotification()
{
	m_bArrived = true;
	SetVisible(true);
	m_bSelectable = true;
	SetAesthetics(true);
	m_iOutsideSound = PlayOutsideSound(*m_pSteer);
}

bool AUnitHelicopter::HasArrivedAtIsland() const
{
	return m_bArrived;
}

void AUnitHelicopter::Imp_UpdateControl(float time)
{
	AVisibleUnit::Imp_UpdateControl(time);
	if (!m_bArrived)
	{
		const float timeLeft = m_fTimeUntilArrival - time;
		m_fTimeUntilArrival = timeLeft < 0.0f ? 0.0f : timeLeft;
		if (timeLeft < 0.0f)
			ArrivalNotification();
	}
	if (GetCopterSteer().IsFlying() && !m_bInfiniteFuel)
	{
		const float usage = m_bHotWeather
		                        ? AConstants::GetFloatConstant(AConstantTypes::HelicopterHotWeatherFuelUsageMultiplier)
		                        : 1.0f;
		m_fFuelRemaining -= usage * time;
		TMath::Clip(m_fFuelRemaining, 0.0f, m_fFuelTankSize);
	}
	UpdatePassengers();
	if (m_bFlyAway && m_pSteer->HasArrived())
		UnitExitPark();
}

// Fuel

bool AUnitHelicopter::IsFuelUsedUp() const
{
	return !(m_fFuelRemaining > TMath::FLOATEPSILON || m_bInfiniteFuel);
}

bool AUnitHelicopter::IsInfiniteFuel() const
{
	return m_bInfiniteFuel;
}

float AUnitHelicopter::GetFuelRemaining() const
{
	return m_fFuelRemaining;
}

float AUnitHelicopter::GetFuelTankSize() const
{
	return m_bInfiniteFuel ? std::numeric_limits<float>::max() : m_fFuelTankSize;
}

void AUnitHelicopter::SetFuelTankSize(float size)
{
	m_fFuelTankSize = size;
	m_bInfiniteFuel = !(size >= 0.0f);
}

void AUnitHelicopter::SetDefaultFuelTankSize()
{
	SetFuelTankSize(m_fDefaultFuelTankSize);
}

float AUnitHelicopter::GetFuelRatio() const
{
	float ratio = 1.0f;
	if (!m_bInfiniteFuel)
		ratio = m_fFuelTankSize < TMath::FLOATEPSILON ? 0.0f : m_fFuelRemaining / m_fFuelTankSize;
	TMath::Clip(ratio, 0.0f, 1.0f);
	return ratio;
}

float AUnitHelicopter::RefillTank(float amount)
{
	if (m_bInfiniteFuel)
		return 0.0f;
	const float before = m_fFuelRemaining;
	if (amount >= 0.0f)
	{
		const float sum = amount + m_fFuelRemaining;
		m_fFuelRemaining = m_fFuelTankSize >= sum ? sum : m_fFuelTankSize;
	}
	else
		m_fFuelRemaining = m_fFuelTankSize;
	return m_fFuelRemaining - before;
}

void AUnitHelicopter::GetStats(Statistic* statistics, float* values, unsigned int*, int) const
{
	statistics[0] = STATISTIC_FUEL;
	values[0] = GetFuelRatio();
}

// Passengers

bool AUnitHelicopter::AddPassenger(const TManagedPtr<AUnitProxy>& proxy)
{
	AUnit* unit = AUnit::GetUnitFromProxy(proxy);
	if (!unit || m_aPassengers.GetNumElements() >= m_iMaxPassengers)
		return false;
	m_aPassengers.Push(proxy);
	if (unit->IsVisitor() && !unit->IsUnitDead())
	{
		auto& visitor = static_cast<AVisibleUnit&>(*unit);
		visitor.SetVisible(false);
		visitor.SetMovement(false);
		visitor.GetSteer().Command_DisconnectFromRoadNetwork();
	}
	return true;
}

void AUnitHelicopter::RemovePassenger(const TManagedPtr<AUnitProxy>& proxy)
{
	int index = 0;
	while (index < m_aPassengers.GetNumElements() && m_aPassengers[index].Get() != proxy.Get())
		++index;
	if (index < m_aPassengers.GetNumElements())
		m_aPassengers.RemoveAt(index);
}

void AUnitHelicopter::UpdatePassengers() const
{
	TVector3 position = m_pSteer->GetPosition();
	for (int i = 0; i < m_aPassengers.GetNumElements(); ++i)
	{
		AUnit* unit = AUnit::GetUnitFromProxy(m_aPassengers[i]);
		if (unit && unit->IsVisitor())
			unit->GetSteer().SetPosition(position);
	}
}

void AUnitHelicopter::DestroyAllPassengers()
{
	while (m_aPassengers.GetNumElements() != 0)
	{
		AUnit* unit = AUnit::GetUnitFromProxy(m_aPassengers[0]);
		RemovePassenger(m_aPassengers[0]);
		if (unit)
			unit->UnitExitPark();
	}
}

const TManagedPtr<AUnitProxy>& AUnitHelicopter::GetPassenger(int index) const
{
	return m_aPassengers[index];
}

int AUnitHelicopter::GetPassengerCount() const
{
	return m_aPassengers.GetNumElements();
}

int AUnitHelicopter::GetMaxPassengerCount() const
{
	return m_iMaxPassengers;
}

// Weather

bool AUnitHelicopter::OnWeatherChangedHandler(AUnitHelicopter* helicopter, AWeatherManager* weather,
                                              AWeatherManager::AWeatherChangedEvent* event)
{
	return helicopter->OnWeatherChanged(weather, event);
}

bool AUnitHelicopter::OnWeatherChanged(AWeatherManager*, AWeatherManager::AWeatherChangedEvent* event)
{
	const AWeatherManager::WEATHERTYPE weather = event->m_eWeather;
	const bool isBad = weather == AWeatherManager::WEATHER_LIGHT_RAIN ||
	                   weather == AWeatherManager::WEATHER_HEAVY_RAIN || weather == AWeatherManager::WEATHER_TORNADO;
	m_pSteer->SetSpeedModifier(isBad ? AConstants::GetFloatConstant(AConstantTypes::HelicopterBadWeatherSpeedMultiplier)
	                                 : 1.0f);
	m_bHotWeather = weather == AWeatherManager::WEATHER_HEAT;
	return true;
}

void AUnitHelicopter::UpdateWeatherFeatures()
{
	AWeatherManager& weather = *AParkManager::GetWeatherManager();
	AWeatherManager::AWeatherChangedEvent event = {weather.GetCurrentWeather(), weather.GetCurrentTemperature()};
	OnWeatherChanged(&weather, &event);
}

// What one sees and hears

void AUnitHelicopter::SetRender(bool isOn)
{
	AVisibleUnit::SetRender(isOn);
	if (!isOn)
	{
		if (m_pLensFlares)
			m_pLensFlares->FadeOut(2.0f);
		m_pLensFlares = nullptr;
		return;
	}
	if (!GetAnimatableObject())
		return;
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	if (weather != AWeatherManager::WEATHER_LIGHT_RAIN && weather != AWeatherManager::WEATHER_HEAVY_RAIN)
	{
		if (m_pLensFlares)
			m_pLensFlares->FadeOut(5.0f);
		m_pLensFlares = nullptr;
		return;
	}
	if (m_pLensFlares)
		return;
	m_pLensFlares = jpog::CreateLocatorLensFlares();
	if (!m_pLensFlares)
		return;
	m_pLensFlares->SetPosition(m_pSteer->GetPosition());
	m_pLensFlares->AttachToUnit(*this);
	m_pLensFlares->FadeIn(5.0f);
}

void AUnitHelicopter::SetInCopterView(bool isOn)
{
	if (isOn)
	{
		StopChannel(m_iOutsideSound);
		m_iInsideSound = GetSounds().PlaySound(SOUND_INSIDE, 0, 1.0f);
	}
	else
	{
		StopChannel(m_iInsideSound);
		m_iOutsideSound = PlayOutsideSound(*m_pSteer);
	}
	m_bInCopterView = isOn;
}

void AUnitHelicopter::ShowPlayerCost(int cost)
{
	AParkManager::GetPlayerInfo()->AddMoneyChange(m_pSteer->GetPosition(), -cost, false);
}

void AUnitHelicopter::Imp_UpdateAesthetics(float time)
{
	if (m_iOutsideSound >= 0 || m_iInsideSound >= 0)
	{
		ASoundManager& sounds = GetSounds();
		float unused = 0.0f;
		float rotorSpeed = 0.0f;
		GetCopterSteer().GetAestheticData(unused, unused, unused, rotorSpeed);
		const float pitch =
		    Interpolate(AConstants::GetFloatConstant(AConstantTypes::HelicopterPitchAtIdle), rotorSpeed);
		const float volume =
		    Interpolate(AConstants::GetFloatConstant(AConstantTypes::HelicopterVolumeAtIdle), rotorSpeed);
		if (m_iOutsideSound >= 0)
		{
			sounds.SetPosition(m_iOutsideSound, m_pSteer->GetPosition());
			sounds.SetVelocity(m_iOutsideSound, m_pSteer->GetVelocity());
			sounds.SetPitch(m_iOutsideSound, pitch);
			sounds.SetVolume(m_iOutsideSound, volume);
		}
		if (m_iInsideSound >= 0)
		{
			sounds.SetPitch(m_iInsideSound, pitch);
			sounds.SetVolume(m_iInsideSound, volume);
		}
	}
	UpdateVisuals(time);
	AVisibleUnit::Imp_UpdateAesthetics(time);
}

// Tilts the model with its movement and lets it sway in the wind. It hangs below the rotor, which stays in place.
void AUnitHelicopter::UpdateVisuals(float time)
{
	AHelicopterSteer& steer = GetCopterSteer();
	float yaw = 0.0f;
	float pitch = 0.0f;
	float roll = 0.0f;
	float rotorSpeed = 0.0f;
	steer.GetAestheticData(yaw, pitch, roll, rotorSpeed);
	yaw *= 0.0f; // as in the original
	pitch *= TMath::PI / 9.0f;
	roll *= TMath::PI / 7.0f;
	const TVector3 facing = steer.GetFacingDir();
	GetAnimatableObject()->SetVisible(true);

	AWeatherManager& weather = *AParkManager::GetWeatherManager();
	switch (weather.GetCurrentWeather())
	{
	case AWeatherManager::WEATHER_LIGHT_RAIN:
		m_vNoiseSpeed = TVector2(30.0f, 30.0f);
		m_vSwaySize = TVector2(TMath::PI / 30.0f, 0.5f);
		break;
	case AWeatherManager::WEATHER_HEAVY_RAIN:
		m_vNoiseSpeed = TVector2(50.0f, 50.0f);
		m_vSwaySize = TVector2(TMath::PI / 20.0f, 0.7f);
		break;
	case AWeatherManager::WEATHER_TORNADO:
		m_vNoiseSpeed = TVector2(40.0f, 30.0f);
		m_vSwaySize = TVector2(TMath::PI / 5.0f, 1.0f);
		break;
	case AWeatherManager::WEATHER_HEAT:
		m_vNoiseSpeed = TVector2(20.0f, 20.0f);
		m_vSwaySize = TVector2(TMath::PI / 40.0f, 0.1f);
		break;
	default:
		m_vNoiseSpeed = TVector2(20.0f, 20.0f);
		m_vSwaySize = TVector2(TMath::PI / 15.0f, 1.0f);
		break;
	}

	TVector3 position = steer.GetPosition();
	const float wind = std::min(weather.GetWindMagAtPos(position.x, position.z), steer.GetSwayModifier());
	const float speed = std::clamp(steer.GetVelocity().Magnitude(), 1.0f, 1.5f);
	APerlinNoise& noise = jpog::GetNoiseTexture();
	m_vSway.x = noise.GetCurSectionTextureValue(m_vNoisePosition.x, 0.0f) - 0.5f;
	m_vSway.y = noise.GetCurSectionTextureValue(0.0f, m_vNoisePosition.y) - 0.5f;
	m_vSway.Multiply(m_vSwaySize * (wind * speed));
	m_vNoisePosition.Add(m_vNoiseSpeed * time);
	roll += m_vSway.x;
	if (m_bInCopterView) // the view stays level
	{
		yaw *= 0.0f;
		pitch *= 0.0f;
		roll *= 0.0f;
	}

	const float heading = GetHeading(facing);
	TQuaternion rotation;
	rotation.SetFromEulerRollPitchYaw(-pitch, heading + yaw, 0.0f);
	// The axes of the models are not those of the park: this half turn makes y out of -z.
	const float halfRoot = static_cast<float>(std::sqrt(2.0)) / 2.0f;
	const TQuaternion modelAxes(0.0f, halfRoot, -halfRoot, 0.0f);
	rotation *= modelAxes;
	TVector3 forward;
	TQuaternion::RotateVector(forward, rotation, TQuaternion::VEC3_ZERO_ROTATION);
	rotation.RotateAroundAxis(forward, roll);
	GetAnimatableObject()->SetQuatDirect(rotation);

	// Puts the model where it is, and then moves it until the rotor is where it was without any tilt.
	position = steer.GetPosition();
	GetAnimatableObject()->SetTranslateDirect(position);
	GetAnimatableObject()->SetRender(true, false);
	TVector3 rotor;
	GetAnimatableObject()->GetLocatorSet()->GetLocator(m_scoRotorLocatorName)->GetTranslate(rotor);
	TQuaternion level;
	level.SetFromEulerRollPitchYaw(0.0f, heading, 0.0f);
	TVector3 offset;
	TQuaternion::RotateVector(offset, level, m_vRotorOffset);
	TVector3 result = (position + offset) + (position - rotor);
	result.y += m_vSway.y;
	GetAnimatableObject()->SetTranslateDirect(result);
}

#include "game/AUnitVehicle.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationRef.h"
#include "game/AAttachedTransform.h"
#include "game/AConstants.h"
#include "game/ADefaultState.h"
#include "game/AFireParticles.h"
#include "game/AGUIGameHUD.h"
#include "game/ALensFlareLocatorParticles.h"
#include "game/ALocator.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/ARootStateController.h"
#include "game/ASafariSteer.h"
#include "game/ASaveData.h"
#include "game/ASmokeParticles.h"
#include "game/ASoundManager.h"
#include "game/ASplashParticles.h"
#include "game/ASteerTraits.h"
#include "game/ATreeManager.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AVisRideComponent.h"
#include "game/AVisSafariComponent.h"
#include "game/AWeatherManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/Truncation.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector3;

using Library = AAnimParticleLibrary;

// ?m_sClass@AUnitVehicle@@2VTClass@Toshi@@A
JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnitVehicle, AUnitStaff, 0x20001)
JPOG_DEFINE_CREATE_FUNCTIONS(AUnitVehicle)

AUnitOrders* AUnitVehicle::ms_poUnitOrders;

float AUnitVehicle::m_fGripLossDirtEmitTolerance = 0.2f;
float AUnitVehicle::m_fGripLossDirtTimeDelta = 0.5f;
float AUnitVehicle::m_fWaterSplashEmitTimeDelta = 0.25f;
float AUnitVehicle::m_fEngineStartSoundLength = 1.0f;
float AUnitVehicle::m_fMinHornBeepDelta = 0.1f;
float AUnitVehicle::m_fRockAnimTime = 5.0f;
float AUnitVehicle::sm_fUserControlledPitchModifier = 0.25f;
float AUnitVehicle::sm_fAIControlledPitchModifier = 0.5f;
float AUnitVehicle::sm_fMinBreakDownCalcTime = 5.0f;
float AUnitVehicle::sm_fMinDustEmitDelta = 0.5f;
float AUnitVehicle::sm_fMinWaterEmitDelta = 0.2f;

namespace
{

constexpr int SOUND_CANT_DRIVE = 0xB;
constexpr int SOUND_SPLASH = 0xA6;
constexpr int SOUND_SPLASH_2 = 0xA9;
constexpr int SOUND_BATTERY_EMPTY = 0x26F;
constexpr int SOUND_HORN = 0x2C3;
constexpr int SOUND_CRASH = 0x2C4;
constexpr int SOUND_ENGINE = 0x2C5;
constexpr int SOUND_EXPLOSION = 0x2D6;
constexpr int NO_CHANNEL = -1;

constexpr int EVENT_BATTERY_EMPTY = 0x1F;
constexpr int EVENT_ATTACKED_BY_CARNIVORE = 0x20;
constexpr int EVENT_ATTACKED = 0x21;
constexpr int EVENT_DESTROYED_BY_CARNIVORE = 0x22;
constexpr int EVENT_DESTROYED = 0x23;
constexpr int EVENT_BROKEN_DOWN = 0x24;

constexpr int TEXT_BATTERY_EMPTY = 0x2448;
constexpr int TEXT_DESTROYED = 0x2449;

constexpr float FULL_HEALTH = 100.0f;
constexpr float BATTERY_LIFE = 300.0f;
constexpr float SECONDS_BETWEEN_MAILS = 20.0f;

constexpr float GRAVITY = 24.8f;
constexpr float MAX_WHEEL_OFFSET = 0.1f;
constexpr float WHEEL_OFFSET_CHANGE = 0.4f;
constexpr float STEERING_CHANGE = 0.3f;
constexpr float WHEEL_TURN_SPEED = 2.0f;
constexpr float INVERSE_LENGTH = 0.25f;
constexpr float INVERSE_WIDTH = 0.33333334f;

constexpr unsigned char FULL_ALPHA = 0x80;

float Abs(float value)
{
	return static_cast<float>(std::fabs(static_cast<double>(value)));
}

// A height that something moves towards or away from another one.
void MoveApart(float& a, float& b)
{
	const float height = -((-a + b) * 0.1f) + a;
	b = -(0.1f * (-b + height)) + b;
	a = height;
}

} // namespace

void AUnitVehicle::InitialiseStatic()
{
	StaticGetOrders();
}

void AUnitVehicle::DeinitialiseStatic()
{
}

AUnitVehicle::AUnitVehicle()
    : m_ucFlags(0), m_fStateDuration(0.0f), m_eExplodeState(EXPLODE_NONE), m_fSmokeIntensity(0.0f),
      m_fFireIntensity(0.0f), m_fSkinTransition(0.0f), m_fWheelWobble(0.0f), m_fHealth(FULL_HEALTH),
      m_bUserControlAllowed(true), m_apWheelLocators(), m_apWheels(), m_fWheelTurn(0.0f), m_apWheelParticles(),
      m_iDoorSignal(3), m_pSmoke(nullptr), m_pSmoulder(nullptr), m_pFire(nullptr), m_aiUnusedF8(), m_pLights(nullptr),
      m_fBatteryLife(BATTERY_LIFE), m_pOwnerComponent(nullptr), m_fHornTime(m_fMinHornBeepDelta),
      m_fMinHornTime(m_fMinHornBeepDelta), m_iNumFireParticles(0), m_iNumSmokeParticles(0), m_iNumSmoulderParticles(0),
      m_eInactiveReason(REASON_NONE), m_eEngineSound(ENGINE_OFF), m_fEngineSoundTime(0.0f),
      m_iEngineChannel(NO_CHANNEL), m_fEnginePitch(0.0f), m_bWasUserControlled(false), m_bTRexAttacked(false),
      m_bInWater(false), m_fMailTime(0.0f), m_fRockTime(0.0f), m_fBreakDownTime(0.0f), m_aoTyres(), m_afWheelOffsets(),
      m_fSteeringAngle(0.0f), m_fDustTime(0.0f), m_fWaterTime(0.0f), m_pDustSetting(nullptr), m_pSplashSetting(nullptr)
{
	std::fill(std::begin(m_aeWheelEffects), std::end(m_aeWheelEffects), EFFECT_NONE);
}

AUnitVehicle::~AUnitVehicle()
{
	for (AVisibleUnit* wheel : m_apWheels)
		if (wheel)
			wheel->UnitExitPark();
	StopFire();
}

ASafariSteer& AUnitVehicle::GetSafariSteer() const
{
	return *static_cast<ASafariSteer*>(m_pSteer);
}

TVector3 AUnitVehicle::GetSteerPosition() const
{
	return m_pSteer->GetPosition();
}

TClass& AUnitVehicle::GetSteerClass() const
{
	return ASafariSteer::m_sClass;
}

bool AUnitVehicle::OnCreate()
{
	AUnitStaff::OnCreate();
	AAnimatableObject& object = *GetAnimatableObject();
	TVector3 position = GetSteerPosition();
	const auto findLocator = [&object](const char* name) { return object.GetLocatorSet()->GetLocator(TCString(name)); };
	m_apWheelLocators[FRONT_LEFT] = findLocator("PointFL");
	m_apWheelLocators[FRONT_RIGHT] = findLocator("PointFR");
	m_apWheelLocators[REAR_RIGHT] = findLocator("PointRR");
	m_apWheelLocators[REAR_LEFT] = findLocator("PointRL");
	for (int i = 0; i < NUM_WHEELS; ++i)
	{
		m_apWheels[i] = LoadWheel(position);
		m_apWheels[i]->SetVisible(true);
		m_apWheels[i]->GetAnimatableObject()->AttachToUnit(&object, m_apWheelLocators[i], nullptr);
	}
	object.SetVisible(true);
	object.SetTranslateDirect(GetSteerPosition());
	object.SetQuatDirect(TQuaternion::IDENTITY);
	object.SetUpdateModel(false);

	AUnitFactoryUnitType& type = *GetTypeInfo();
	if (!type.GetUnitAttribute(m_iNumFireParticles, "NumFireParticles", "UnitSpecific"))
		m_iNumFireParticles = 30;
	if (!type.GetUnitAttribute(m_iNumSmokeParticles, "NumSmokeParticles", "UnitSpecific"))
		m_iNumSmokeParticles = 40;
	type.GetUnitAttribute(m_iNumSmoulderParticles, "NumSmoulderParticles", "UnitSpecific");
	m_iNumSmoulderParticles = 20; // whatever the file has
	ResetJeep();
	RepairJeep();
	m_pDustSetting = jpog::FindParticleSetting("Jeep_Dust");
	m_pSplashSetting = jpog::FindParticleSetting("Medium_Splash");
	return true;
}

void AUnitVehicle::OnDestroy()
{
	if (m_pLights)
	{
		jpog::StopParticles(m_pLights);
		m_pLights = nullptr;
	}
	AUnitStaff::OnDestroy();
}

AVisibleUnit* AUnitVehicle::LoadWheel(TVector3& position)
{
	return static_cast<AVisibleUnit*>(
	    AUnitManager::GetUnitManager()->CreateUnit("wheel", position, TVector3::VEC_POSX));
}

// Saving

bool AUnitVehicle::IsSerialiseable()
{
	return true;
}

bool AUnitVehicle::Serialise(ASaveData& data)
{
	AUnitStaff::Serialise(data);
	data.PutValue("Flags", m_ucFlags);
	data.PutValue("State_Duration", m_fStateDuration);
	data.PutValue("Explode_State", m_eExplodeState);
	data.PutValue("Smoke_intensity", m_fSmokeIntensity);
	data.PutValue("Fire_intensity", m_fFireIntensity);
	data.PutValue("Wheel_wobble", m_fWheelWobble);
	data.PutValue("Health", m_fHealth);
	data.PutValue("Wheel_turn", m_fWheelTurn);
	data.PutValue("Door_signal", m_iDoorSignal);
	data.PutValue("AllowDriveButton", m_bUserControlAllowed);
	data.PutValue("SkinTransition", m_fSkinTransition);
	SerialiseSteeringObject(data);
	return true;
}

bool AUnitVehicle::Deserialise(ASaveData& data)
{
	AUnitStaff::Deserialise(data);
	data.GetValue("Flags", m_ucFlags);
	data.GetValue("State_Duration", m_fStateDuration);
	data.GetValue("Explode_State", m_eExplodeState);
	data.GetValue("Smoke_intensity", m_fSmokeIntensity);
	data.GetValue("Fire_intensity", m_fFireIntensity);
	data.GetValue("Wheel_wobble", m_fWheelWobble);
	data.GetValue("Health", m_fHealth);
	data.GetValue("Wheel_turn", m_fWheelTurn);
	data.GetValue("Door_signal", m_iDoorSignal);
	if (!data.IsASCII() || data.IsLabelValid("AllowDriveButton"))
		data.GetValue("AllowDriveButton", m_bUserControlAllowed);
	const unsigned int version = data.GetClassVersionMajor(m_sClass);
	if (version > 2 || (version == 2 && data.GetClassVersionMinor(m_sClass) > 0))
		data.GetValue("SkinTransition", m_fSkinTransition);
	DeserialiseSteeringObject(data);
	ResetTyres();
	return true;
}

void AUnitVehicle::PostDeserialiseLink()
{
	if (m_eExplodeState >= EXPLODE_BURNS && m_eExplodeState <= EXPLODE_REMOVE_WHOLE)
		PlayModelAnimation("Dent_Lp", -1.0f);
}

// Its condition

void AUnitVehicle::ResetTyres()
{
	const float height = GetSteerPosition().y;
	m_fSteeringAngle = 0.0f;
	for (TyreInfo& tyre : m_aoTyres)
		tyre = {true, 0.0f, height, height};
	std::fill(std::begin(m_afWheelOffsets), std::end(m_afWheelOffsets), 0.0f);
}

void AUnitVehicle::ResetJeep()
{
	m_eExplodeState = EXPLODE_NONE;
	m_ucFlags &= 0xC7;
	m_fBatteryLife = BATTERY_LIFE;
	m_bWasUserControlled = false;
	m_eInactiveReason = REASON_NONE;
	m_bTRexAttacked = false;
	ResetTyres();
	if (AAnimatableObject* object = GetAnimatableObject())
	{
		const OBJECT_ANIM_STATES state = jpog::FindAnimState("vhc");
		object->StopAllUserAnimations(false);
		PlayModelAnimation("Drive_lp", AAnimationRef::DEFAULT_ANIM_LOOP);
		object->StopAnimExplicitInstant(state, "Dent_Lp");
		object->SetLockLastPose(state, "Drive_lp", true);
		object->SetLockLastPose(state, "Dent_Lp", true);
		SetMaterial(0, -1);
		SetMaterialAlpha(FULL_ALPHA, 0);
	}
	GetSafariSteer().ResetFuel();
	StopFire();
	CleanupBreakDownAesthetics();
}

void AUnitVehicle::RepairJeep()
{
	m_fWheelWobble = 0.0f;
	m_fHealth = FULL_HEALTH;
}

void AUnitVehicle::SetFullHealth()
{
	m_fHealth = FULL_HEALTH;
}

void AUnitVehicle::ResetBatteryLife()
{
	m_fBatteryLife = BATTERY_LIFE;
}

const float& AUnitVehicle::GetUnitHealth()
{
	return m_fHealth;
}

float AUnitVehicle::GetNormalisedHealth()
{
	return m_fHealth * 0.01f;
}

float AUnitVehicle::GetNormalisedFuelLeft()
{
	return GetSafariSteer().GetNormalisedFuelLeft();
}

bool AUnitVehicle::IsUnitDead() const
{
	return m_fHealth <= 0.0f;
}

float AUnitVehicle::GetVisibility() const
{
	return AConstants::GetFloatConstant(AConstantTypes::VehicleVisibility);
}

float AUnitVehicle::GetAnalyserScore()
{
	return static_cast<AVisComponent*>(m_pOwnerComponent)->GetServiceQuality();
}

bool AUnitVehicle::IsUnitBegingRescuedByVehicle(AUnit* unit)
{
	return static_cast<AVisRideComponent*>(m_pOwnerComponent)->IsUnitRescued(static_cast<AVisibleUnit*>(unit));
}

AUnitComponent* AUnitVehicle::GetOwnerComponent()
{
	return m_pOwnerComponent;
}

void AUnitVehicle::SetOwnerComponent(AUnitComponent* component)
{
	m_pOwnerComponent = component;
}

ALocator* AUnitVehicle::GetVisitorAttachPoint()
{
	return m_apWheelLocators[FRONT_RIGHT];
}

int AUnitVehicle::GetInactiveReason()
{
	return m_eInactiveReason;
}

bool AUnitVehicle::IsJeepInactive()
{
	return !GetSafariSteer().HasFuelLeft() || m_eExplodeState != EXPLODE_NONE;
}

bool AUnitVehicle::FinishedBurning()
{
	return m_eExplodeState == EXPLODE_NONE || m_eExplodeState == EXPLODE_FINISHED;
}

bool AUnitVehicle::HasBeenRemoved()
{
	return IsFlag(FLAG_REMOVED);
}

bool AUnitVehicle::IsAtDepot()
{
	return true;
}

bool AUnitVehicle::IsUnitInBuilding()
{
	return GetSafariSteer().IsRideComplete();
}

void AUnitVehicle::SetState_TRexAttack()
{
	m_bTRexAttacked = true;
}

void AUnitVehicle::RemoveFlag(unsigned char flag)
{
	m_ucFlags &= static_cast<unsigned char>(~flag);
}

bool AUnitVehicle::IsFlag(unsigned char flag)
{
	return (m_ucFlags & flag) == flag;
}

void AUnitVehicle::SetFlag(unsigned char flag)
{
	m_ucFlags |= flag;
}

void AUnitVehicle::ResetMinMailSpamTime()
{
	m_fMailTime = SECONDS_BETWEEN_MAILS;
}

bool AUnitVehicle::HasMinMailSpamTimeElapsed()
{
	return m_fMailTime <= 0.0f;
}

void AUnitVehicle::HurtUnit(float amount, UnitHurtType, AUnit* attacker)
{
	if (HasBeenRemoved() || m_fHealth <= 0.0f)
		return;
	m_fHealth = amount < 0.0f || m_fHealth <= amount ? 0.0f : m_fHealth + -amount;
	const bool isDinosaur = attacker && attacker->IsDinosaur();
	const auto isCarnivore = [attacker] { return static_cast<AUnitDinosaur*>(attacker)->IsCarnivore(); };
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	if (m_fHealth > 0.0f)
	{
		if (!attacker)
			return;
		if (HasMinMailSpamTimeElapsed() && isDinosaur)
		{
			ResetMinMailSpamTime();
			GetSafariSteer().SetFleeState();
			const PPropertyValue dinosaurName(attacker->GetTypeInfo()->GetScreenName());
			const PPropertyValue depotName(GetDepot()->GetScreenName());
			events.AddUnitEvent(isCarnivore() ? EVENT_ATTACKED_BY_CARNIVORE : EVENT_ATTACKED, jpog::GetUnitProxy(*this),
			                    depotName, dinosaurName);
		}
		ASoundManager::GetInstance()->PlaySound3D(SOUND_CRASH, GetSteerPosition());
		return;
	}

	ExplodeJeep();
	if (!isDinosaur)
		return;
	const PPropertyValue depotNumber(GetDepot()->GetUnitCountIdentifier());
	const PPropertyValue dinosaurName(attacker->GetTypeInfo()->GetScreenName());
	events.AddUnitEvent(isCarnivore() ? EVENT_DESTROYED_BY_CARNIVORE : EVENT_DESTROYED, jpog::GetUnitProxy(*this),
	                    depotNumber, depotNumber, dinosaurName);
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_STAFF_FATALITIES_COUNT, 1.0f);
}

void AUnitVehicle::SetInactiveReason(InactiveReason reason)
{
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	if (reason == REASON_BROKEN_DOWN && m_eInactiveReason != REASON_BROKEN_DOWN)
	{
		AUnit& depot = *GetDepot();
		events.AddUnitEvent(EVENT_BROKEN_DOWN, jpog::GetUnitProxy(*this),
		                    PPropertyValue(depot.GetTypeInfo()->GetScreenName()),
		                    PPropertyValue(depot.GetUnitCountIdentifier()));
	}
	else if (reason == REASON_NO_FUEL && m_eInactiveReason != REASON_NO_FUEL)
	{
		events.AddUnitEvent(EVENT_BATTERY_EMPTY, jpog::GetUnitProxy(*this),
		                    PPropertyValue(GetTypeInfo()->GetScreenName()));
		SetFlag(FLAG_REMOVED);
		m_fHealth = 0.0f;
		if (UserHasControl() && GetSafariSteer().IsFlagSet(ASafariSteer::FLAG_USER_MAY_CONTROL))
			ASoundManager::GetInstance()->PlaySound(SOUND_BATTERY_EMPTY);
	}
	m_eInactiveReason = reason;
}

void AUnitVehicle::BreakDown()
{
	SetInactiveReason(REASON_BROKEN_DOWN);
	GetSafariSteer().StopSteer();
	StartBreakDownAesthetics();
}

// Only while visitors are on their way in bad weather.
void AUnitVehicle::UpdateBreakDownProbability(float time)
{
	if (IsJeepInactive() || m_eInactiveReason != REASON_NONE ||
	    !GetSafariSteer().IsSteerState(ASafariSteer::STATE_RIDE) || jpog::IsMissionRunning())
		return;
	m_fBreakDownTime = m_fBreakDownTime + time;
	if (m_fBreakDownTime <= sm_fMinBreakDownCalcTime)
		return;
	m_fBreakDownTime = 0.0f;
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	if (weather != AWeatherManager::WEATHER_HEAT && weather != AWeatherManager::WEATHER_HEAVY_RAIN)
		return;
	const int probability = AConstants::GetIntConstant(AConstantTypes::JeepBreakdownProbabilty);
	static const int s_iBreaksDown = probability / 2;
	if (jpog::GetGameRandom().GetInt(0, probability) == s_iBreaksDown)
		BreakDown();
}

void AUnitVehicle::StartBreakDownAesthetics()
{
}

void AUnitVehicle::CleanupBreakDownAesthetics()
{
}

// The end

void AUnitVehicle::MakeJeepExplode()
{
	ExplodeJeep();
}

void AUnitVehicle::ExplodeJeep()
{
	if (m_eExplodeState != EXPLODE_NONE)
		return;
	ASafariSteer& steer = GetSafariSteer();
	steer.ThrowEvent_JeepDestroyed();
	steer.SetUserControlled(false);
	SetFlag(FLAG_EXPLODING);
	m_eExplodeState = EXPLODE_START;
	steer.Command_SetUserControl(false);
	steer.StopSteer();
	m_fSmokeIntensity = 0.0f;
	m_fFireIntensity = 0.0f;
	m_fHealth = 0.0f;
	SetInactiveReason(REASON_DESTROYED);
	SoundState_StopEngine();
	ARootState& state = jpog::GetRootStateController().GetCurrentGameState();
	if (jpog::IsInSafariGame(state, *this))
		state.ReturnToState(ADefaultState::m_sClass);
}

void AUnitVehicle::ActivateJeepRemoveState()
{
	m_eExplodeState = m_eExplodeState == EXPLODE_NONE ? EXPLODE_REMOVE_WHOLE : EXPLODE_REMOVE;
}

bool AUnitVehicle::DoNextState(float time, float duration, signed char next)
{
	const float total = m_fStateDuration + time;
	const bool isOver = total > duration;
	if (isOver)
		m_eExplodeState = next;
	m_fStateDuration = isOver ? 0.0f : total;
	return isOver;
}

void AUnitVehicle::UpdateExplodeState(float time)
{
	switch (m_eExplodeState)
	{
	case EXPLODE_START:
		DoNextState(time, 0.0f, EXPLODE_BANG);
		break;
	case EXPLODE_BANG:
		PlayExplodeAnimation();
		PlaySound_Explosion();
		m_fSkinTransition = 0.0f;
		SetMaterial(1, 0);
		CreateFireParticles();
		DoNextState(time, 0.0f, EXPLODE_BURNS);
		break;
	case EXPLODE_BURNS:
		DoSkinTransition(time);
		DoNextState(time, 3.0f, EXPLODE_SMOULDERS);
		break;
	case EXPLODE_SMOULDERS:
		DoSkinTransition(time);
		DoNextState(time, 1.0f, EXPLODE_ENDS);
		break;
	case EXPLODE_ENDS:
		StopFire();
		DoSkinTransition(time);
		DoNextState(time, 0.0f, EXPLODE_FINISHED);
		break;
	case EXPLODE_FINISHED:
		DoSkinTransition(time);
		SetFlag(FLAG_REMOVED);
		m_fHealth = 0.0f;
		break;
	case EXPLODE_REMOVE:
		DoSkinTransition(time);
		DoNextState(time, 0.0f, EXPLODE_REMOVE_WHOLE);
		break;
	case EXPLODE_REMOVED:
		DoSkinTransition(time);
		break;
	case EXPLODE_REMOVE_WHOLE:
	{
		DoSkinTransition(time);
		SetFlag(FLAG_BURNT);
		TVector3 position = GetSteerPosition();
		GetSteerPointer()->SetPosition(position);
		DoNextState(time, 8.0f, EXPLODE_REMOVED);
		break;
	}
	default:
		break;
	}
}

// All stages of the model's and the wheels' pictures.
void AUnitVehicle::SetMaterial(signed char material, signed char nextMaterial)
{
	GetAnimatableObject()->SetMaterialBlend(material, nextMaterial, -1, -1);
	for (AVisibleUnit* wheel : m_apWheels)
		wheel->GetAnimatableObject()->SetMaterialBlend(material, nextMaterial, -1, -1);
}

void AUnitVehicle::SetMaterialAlpha(unsigned char alpha0, unsigned char alpha1)
{
	GetAnimatableObject()->SetMaterialBlendAlpha(alpha0, alpha1, 0, 0);
	for (AVisibleUnit* wheel : m_apWheels)
		wheel->GetAnimatableObject()->SetMaterialBlendAlpha(alpha0, alpha1, 0, 0);
}

void AUnitVehicle::DoSkinTransition(float time)
{
	if (m_fSkinTransition >= 1.0f)
	{
		SetMaterial(1, -1);
		SetMaterialAlpha(FULL_ALPHA, 0);
		return;
	}
	m_fSkinTransition = time + m_fSkinTransition;
	if (m_fSkinTransition >= 1.0f)
		m_fSkinTransition = 1.0f;
	SetMaterialAlpha(FULL_ALPHA, static_cast<unsigned char>(jpog::TruncateLow32((1.0f - m_fSkinTransition) * 128.0f)));
}

void AUnitVehicle::PlayModelAnimation(const char* name, float loop)
{
	GetAnimatableObject()->PlayAnimExplicit(jpog::FindAnimState("vhc"), TCString(name),
	                                        AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED, loop,
	                                        AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY,
	                                        AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                                        AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION,
	                                        AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
}

void AUnitVehicle::PlayExplodeAnimation()
{
	if (GetAnimatableObject()->IsAnimExplicitPlaying(jpog::FindAnimState("vhc"), "destroy", false))
		return;
	SetFlag(FLAG_DENTED);
	m_fRockTime = 0.0f;
	PlayModelAnimation("Dent_Lp", -1.0f);
	PlayModelAnimation("Rock_Lp", AAnimationRef::DEFAULT_ANIM_LOOP);
	PlaySound_Explosion();
}

// The player

void AUnitVehicle::AllowUserControl(bool isAllowed)
{
	m_bUserControlAllowed = isAllowed;
}

bool AUnitVehicle::IsUserControlAllowed() const
{
	return m_bUserControlAllowed;
}

bool AUnitVehicle::UserHasControl() const
{
	return GetSafariSteer().IsSteerState(ASafariSteer::STATE_USER_CONTROL);
}

bool AUnitVehicle::CmdRequestUserControl()
{
	GetSafariSteer().Command_SetUserControl(true);
	return true;
}

void AUnitVehicle::CmdRemoveUserControl()
{
	GetSafariSteer().Command_SetUserControl(false);
}

void AUnitVehicle::SetState_UserControlled()
{
	GetSafariSteer().SetUserControlled(true);
	GetSafariSteer().StartSteer();
	if (!m_bWasUserControlled)
	{
		GetSafariSteer().ResetFuel();
		m_bWasUserControlled = true;
	}
}

void AUnitVehicle::SignalGarageDoor(bool isOpen)
{
	auto* depot = static_cast<AVisibleUnit*>(GetDepot());
	static_cast<AVisSafariComponent*>(depot->GetComponent(AVisSafariComponent::m_sClass))->SetGarageDoorState(isOpen);
}

bool AUnitVehicle::BeepHorn()
{
	if (m_fHornTime < m_fMinHornTime || IsUnitDead())
		return false;
	PlaySound_Horn();
	m_fHornTime = 0.0f;
	m_fMinHornTime = jpog::GetGameRandom().GetFloat() * 0.1f + 0.1f;
	GetSafariSteer().SetFlag(ASafariSteer::FLAG_HORN);
	return true;
}

// Orders

AUnitOrders* AUnitVehicle::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AUnitVehicle::StaticGetOrders()
{
	if (!ms_poUnitOrders)
	{
		ms_poUnitOrders = new AUnitOrders(*AUnit::StaticGetOrders());
		InsertOrders();
	}
	return ms_poUnitOrders;
}

void AUnitVehicle::InsertOrders()
{
	const auto add =
	    [](int type, const char* name, int label, bool (AUnitVehicle::*isAllowed)(), bool (AUnitVehicle::*execute)())
	{
		AUnitOrder::Hack functions = {static_cast<AUnitOrder::Hack::Function>(isAllowed),
		                              static_cast<AUnitOrder::Hack::Function>(execute)};
		ms_poUnitOrders->AddOrder(static_cast<AUnitOrder::Type>(type), Toshi::TSystem::GetCStringPool()->Get(name),
		                          Toshi::TSystem::GetLocale()->Get(label), Toshi::TSystem::GetLocale()->Get(label + 1),
		                          functions);
	};
	add(0x20, "Order_DriveControlOrder", 0x2C1B, &AUnitVehicle::IsOrderAllowed_DriveControlOrder,
	    &AUnitVehicle::ExecuteOrder_DriveControlOrder);
	add(0x23, "Order_JumpToSafariDepot", 0x2C1F, &AUnitVehicle::IsOrderAllowed_JumpToSafariDepot,
	    &AUnitVehicle::ExecuteOrder_JumpToSafariDepot);
}

bool AUnitVehicle::IsOrderAllowed_DriveControlOrder()
{
	return Imp_IsOrderAllowed_DriveControlOrder();
}

bool AUnitVehicle::ExecuteOrder_DriveControlOrder()
{
	return Imp_ExecuteOrder_DriveControlOrder();
}

bool AUnitVehicle::Imp_IsOrderAllowed_DriveControlOrder()
{
	return IsOrderAllowed_Move();
}

bool AUnitVehicle::Imp_ExecuteOrder_DriveControlOrder()
{
	return ExecuteOrder_Move();
}

// Only away from its depot.
bool AUnitVehicle::IsOrderAllowed_Move()
{
	if (m_eInactiveReason == REASON_DESTROYED)
		return false;
	return UserHasControl() ||
	       TVector3::DistanceSq(GetDepot()->GetSteerPointer()->GetPosition(), GetSteerPosition()) > 225.0f;
}

bool AUnitVehicle::ExecuteOrder_Move()
{
	if (!IsOrderAllowed_Move())
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_CANT_DRIVE);
		return false;
	}
	ARootStateController& states = jpog::GetRootStateController();
	if (IsJeepInactive() || HasBeenRemoved() || m_bTRexAttacked || !m_bUserControlAllowed)
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_CANT_DRIVE);
		const auto showHint = [&states](int text)
		{ states.GetCurrentHUDState().SetHintMessage(Toshi::TSystem::GetLocale()->Get(text), 10.0f); };
		if (m_eInactiveReason == REASON_NO_FUEL)
			showHint(TEXT_BATTERY_EMPTY);
		else if (HasBeenRemoved() || m_eExplodeState != EXPLODE_NONE)
			showHint(TEXT_DESTROYED);
		return false;
	}
	GetSafariSteer().StartSteer();
	ARootState* safari = jpog::CreateSafariGame(*this);
	ADefaultState::ChangeCameraOnActivate(false);
	states.ReturnToState(ADefaultState::m_sClass);
	states.GetCurrentGameState().TransferControl(safari);
	ADefaultState::ChangeCameraOnActivate(true);
	SetState_UserControlled();
	CleanupBreakDownAesthetics();
	return true;
}

bool AUnitVehicle::IsOrderAllowed_JumpToSafariDepot()
{
	return !jpog::IsMissionSafari(-1) && !jpog::IsMissionAction(-1);
}

bool AUnitVehicle::ExecuteOrder_JumpToSafariDepot()
{
	JumpToDepot();
	return true;
}

// Moving

void AUnitVehicle::Imp_UpdateAesthetics(float time)
{
	UpdateVisuals2(time);
	Sound_Update(time);
	UpdateBreakDownProbability(time);
	if (m_eExplodeState != EXPLODE_NONE)
		UpdateExplodeState(time);
	if (GetAnimatableObject()->IsRender())
	{
		DoDustEffect(time);
		DoWaterSplashEffect(time);
	}
	else
	{
		for (int wheel : {FRONT_LEFT, FRONT_RIGHT, REAR_RIGHT, REAR_LEFT})
			SetWheelEffect(wheel, EFFECT_NONE);
	}
	AUnitStaff::Imp_UpdateAesthetics(time);
	m_fMailTime = -time + m_fMailTime;
}

void AUnitVehicle::UpdateVisuals2(float time)
{
	const float step = time < 0.1f ? time : 0.1f;
	static constexpr int WHEELS[] = {FRONT_LEFT, FRONT_RIGHT, REAR_LEFT, REAR_RIGHT}; // by Tyre
	for (int tyre = 0; tyre < NUM_WHEELS; ++tyre)
	{
		TVector3 position;
		m_apWheelLocators[WHEELS[tyre]]->GetTranslate(position);
		UpdateTyre(m_aoTyres[tyre], position, step);
	}

	TyreInfo& frontLeft = m_aoTyres[TYRE_FRONT_LEFT];
	TyreInfo& frontRight = m_aoTyres[TYRE_FRONT_RIGHT];
	TyreInfo& rearLeft = m_aoTyres[TYRE_REAR_LEFT];
	TyreInfo& rearRight = m_aoTyres[TYRE_REAR_RIGHT];
	const float toDegrees = 180.0f / TMath::PI;
	const auto getRoll = [toDegrees](const TyreInfo& left, const TyreInfo& right)
	{ return TMath::ATan((-left.m_fHeight + right.m_fHeight) * INVERSE_WIDTH) * toDegrees; };
	const float frontRoll = getRoll(frontLeft, frontRight);
	const float rearRoll = getRoll(rearLeft, rearRight);
	if (Abs(-rearRoll + frontRoll) > 10.0f)
	{
		// It turns more, not less, as in the original.
		if (!frontRight.m_bOnGround && !frontLeft.m_bOnGround)
			MoveApart(frontLeft.m_fHeight, frontRight.m_fHeight);
		if (!rearRight.m_bOnGround && !rearLeft.m_bOnGround)
			MoveApart(rearLeft.m_fHeight, rearRight.m_fHeight);
	}
	ArrangeVehicle(frontLeft.m_fHeight, frontRight.m_fHeight, rearLeft.m_fHeight, rearRight.m_fHeight, step);
	if (Abs(GetSafariSteer().GetSpeed()) > TMath::FLOATEPSILON)
		CheckForTrees();
}

void AUnitVehicle::UpdateTyre(TyreInfo& tyre, const TVector3& position, const float& time)
{
	TVector3 ground = position;
	jpog::PutOnGround(ground);
	tyre.m_fGroundHeight = ground.y;
	if (tyre.m_bOnGround && position.y > ground.y)
		tyre.m_fSpeed = -position.y + ground.y;
	if (position.y < ground.y)
	{
		tyre.m_bOnGround = false;
		tyre.m_fHeight = time * tyre.m_fSpeed + tyre.m_fHeight;
		tyre.m_fSpeed = GRAVITY * time + tyre.m_fSpeed;
	}
	if (tyre.m_fHeight >= ground.y)
	{
		tyre.m_fHeight = ground.y;
		if (!tyre.m_bOnGround)
		{
			const float bounce = (-0.25f * tyre.m_fSpeed) * time;
			tyre.m_fSpeed = Abs(bounce) >= 0.1f ? bounce : 0.0f;
		}
	}
	tyre.m_bOnGround = Abs(tyre.m_fHeight + -ground.y) < 0.2f;
}

void AUnitVehicle::ArrangeVehicle(const float& frontLeft, const float& frontRight, const float& rearLeft,
                                  const float& rearRight, const float& time)
{
	ASteer& steer = *GetSteerPointer();
	const float frontRoll = TMath::ATan((-frontLeft + frontRight) * INVERSE_WIDTH);
	const float frontHeight = (frontLeft + frontRight) * 0.5f;
	const float rearRoll = TMath::ATan((-rearLeft + rearRight) * INVERSE_WIDTH);
	const float rearHeight = (rearLeft + rearRight) * 0.5f;
	const float pitch = TMath::ATan((rearHeight + -frontHeight) * INVERSE_LENGTH);
	TVector3 direction = steer.GetFacingDir();
	const auto heading =
	    static_cast<float>(std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z)));
	TQuaternion rotation;
	rotation.SetFromEulerRollPitchYaw(-pitch + TMath::HALF_PI, heading + TMath::PI, 0.0f);
	TQuaternion::RotateVector(direction, rotation, TQuaternion::VEC3_ZERO_ROTATION);
	rotation.RotateAroundAxis(direction, (frontRoll + rearRoll) * 0.5f);

	AAnimatableObject& object = *GetAnimatableObject();
	object.SetTranslateDirect(steer.GetPosition());
	object.SetQuatDirect(rotation);
	TVector3 position = steer.GetPosition();
	position.y = (frontHeight + rearHeight) * 0.5f;
	steer.SetPosition(position);

	TVector3 places[NUM_WHEELS];
	for (int wheel = 0; wheel < NUM_WHEELS; ++wheel)
		m_apWheelLocators[wheel]->GetTranslate(places[wheel]);
	for (int wheel = 0; wheel < NUM_WHEELS; ++wheel)
		m_apWheels[wheel]->SetPosition(places[wheel]);

	const float steering = steer.GetAngularVelocity() * 0.5f;
	m_fWheelTurn = (steer.GetSpeed() * WHEEL_TURN_SPEED) * time + m_fWheelTurn;
	TMath::NormaliseAngle(m_fWheelTurn);
	m_fSteeringAngle = TMath::LERP(m_fSteeringAngle, steering, STEERING_CHANGE);
	TQuaternion steered;
	steered.RotateAroundAxis(TVector3::VEC_POSZ, -m_fSteeringAngle);
	// The wheels on the left are the same model, turned round.
	TQuaternion leftTurn;
	leftTurn.RotateAroundAxis(TVector3::VEC_POSY, -m_fWheelTurn);
	TQuaternion rightTurn;
	rightTurn.RotateAroundAxis(TVector3::VEC_POSY, m_fWheelTurn);
	const auto placeWheel = [this](int wheel, int tyre, const TQuaternion& turn)
	{
		float& offset = m_afWheelOffsets[tyre];
		offset = TMath::LERP(offset, m_aoTyres[tyre].m_fSpeed, WHEEL_OFFSET_CHANGE);
		TMath::Clip(offset, -MAX_WHEEL_OFFSET, MAX_WHEEL_OFFSET);
		TMatrix44 matrix;
		matrix.SetFromQuaternion(turn);
		matrix.SetTranslate(0.0f, 0.0f, -offset);
		m_apWheels[wheel]->GetAnimatableObject()->AttachedTransform().Transform().SetMatrix(matrix);
	};
	placeWheel(REAR_LEFT, TYRE_REAR_LEFT, leftTurn);
	placeWheel(REAR_RIGHT, TYRE_REAR_RIGHT, rightTurn);
	placeWheel(FRONT_LEFT, TYRE_FRONT_LEFT, steered * leftTurn);
	placeWheel(FRONT_RIGHT, TYRE_FRONT_RIGHT, steered * rightTurn);
}

float AUnitVehicle::AngleBetweenVectors(TVector3 a, TVector3 b)
{
	a.Normalise();
	b.Normalise();
	return TMath::ACos(TVector3::DotProduct(a, b));
}

bool AUnitVehicle::AreFrontTyresOnGround()
{
	return m_aoTyres[TYRE_FRONT_LEFT].m_bOnGround && m_aoTyres[TYRE_FRONT_RIGHT].m_bOnGround;
}

bool AUnitVehicle::AreRearTyresOnGround()
{
	return m_aoTyres[TYRE_REAR_LEFT].m_bOnGround && m_aoTyres[TYRE_REAR_RIGHT].m_bOnGround;
}

void AUnitVehicle::CheckForTrees()
{
	const TVector3 position = GetSteerPosition();
	const unsigned int x = jpog::TruncateLow32(position.x);
	const unsigned int z = jpog::TruncateLow32(position.z);
	if (AParkManager::GetTerrain()->IsTree(x, z))
		AParkManager::GetTreeManager()->ApplyAnimation(x, z, ATreeManager::TREEANIMATION_UNIT, 0.3f, position,
		                                               GetSteerPointer()->GetFacingDir(), 1.5f);
}

// Its looks

void AUnitVehicle::SetRender(bool isRendered)
{
	AVisibleUnit::SetRender(isRendered);
	const auto endLights = [this](float seconds)
	{
		if (m_pLights)
			m_pLights->FadeOut(seconds);
		m_pLights = nullptr;
	};
	if (!isRendered)
	{
		endLights(2.0f);
		return;
	}
	if (!GetAnimatableObject())
		return;
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	const bool isRaining =
	    weather == AWeatherManager::WEATHER_LIGHT_RAIN || weather == AWeatherManager::WEATHER_HEAVY_RAIN;
	if (!isRaining || IsUnitDead() || m_eInactiveReason == REASON_NO_FUEL)
	{
		endLights(5.0f);
		return;
	}
	if (m_pLights)
		return;
	m_pLights = jpog::CreateLocatorLensFlares();
	if (!m_pLights)
		return;
	m_pLights->SetPosition(GetSteerPosition());
	m_pLights->AttachToUnit(*this);
	m_pLights->FadeIn(5.0f);
}

void AUnitVehicle::SetWheelEffect(int wheel, WheelEffect effect)
{
	StopParticles(m_apWheelParticles[wheel]);
	m_aeWheelEffects[wheel] = effect;
}

void AUnitVehicle::EndWheelEffects(WheelEffect effect)
{
	for (int wheel : {FRONT_LEFT, FRONT_RIGHT, REAR_LEFT, REAR_RIGHT})
		if (m_aeWheelEffects[wheel] == effect)
			SetWheelEffect(wheel, EFFECT_NONE);
}

void AUnitVehicle::ShowWheelEffect(int wheel, float magnitude)
{
	ASplashParticles*& particles = m_apWheelParticles[wheel];
	ALocator* locator = m_apWheelLocators[wheel];
	if (!particles)
		particles =
		    m_aeWheelEffects[wheel] == EFFECT_DUST ? CreateDustParticles(locator) : CreateWaterParticles(locator);
	SetParticleMag(particles, magnitude);
}

float AUnitVehicle::GetEffectMagnitude(float speed) const
{
	static const float s_fSpeedToShare = 1.0f / m_pSteer->GetTraits().m_fMaxSpeed;
	float magnitude = speed * s_fSpeedToShare + 0.3f;
	TMath::Clip(magnitude, 0.0f, 1.0f);
	return magnitude;
}

void AUnitVehicle::DoDustEffect(float time)
{
	m_fDustTime = m_fDustTime + time;
	const float speed = Abs(GetSteerPointer()->GetSpeed());
	if (speed < TMath::FLOATEPSILON || m_bInWater)
	{
		EndWheelEffects(EFFECT_DUST);
		return;
	}
	const TVector3 position = GetSteerPosition();
	const unsigned int x = jpog::TruncateLow32(position.x);
	const unsigned int z = jpog::TruncateLow32(position.z);
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	if (terrain.IsGrass(x, z) || terrain.IsRoad(x, z))
		return;
	const float magnitude = GetEffectMagnitude(speed);
	const auto show = [&](bool isOnGround, int right, int left)
	{
		if (!isOnGround)
		{
			StopParticles(m_apWheelParticles[right]);
			StopParticles(m_apWheelParticles[left]);
			return;
		}
		for (int wheel : {right, left})
			if (m_aeWheelEffects[wheel] != EFFECT_DUST)
				SetWheelEffect(wheel, EFFECT_DUST);
		ShowWheelEffect(right, magnitude);
		ShowWheelEffect(left, magnitude);
	};
	show(AreFrontTyresOnGround(), FRONT_RIGHT, FRONT_LEFT);
	show(AreRearTyresOnGround(), REAR_RIGHT, REAR_LEFT);
}

void AUnitVehicle::DoWaterSplashEffect(float time)
{
	m_fWaterTime = m_fWaterTime + time;
	const float speed = Abs(GetSteerPointer()->GetSpeed());
	if (speed < TMath::FLOATEPSILON)
	{
		EndWheelEffects(EFFECT_WATER);
		return;
	}
	const float waterHeight = jpog::GetWaterHeight();
	bool isInWater = GetSteerPosition().y > waterHeight;
	const float magnitude = GetEffectMagnitude(speed);
	static constexpr int WHEELS[] = {FRONT_LEFT, FRONT_RIGHT, REAR_LEFT, REAR_RIGHT}; // by Tyre
	for (int tyre = 0; tyre < NUM_WHEELS; ++tyre)
	{
		const int wheel = WHEELS[tyre];
		if (m_aoTyres[tyre].m_fHeight > waterHeight)
		{
			if (m_aeWheelEffects[wheel] != EFFECT_WATER)
				SetWheelEffect(wheel, EFFECT_WATER);
			ShowWheelEffect(wheel, magnitude);
			isInWater = true;
		}
		else if (m_aeWheelEffects[wheel] == EFFECT_WATER)
		{
			SetWheelEffect(wheel, EFFECT_NONE);
		}
	}
	if (!m_bInWater && isInWater)
		PlaySound_WaterSplash();
	m_bInWater = isInWater;
}

void AUnitVehicle::AddParticle(const TVector3& position, Library::AAnimParticleSetting* setting)
{
	ASplashParticles* particles = jpog::CreateSplash(position, TVector3::VEC_NEGY, *setting, 1.0f);
	if (!particles)
		return;
	particles->SetSetting(*setting);
	particles->SetMaterial(AParticleSystem::MATERIAL_SPLASH);
}

ASplashParticles* AUnitVehicle::CreateDustParticles(ALocator* locator)
{
	if (!m_pDustSetting)
		return nullptr;
	TVector3 position;
	locator->GetTranslate(position);
	ASplashParticles* particles = jpog::CreateSplash(position, TVector3::VEC_NEGY, *m_pDustSetting, 0.0f);
	if (!particles)
		return nullptr;
	particles->SetSetting(*m_pDustSetting);
	particles->SetMaterial(AParticleSystem::MATERIAL_SMOKE);
	particles->SetOwner(this);
	particles->SetLocator(locator);
	particles->SetLooping(true);
	particles->SetConstant(true);
	particles->SetEmission(Library::EMIT_LINEAR, 1.0f / m_pDustSetting->m_fLifeLostPerSecond);
	return particles;
}

// Partly with the setting of the dust, as in the original.
ASplashParticles* AUnitVehicle::CreateWaterParticles(ALocator* locator)
{
	if (!m_pSplashSetting || !m_pDustSetting)
		return nullptr;
	TVector3 position;
	locator->GetTranslate(position);
	ASplashParticles* particles = jpog::CreateSplash(position, TVector3::VEC_NEGY, *m_pSplashSetting, 0.0f);
	if (!particles)
		return nullptr;
	particles->SetSetting(*m_pSplashSetting);
	particles->SetMaterial(AParticleSystem::MATERIAL_SPLASH);
	particles->SetOwner(this);
	particles->SetLocator(locator);
	particles->SetLooping(true);
	particles->SetConstant(true);
	particles->SetLifeLostRandom(m_pDustSetting->m_fLifeLostRandom);
	particles->SetLifeLostPerSecond(m_pDustSetting->m_fLifeLostPerSecond);
	particles->SetEmission(Library::EMIT_LINEAR, 1.0f / m_pDustSetting->m_fLifeLostPerSecond);
	particles->SetNumParticles(0);
	return particles;
}

// Those that fly already go on, and the particle system deletes them.
void AUnitVehicle::StopParticles(ASplashParticles*& particles)
{
	if (!particles)
		return;
	particles->SetLooping(false);
	particles->SetConstant(false);
	particles->SetEmission(Library::EMIT_AT_ONCE, 0.0f);
	particles->SetNumParticles(particles->GetNumParticles());
	particles = nullptr;
}

void AUnitVehicle::SetParticleMag(ASplashParticles* particles, float magnitude)
{
	if (particles)
		particles->SetNumParticles(static_cast<int>(jpog::TruncateLow32(magnitude * 60.0f)));
}

void AUnitVehicle::RecreateParticleState()
{
	switch (m_eExplodeState)
	{
	case EXPLODE_BURNS:
	case EXPLODE_SMOULDERS:
		CreateSmokeParticles();
		CreateFireParticles();
		break;
	case EXPLODE_ENDS:
	case EXPLODE_FINISHED:
		CreateSmoulderParticles();
		break;
	default:
		break;
	}
}

void AUnitVehicle::CreateSmokeParticles()
{
	const Library::AAnimParticleSetting* setting = jpog::FindParticleSetting("Explosion_Smoke");
	if (!setting)
		return;
	m_pSmoke = jpog::CreateSplash(GetSteerPosition(), TVector3::VEC_NEGY, *setting, 1.0f);
	if (!m_pSmoke)
		return;
	m_pSmoke->SetMaterial(AParticleSystem::MATERIAL_SMOKE);
	m_pSmoke->SetNumParticles(setting->m_iNumParticles);
	m_pSmoke->SetColours(setting->m_vStartColour, setting->m_vEndColour);
	m_pSmoke->SetLifeLostPerSecond(setting->m_fLifeLostPerSecond);
	m_pSmoke->SetEmission(setting->m_eEmitSpeed, setting->m_fEmitTime);
	m_pSmoke->SetForceRandoms(setting->m_fDirectionRandom, setting->m_fForceRandom, setting->m_fWeightRandom);
	m_pSmoke->SetLifeLostRandom(setting->m_fLifeLostPerSecond); // not m_fLifeLostRandom
}

void AUnitVehicle::CreateFireParticles()
{
	const Library::AAnimParticleSetting* setting = jpog::FindParticleSetting("Explosion_Fire");
	if (!setting)
		return;
	m_pFire = jpog::CreateFire(GetSteerPosition());
	if (!m_pFire)
		return;
	m_pFire->SetMaterial(AParticleSystem::MATERIAL_FIRE);
	m_pFire->SetNumParticles(setting->m_iNumParticles);
	m_pFire->SetColours(setting->m_vStartColour, setting->m_vEndColour);
	m_pFire->SetLifeLostPerSecond(setting->m_fLifeLostPerSecond);
}

void AUnitVehicle::CreateSmoulderParticles()
{
	m_pSmoulder = jpog::CreateSmoke(GetSteerPosition());
	if (m_pSmoulder)
		m_pSmoulder->SetNumParticles(m_iNumSmoulderParticles);
}

void AUnitVehicle::StopFire()
{
	if (!m_pFire)
		return;
	jpog::StopParticles(m_pFire);
	m_pFire = nullptr;
}

// Sounds

void AUnitVehicle::Sound_Update(float time)
{
	m_fHornTime = time + m_fHornTime;
	if (m_eEngineSound == ENGINE_STARTS)
	{
		m_fEngineSoundTime = time + m_fEngineSoundTime;
		if (m_fEngineSoundTime > m_fEngineStartSoundLength)
		{
			PlaySound_EngineRunning();
			m_eEngineSound = ENGINE_RUNS;
		}
	}
	else if (m_eEngineSound == ENGINE_RUNS)
	{
		static const float s_fSpeedToShare = 1.0f / GetSteerPointer()->GetTraits().m_fMaxSpeed;
		const float share = GetSteerPointer()->GetSpeed() * s_fSpeedToShare;
		const float pitch =
		    share * (UserHasControl() ? sm_fUserControlledPitchModifier : sm_fAIControlledPitchModifier);
		m_fEnginePitch = TMath::LERP(m_fEnginePitch, pitch, 0.2f);
		SetSoundPitch_EngineRunning(m_fEnginePitch);
	}
}

bool AUnitVehicle::SoundState_IsEngineRunning()
{
	return m_eEngineSound != ENGINE_OFF;
}

void AUnitVehicle::SoundState_StartEngine()
{
	if (m_eEngineSound == ENGINE_OFF)
		PlaySound_EngineStart();
}

void AUnitVehicle::SoundState_StopEngine()
{
	if (m_iEngineChannel != NO_CHANNEL && m_eEngineSound == ENGINE_RUNS)
	{
		ASoundManager::GetInstance()->StopSound(m_iEngineChannel);
		m_iEngineChannel = NO_CHANNEL;
	}
	m_eEngineSound = ENGINE_OFF;
}

void AUnitVehicle::PlaySound_EngineStart()
{
	m_fEngineSoundTime = 0.0f;
	m_eEngineSound = ENGINE_STARTS;
}

void AUnitVehicle::PlaySound_EngineRunning()
{
	if (m_iEngineChannel != NO_CHANNEL)
		return;
	ASoundManager& sounds = *ASoundManager::GetInstance();
	m_iEngineChannel = sounds.PlaySound3D(SOUND_ENGINE, GetSteerPosition(), ASoundManager::FLAG_START_PAUSED, 1.0f);
	SetSoundPitch_EngineRunning(0.5f);
	sounds.SetPaused(m_iEngineChannel, false);
}

void AUnitVehicle::SetSoundPitch_EngineRunning(const float& pitch)
{
	float clipped = pitch;
	TMath::Clip(clipped, 0.5f, 2.0f);
	ASoundManager::GetInstance()->SetPitch(m_iEngineChannel, clipped);
	ASoundManager::GetInstance()->SetPosition(m_iEngineChannel, GetSteerPosition());
}

void AUnitVehicle::PlaySound_Horn()
{
	ASoundManager::GetInstance()->PlaySound3D(SOUND_HORN, GetSteerPosition());
}

void AUnitVehicle::PlaySound_Explosion()
{
	ASoundManager::GetInstance()->PlaySound3D(SOUND_EXPLOSION, GetSteerPosition());
}

void AUnitVehicle::PlaySound_WaterSplash()
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	for (int sound : {SOUND_SPLASH, SOUND_SPLASH_2})
	{
		const int channel = sounds.PlaySound3D(sound, GetSteerPosition(), ASoundManager::FLAG_START_PAUSED, 1.0f);
		sounds.SetPitch(channel, 2.0f);
		sounds.SetVolume(channel, 2.0f);
		sounds.SetPaused(channel, false);
	}
}

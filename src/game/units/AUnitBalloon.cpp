#include "game/units/AUnitBalloon.h"

#include "game/AAnimatableObject.h"
#include "game/ABalloonSteer.h"
#include "game/AConstants.h"
#include "game/ADefaultState.h"
#include "game/ALocator.h"
#include "game/AMiniGameController.h"
#include "game/AMiniGameState.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AStationarySteer.h"
#include "game/AUnitOrders.h"
#include "game/AWeatherManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "simjpterrain/APerlinNoise.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TSystem;
using Toshi::TVector3;
using Toshi::TVector4;

namespace
{

// How a balloon moves in the wind: see AUnitBalloon's members.
struct Sway
{
	TVector4 speed;
	TVector4 size;
};

Sway GetWeatherSway(AWeatherManager::WEATHERTYPE weather)
{
	const float pi = TMath::PI;
	switch (weather)
	{
	case AWeatherManager::WEATHER_LIGHT_RAIN:
		return {{30.0f, 30.0f, 30.0f, 30.0f}, {pi * 0.0666666701f, pi * 0.0333333351f, pi * 0.0333333351f, 1.0f}};
	case AWeatherManager::WEATHER_HEAVY_RAIN:
		return {{50.0f, 50.0f, 50.0f, 50.0f}, {pi * 0.1f, pi * 0.05f, pi * 0.05f, 2.7f}};
	case AWeatherManager::WEATHER_TORNADO:
		return {{40.0f, 40.0f, 40.0f, 30.0f}, {pi * 0.1f, pi * 0.1f, pi * 0.1f, 1.0f}};
	case AWeatherManager::WEATHER_HEAT:
		return {{20.0f, 20.0f, 20.0f, 20.0f}, {pi * 0.0666666701f, pi * 0.025f, pi * 0.025f, 0.8f}};
	default:
		return {{10.0f, 10.0f, 10.0f, 10.0f}, {pi * 0.0666666701f, pi * 0.0666666701f, pi * 0.0666666701f, 2.0f}};
	}
}

} // namespace

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnitBalloon, AUnitStaff, 0x10000)
JPOG_DEFINE_CREATE_FUNCTIONS(AUnitBalloon)

AUnitOrders* AUnitBalloon::ms_poUnitOrders;
const float AUnitBalloon::m_scfDetachedBalloonAccel = 3.0f;
const float AUnitBalloon::m_scfDetachedBalloonMaxHeight = 100.0f;
const Toshi::TCString AUnitBalloon::m_scoBalloonAnimName("Data/Models/balloon");
const Toshi::TCString AUnitBalloon::m_scoBalloonLocatorName("bld_loc2");

void AUnitBalloon::InitialiseStatic()
{
}

void AUnitBalloon::DeinitialiseStatic()
{
}

AUnitBalloon::AUnitBalloon()
    : m_vSwaySize(TMath::PI * 0.1f, TMath::PI * 0.1f, TMath::PI * 0.1f, 1.0f), m_vModelPosition(TVector3::VEC_ZERO),
      m_qModelRotation(TQuaternion::IDENTITY), m_vBalloonPosition(TVector3::VEC_ZERO),
      m_qBalloonRotation(TQuaternion::IDENTITY)
{
}

AUnitBalloon::~AUnitBalloon()
{
	delete m_pBalloon;
}

bool AUnitBalloon::OnCreate()
{
	AVisibleUnit::OnCreate();
	m_pBalloon = AAnimatableObject::LoadAnimatableObject(m_scoBalloonAnimName, AFadeDist::TYPE_VEHICLE, true);
	AAnimatableObject* capsule = GetAnimatableObject();
	m_pBalloon->AttachToUnit(capsule, capsule->GetLocatorSet()->GetLocator(m_scoBalloonLocatorName), nullptr);
	capsule->SetUpdateModel(false);
	return true;
}

bool AUnitBalloon::IsSerialiseable()
{
	return true;
}

bool AUnitBalloon::Serialise(ASaveData& data)
{
	AUnitStaff::Serialise(data);
	data.PutValue("LastPos", m_vModelPosition);
	data.PutValue("LastFacing", m_qModelRotation);
	data.PutValue("DetachedBalloonPos", m_vBalloonPosition);
	data.PutValue("DetachedBalloonFacing", m_qBalloonRotation);
	data.PutValue("DetachedBalloonVelocity", m_fBalloonSpeed);
	data.PutValue("WaitDestroy", m_fTimeToDisappear);
	data.PutValue("State", static_cast<int>(m_eState));
	data.PutValue("BalloonAttached", m_pBalloon->IsAttached());
	data.PutValue("BalloonVisible", m_pBalloon->IsVisible());
	m_oDynamics.Serialise(data);
	return true;
}

bool AUnitBalloon::Deserialise(ASaveData& data)
{
	int state = STATE_FLYING;
	bool isAttached = true;
	bool isVisible = true;
	AUnitStaff::Deserialise(data);
	data.GetValue("LastPos", m_vModelPosition);
	data.GetValue("LastFacing", m_qModelRotation);
	data.GetValue("DetachedBalloonPos", m_vBalloonPosition);
	data.GetValue("DetachedBalloonFacing", m_qBalloonRotation);
	data.GetValue("DetachedBalloonVelocity", m_fBalloonSpeed);
	data.GetValue("WaitDestroy", m_fTimeToDisappear);
	data.GetValue("State", state);
	m_eState = static_cast<State>(state);
	data.GetValue("BalloonAttached", isAttached);
	data.GetValue("BalloonVisible", isVisible);
	if (!isAttached)
		m_pBalloon->DetachFromUnit(nullptr);
	SetBalloonVisible(isVisible);
	m_oDynamics.Deserialise(data);
	return true;
}

void AUnitBalloon::PostDeserialiseLink()
{
	m_fNextSoundTime = 0.0f;
}

TClass& AUnitBalloon::GetSteerClass() const
{
	return ABalloonSteer::m_sClass;
}

ABalloonSteer& AUnitBalloon::GetBalloonSteer()
{
	return *static_cast<ABalloonSteer*>(GetSteerPointer());
}

// The orders

AUnitOrders* AUnitBalloon::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AUnitBalloon::StaticGetOrders()
{
	if (!ms_poUnitOrders)
	{
		ms_poUnitOrders = new AUnitOrders(*AUnit::StaticGetOrders());
		InsertOrders();
	}
	return ms_poUnitOrders;
}

void AUnitBalloon::InsertOrders()
{
	const auto add =
	    [](int type, const char* name, int label, bool (AUnitBalloon::*isAllowed)(), bool (AUnitBalloon::*execute)())
	{
		Toshi::TLocale* locale = TSystem::GetLocale();
		AUnitOrder::Hack functions = {static_cast<AUnitOrder::Hack::Function>(isAllowed),
		                              static_cast<AUnitOrder::Hack::Function>(execute)};
		ms_poUnitOrders->AddOrder(static_cast<AUnitOrder::Type>(type), TSystem::GetCStringPool()->Get(name),
		                          locale->Get(label), locale->Get(label + 1), functions);
	};
	add(0x23, "Order_JumpToBalloonRideDepot", 0x2C21, &AUnitBalloon::IsOrderAllowed_JumpToBalloonRideDepot,
	    &AUnitBalloon::ExecuteOrder_JumpToBalloonRideDepot);
	add(0x20, "Order_TakePhotos", 0x2C3A, &AUnitBalloon::IsOrderAllowed_TakePhotos,
	    &AUnitBalloon::ExecuteOrder_TakePhotos);
}

bool AUnitBalloon::IsOrderAllowed_JumpToBalloonRideDepot()
{
	return GetDepot() != nullptr;
}

bool AUnitBalloon::ExecuteOrder_JumpToBalloonRideDepot()
{
	JumpToDepot();
	return true;
}

bool AUnitBalloon::IsOrderAllowed_TakePhotos()
{
	return GetBalloonSteer().GetSteerState() == AHelicopterSteer::STATE_FLY_TO_WAYPOINT;
}

bool AUnitBalloon::ExecuteOrder_TakePhotos()
{
	AMiniGameState* game =
	    AParkManager::GetMiniGameController()->CreateMiniGame(this, AMiniGameController::MINI_GAME_BALLOON, -1, false);
	jpog::GetRootStateController().ReturnToState(ADefaultState::m_sClass);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(game);
	return true;
}

// The crash

void AUnitBalloon::HurtUnit(float, UnitHurtType, AUnit*)
{
}

bool AUnitBalloon::CmdCrashBalloon()
{
	constexpr float TIME_TO_DISAPPEAR = 10.0f;
	if (IsDying())
		return false;
	if (m_eState == STATE_FLYING)
		m_eState = STATE_CRASH;
	if (m_eState != STATE_CRASHED)
		return true;
	SetBalloonVisible(false);
	m_eState = STATE_WAITING_TO_DISAPPEAR;
	m_fTimeToDisappear = TIME_TO_DISAPPEAR;
	return false;
}

void AUnitBalloon::SetBalloonVisible(bool isVisible)
{
	m_pBalloon->SetVisible(isVisible);
	m_pBalloon->SetRender(isVisible, false);
}

void AUnitBalloon::Imp_UpdateControl(float time)
{
	switch (m_eState)
	{
	case STATE_CRASH:
		StartCrash();
		break;
	case STATE_CRASHING:
		UpdateCrash(time);
		break;
	case STATE_WAITING_TO_DISAPPEAR:
		m_fTimeToDisappear -= time;
		if (m_fTimeToDisappear < 0.0f)
			m_eState = STATE_DISAPPEAR;
		break;
	case STATE_DISAPPEAR:
		m_eState = STATE_GONE;
		GetAnimatableObject()->SetVisible(false);
		UnitExitPark();
		break;
	default:
		break;
	}
}

void AUnitBalloon::StartCrash()
{
	ALocator* locator = GetAnimatableObject()->GetLocatorSet()->GetLocator(m_scoBalloonLocatorName);
	locator->GetTranslate(m_vBalloonPosition);
	locator->GetQuaternion(m_qBalloonRotation);
	m_pBalloon->DetachFromUnit(nullptr);
	SetBalloonVisible(true);

	m_oDynamics.Initialise();
	m_oDynamics.SetBounceFactor(AConstants::GetFloatConstant(AConstantTypes::BalloonCapsuleBounceFactor));
	m_oDynamics.SetFriction(AConstants::GetFloatConstant(AConstantTypes::BalloonCapsuleRollFriction));
	m_oDynamics.SetCollisionRadius(AConstants::GetFloatConstant(AConstantTypes::BalloonCapsuleCollisionRadius));
	m_oDynamics.SetRollSpeedToVelocityRatio(AConstants::GetFloatConstant(AConstantTypes::BalloonCapsuleRollSpeed));
	m_oDynamics.SetYawSpeedToVelocityRatio(AConstants::GetFloatConstant(AConstantTypes::BalloonCapsuleYawSpeed));
	m_oDynamics.SetEuler(0.0f, 0.0f);
	m_oDynamics.TumbleEffect_EmitDust(true);
	m_oDynamics.UseIntegration_Euler();
	m_oDynamics.StartTumbleEffect(TVector3(3.0f, 0.0f, 1.0f));
	m_oDynamics.SetCurrentPosition(m_vModelPosition);
	m_oDynamics.SetCurrentOrientation(m_qModelRotation);
	m_oDynamics.SetCurrentVelocity(GetSteerPointer()->GetVelocity());
	SwitchSteeringClass(AStationarySteer::m_sClass);
	m_fBalloonSpeed = 0.0f;
	m_eState = STATE_CRASHING;
}

void AUnitBalloon::UpdateCrash(float time)
{
	m_oDynamics.OnUpdate(time);
	m_fBalloonSpeed += m_scfDetachedBalloonAccel * time;
	m_vBalloonPosition.y = std::max(m_vBalloonPosition.y - time * m_fBalloonSpeed, -m_scfDetachedBalloonMaxHeight);
	if (m_oDynamics.IsAtRest() && -m_vBalloonPosition.y >= m_scfDetachedBalloonMaxHeight)
		m_eState = STATE_CRASHED;
}

// The models

void AUnitBalloon::Imp_UpdateAesthetics(float time)
{
	switch (m_eState)
	{
	case STATE_FLYING:
		UpdateSway(time);
		break;
	case STATE_CRASHING:
		m_vModelPosition = m_oDynamics.CurrentPosition();
		m_qModelRotation = m_oDynamics.CurrentOrientation();
		m_pBalloon->SetTranslateDirect(m_vBalloonPosition);
		m_pBalloon->SetQuatDirect(m_qBalloonRotation);
		SetModelsPosition();
		break;
	case STATE_CRASHED:
	case STATE_WAITING_TO_DISAPPEAR:
	case STATE_DISAPPEAR:
		SetModelsPosition();
		break;
	default:
		break;
	}
	AVisibleUnit::Imp_UpdateAesthetics(time);
}

void AUnitBalloon::SetModelsPosition()
{
	SetPosition(m_vModelPosition);
	GetAnimatableObject()->SetTranslateDirect(m_vModelPosition);
	GetAnimatableObject()->SetQuatDirect(m_qModelRotation);
}

void AUnitBalloon::UpdateSway(float time)
{
	constexpr int FIRST_SOUND = 0x2CF; // our names
	constexpr int SOUND_COUNT = 3;
	constexpr float HEIGHT = 10.0f; // from the steering's position to the balloon, and back to the capsule's model
	ABalloonSteer& steer = GetBalloonSteer();
	const TVector3 facing = steer.GetFacingDir();
	const float yaw =
	    static_cast<float>(std::atan2(static_cast<double>(facing.x), static_cast<double>(facing.z))) + TMath::PI;
	AWeatherManager& weather = *AParkManager::GetWeatherManager();
	const Sway sway = GetWeatherSway(weather.GetCurrentWeather());
	m_vNoiseSpeed = sway.speed;
	m_vSwaySize = sway.size;

	const float parkTime = AParkManager::GetParkTime()->GetTotalParkTime();
	if (m_fNextSoundTime < parkTime)
	{
		int sound = TMath::RoundToInt(jpog::GetGameRandom().GetFloat() * static_cast<float>(SOUND_COUNT));
		TMath::Clip(sound, 0, SOUND_COUNT - 1);
		ASoundManager::GetInstance()->PlaySound3D(FIRST_SOUND + sound, steer.GetPosition());
		m_fNextSoundTime = jpog::GetGameRandom().GetFloat() * 10.0f + parkTime;
	}

	const TVector3 position = steer.GetPosition();
	const float wind = std::max(weather.GetWindMagAtPos(position.x, position.z), steer.GetSwayModifier());
	const float speed = std::min(std::max(steer.GetVelocity().Magnitude(), 1.0f), 1.5f);
	APerlinNoise& noise = jpog::GetNoiseTexture();
	m_vSway.x = noise.GetCurSectionTextureValue(m_vNoisePosition.x, 0.0f) - 0.5f;
	m_vSway.y = noise.GetCurSectionTextureValue(0.0f, m_vNoisePosition.y) - 0.5f;
	m_vSway.z = noise.GetCurSectionTextureValue(m_vNoisePosition.z, 0.0f) - 0.5f;
	m_vSway.w = noise.GetCurSectionTextureValue(0.0f, m_vNoisePosition.w) - 0.5f;
	m_vSway.Multiply(m_vSwaySize * (wind * speed));
	m_vNoisePosition.Add(m_vNoiseSpeed * time);

	TQuaternion rotation;
	rotation.SetFromEulerRollPitchYaw(m_vSway.y + TMath::HALF_PI, m_vSway.x + yaw, 0.0f);
	TVector3 axis;
	TQuaternion::RotateVector(axis, rotation, TQuaternion::VEC3_ZERO_ROTATION);
	rotation.RotateAroundAxis(axis, m_vSway.z);
	GetAnimatableObject()->SetQuatDirect(rotation);
	m_qModelRotation = rotation;

	TVector3 top = steer.GetPosition();
	top.y = top.y - HEIGHT + m_vSway.w;
	TQuaternion::RotateVector(axis, rotation, TQuaternion::VEC3_ZERO_ROTATION);
	m_vModelPosition = top + axis * -HEIGHT;
	GetAnimatableObject()->SetTranslateDirect(m_vModelPosition);
}

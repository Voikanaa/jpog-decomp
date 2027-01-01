#include "game/ATurretComponent.h"

#include "game/AAnimatableObject.h"
#include "game/AAttachedTransform.h"
#include "game/AConstants.h"
#include "game/ALocator.h"
#include "game/AModelRepos.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASecurityManager.h"
#include "game/AServoMotor.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ATarget.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVibrationManager.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(ATurretComponent, ASecurityCameraComponent, 0x10000)
JPOG_DEFINE_CREATE_FUNCTIONS(ATurretComponent)

AAccessorTable ATurretComponent::sm_oAccessorTable;
float ATurretComponent::m_fMaxGunTurnRate = 4.0f;
float ATurretComponent::m_fMinGunTurnRate = 0.1f;
float ATurretComponent::m_fDamageRate = 0.1f;
float ATurretComponent::sm_fSubmergedUpdateDelta = 3.0f;
float ATurretComponent::m_fShellEjectionPitch = -TMath::HALF_PI;
const TCString ATurretComponent::m_sForcedClosedAnimation("turret_1");
const TCString ATurretComponent::m_sForcedOpenAnimation("turret_2");
const TCString ATurretComponent::m_sTurrentSubmergAnimation("turret_dn");
const TCString ATurretComponent::m_sDoorCloseAnimation("turret_dn");
const TCString ATurretComponent::m_sTurrentEmergAnimation("turret_up");
const TCString ATurretComponent::m_sDoorOpenAnimation("turret_up");
const TCString ATurretComponent::m_sMuzzleFlashUnitName("gunfire");
const TCString ATurretComponent::m_sTurretUnitName("turretg");

namespace
{

using Types = AConstantTypes;

constexpr float ECHO_TIME = 0.5f;
constexpr float USER_ECHO_TIME = 0.5f; // after the shot
constexpr float USER_PITCH_RATE = 0.5f;
constexpr float MAX_PITCH = 0.15f;     // of a right angle, up and down
constexpr float GOAL_TOLERANCE = 5.0f; // degrees
constexpr float RAISED_YAW = 0.02f;
constexpr AUnit::UnitHurtType HURT_TURRET = static_cast<AUnit::UnitHurtType>(5);
constexpr int SOUND_EMPTY = 0x2E5;
constexpr int SOUND_ECHO = 0x2EF;
constexpr int SOUND_FIRE = 0x2F0;

void PlayBuildingAnimation(AAnimatableObject& object, const TCString& name)
{
	object.PlayAnimExplicit(OBJECT_ANIM_BLD, name, AAnimationRef::DEFAULT_ANIM_WEIGHT,
	                        AAnimationRef::DEFAULT_ANIM_SPEED, 0.0f, false, AAnimationRef::DEFAULT_ANIM_PRIORITY,
	                        AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION, AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION,
	                        AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
}

void SetPitchLevels(AServoMotor& motor)
{
	motor.SetBasePitchLevel(AConstants::GetFloatConstant(Types::TurretBasePitchLevel));
	motor.SetMinPitchLevel(AConstants::GetFloatConstant(Types::TurretMinPitchLevel));
	motor.SetMaxPitchLevel(AConstants::GetFloatConstant(Types::TurretMaxPitchLevel));
	motor.SetPitchScale(AConstants::GetFloatConstant(Types::TurretScalePitch));
}

// How fast a motor turns, if that is more than before.
void RaiseMotorSpeed(float& speed, float amount)
{
	float newSpeed = std::fabs(amount);
	TMath::Clip(newSpeed, 0.0f, 1.0f);
	if (!(newSpeed < speed))
		speed = newSpeed;
}

} // namespace

void ATurretComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	using Get = void (ATurretComponent::*)(PPropertyValue&);
	using Set = void (ATurretComponent::*)(const PPropertyValue&);
	using CanModify = void (ATurretComponent::*)(bool&, bool&);
	const auto add = [](const char* name, Get get, CanModify canModify, Set modify)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	using This = ATurretComponent;
	add("TurretDinoDetected", &This::GetDinoEnragedState, &This::CanChangeDinoEnragedState,
	    &This::ModifyDinoEnragedState);
	add("TurretBreakoutDetected", &This::GetBreakoutDetectedState, &This::CanChangeBreakoutDetectedState,
	    &This::ModifyBreakoutDetectedState);
	add("TurretTarget", &This::GetTargetState, &This::CanChangeTargetState, &This::ModifyTargetState);
	add("ControlTurret", nullptr, &This::CanSetControlTurretState, &This::ControlTurret);
}

void ATurretComponent::DeinitialiseStatic()
{
}

ATurretComponent::ATurretComponent()
    : m_eControlState(CONTROL_AUTO), m_iTurretState(TURRET_SUBMERGED), m_eBurstState(BURST_SILENT),
      m_bHasUnitTarget(true), m_fMaxIdleTime(0.0f), m_fIdleTime(0.0f), m_vInitialFacing(0.0f, 0.0f),
      m_fAnimationWaitTime(4.0f), m_fAnimationPlayTime(0.0f), m_fFireFrameDelta(5.0f),
      m_fDamageDeltaTime(m_fDamageRate), m_fFamesSinceLastFired(0.0f), m_fGunDamage(0.0f), m_bBarrelToggle(false),
      m_apMuzzleLocators{}, m_apShellLocators{}, m_fBurstTime(0.0f), m_fBurstDuration(0.0f), m_fEchoTime(0.0f),
      m_fSilenceTime(0.0f), m_fSilenceDuration(0.0f), m_iTargetState(TARGET_CARNIVORES), m_fBulletsLeft(0.0f),
      m_bIsReloading(true), m_bHasFired(false), m_bHasClicked(false), m_bHasEchoed(false), m_fReloadTime(0.0f),
      m_pTurnMotor(nullptr), m_pPitchMotor(nullptr), m_oQuat(TQuaternion::IDENTITY), // the original doesn't set it
      m_f124(0.0f), m_fPitchMotorSpeed(0.0f), m_fTurnMotorSpeed(0.0f), m_fSubmergedTime(0.0f)
{
	m_fVisionRange = AConstants::GetFloatConstant(Types::TurretRange);
	m_fVisionRangeSquared = m_fVisionRange * m_fVisionRange;
}

ATurretComponent::~ATurretComponent()
{
	delete m_pTurnMotor;
	delete m_pPitchMotor;
}

void ATurretComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	ASecurityCameraComponent::Initialise(owner, properties);
	AParkManager::GetSecurityManager()->AddCamera(this);
	m_vInitialFacing.SetXZFromVector3(GetOwnerBuilding()->GetSteer().GetFacingDir());
	AUnitFactoryUnitType::GetUnitAttribute(m_fFireFrameDelta, "FireFrameDelta", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fGunDamage, "GunDamage", properties);
	if (m_pTurnMotor == nullptr)
		m_pTurnMotor = new AServoMotor();
	if (m_pPitchMotor == nullptr)
		m_pPitchMotor = new AServoMotor();
	SetPitchLevels(*m_pTurnMotor);
	SetPitchLevels(*m_pPitchMotor);
}

// Unlike other cameras it doesn't look around.
void ATurretComponent::OnPostCreate()
{
	CreateCameraObject();
	CreateMuzzleFlashObject();
}

void ATurretComponent::PostDeserialiseLink()
{
	CreateCameraObject();
	CreateMuzzleFlashObject();
}

bool ATurretComponent::Serialise(ASaveData& data)
{
	ASecurityCameraComponent::Serialise(data);
	data.PutValue("m_iTurretState", m_iTurretState);
	data.PutValue("m_bHasUnitTarget", m_bHasUnitTarget);
	data.PutValue("m_fMaxIdleTime", m_fMaxIdleTime);
	data.PutValue("m_fIdleTime", m_fIdleTime);
	data.PutValue("m_vInitialFacing", m_vInitialFacing);
	data.PutValue("m_fAnimationWaitTime", m_fAnimationWaitTime);
	data.PutValue("m_fAnimationPlayTime", m_fAnimationPlayTime);
	data.PutValue("m_fFireFrameDelta", m_fFireFrameDelta);
	data.PutValue("m_fDamageDeltaTime", m_fDamageDeltaTime);
	data.PutValue("m_fFamesSinceLastFired", m_fFamesSinceLastFired);
	data.PutValue("m_fGunDamage", m_fGunDamage);
	data.PutValue("m_bBarrelToggle", m_bBarrelToggle);
	data.PutValue("m_iTargetState", m_iTargetState);
	return true;
}

bool ATurretComponent::Deserialise(ASaveData& data)
{
	ASecurityCameraComponent::Deserialise(data);
	data.GetValue("m_iTurretState", m_iTurretState);
	data.GetValue("m_bHasUnitTarget", m_bHasUnitTarget);
	data.GetValue("m_fMaxIdleTime", m_fMaxIdleTime);
	data.GetValue("m_fIdleTime", m_fIdleTime);
	data.GetValue("m_vInitialFacing", m_vInitialFacing);
	data.GetValue("m_fAnimationWaitTime", m_fAnimationWaitTime);
	data.GetValue("m_fAnimationPlayTime", m_fAnimationPlayTime);
	data.GetValue("m_fFireFrameDelta", m_fFireFrameDelta);
	data.GetValue("m_fDamageDeltaTime", m_fDamageDeltaTime);
	data.GetValue("m_fFamesSinceLastFired", m_fFamesSinceLastFired);
	data.GetValue("m_fGunDamage", m_fGunDamage);
	data.GetValue("m_bBarrelToggle", m_bBarrelToggle);
	data.GetValue("m_iTargetState", m_iTargetState);
	return true;
}

AAccessorTable* ATurretComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* ATurretComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void ATurretComponent::GetTargetState(PPropertyValue& value)
{
	value = m_iTargetState;
}

void ATurretComponent::CanChangeTargetState(bool& canDecrease, bool& canIncrease)
{
	canIncrease = true;
	canDecrease = true;
}

void ATurretComponent::ModifyTargetState(const PPropertyValue& value)
{
	const int state = value.GetInteger() > 0 ? m_iTargetState + 1 : m_iTargetState - 1;
	m_iTargetState = state >= NUM_TARGET_STATES ? TARGET_NONE : state < 0 ? NUM_TARGET_STATES - 1 : state;
	if (m_bHasUnitTarget && m_iTurretState == TURRET_FIRING)
	{
		HideMuzzleFlashs(true);
		m_iTurretState = TURRET_IDLE;
		m_bHasUnitTarget = false;
	}
}

void ATurretComponent::CanSetControlTurretState(bool& canDecrease, bool& canIncrease)
{
	canIncrease = CanControlGun();
	canDecrease = canIncrease;
}

void ATurretComponent::ControlTurret(const PPropertyValue&)
{
	if (!CanControlGun())
		return;
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(5),
	                                        static_cast<ASoundManager::VOICETYPE>(6));
	SetState_UserControlled();
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(
	    jpog::CreateTurretControlState(*GetOwnerBuilding()));
}

bool ATurretComponent::RaiseTurret()
{
	if (m_iTurretState != TURRET_SUBMERGED)
		return false;
	GetCameraUnit()->ForceAnimationPositionUpdate();
	m_fYaw = RAISED_YAW;
	m_iTurretState = TURRET_EMERGING;
	m_pPitchMotor->CreateSound(GetOwner()->GetSteer().GetPosition());
	m_pPitchMotor->SetMotorSpeed(0.0f);
	PlayEmergAnimations(0.0f);
	return true;
}

bool ATurretComponent::LowerTurret()
{
	if (m_iTurretState == TURRET_SUBMERGED)
		return false;
	m_vDesiredFacing = m_vInitialFacing;
	m_bHasUnitTarget = false;
	m_iTurretState = TURRET_SUBMERGING;
	m_pPitchMotor->DestroySound();
	PlaySubmergAnimations(0.0f);
	HideMuzzleFlashs(true);
	return true;
}

bool ATurretComponent::FireTurret(Toshi::TInputInterface::EventType event)
{
	if (m_iTurretState == TURRET_IDLE)
	{
		m_iTurretState = TURRET_FIRING;
		m_fDamageDeltaTime = m_fDamageRate;
		m_bHasClicked = false;
		return true;
	}
	if (m_iTurretState == TURRET_FIRING && CanFireGun())
	{
		m_fDamageDeltaTime = 0.0f;
		m_bHasFired = false;
		m_bHasClicked = false;
		const TVector3 position = GetOwner()->GetSteer().GetPosition();
		AVibrationManager::GetVibrationManager()->AddVibration(
		    Toshi::TVector4(position.x, position.y, position.z, 1.0f), 1.0f, 1.0f, 0.0f, 60.0f, 2);
		return true;
	}
	if (m_bIsReloading && event == Toshi::TInputInterface::EVENT_BUTTON_DOWN)
		ASoundManager::GetInstance()->PlaySound3D(SOUND_EMPTY, GetOwner()->GetSteer().GetPosition());
	return false;
}

void ATurretComponent::TurnTurret(const float& amount)
{
	if (m_iTurretState != TURRET_IDLE && m_iTurretState != TURRET_FIRING)
		return;
	const float time = jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	m_fYaw = -(-amount * AConstants::GetFloatConstant(Types::TurretTurnRate) * time) + m_fYaw;
	TMath::NormaliseAngle(m_fYaw);
	RaiseMotorSpeed(m_fTurnMotorSpeed, amount);
}

void ATurretComponent::PitchTurret(const float& amount)
{
	if (m_iTurretState != TURRET_IDLE && m_iTurretState != TURRET_FIRING)
		return;
	const float time = jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	m_fPitch = -(amount * USER_PITCH_RATE * time) + m_fPitch;
	TMath::Clip(m_fPitch, -TMath::HALF_PI * MAX_PITCH, TMath::HALF_PI * MAX_PITCH);
	RaiseMotorSpeed(m_fPitchMotorSpeed, amount);
}

void ATurretComponent::Imp_UpdateControl(float time)
{
	if (m_eControlState == CONTROL_AUTO)
		Update_AIControlled(time);
	else if (m_eControlState == CONTROL_USER)
		Update_UserControlled(time);
}

void ATurretComponent::LookAtTarget(const TVector3& target)
{
	ASecurityCameraComponent::LookAtTarget(target);
	m_bHasUnitTarget = false;
}

void ATurretComponent::SetFollowTarget(AUnit* unit)
{
	ASecurityCameraComponent::SetFollowTarget(unit);
	m_bHasUnitTarget = true;
}

void ATurretComponent::CreateCameraObject()
{
	m_pCameraUnit = jpog::GetUnitProxy(*AUnitManager::GetUnitManager()->CreateUnit(
	    m_sTurretUnitName, GetOwner()->GetSteer().GetPosition(), TVector3::VEC_POSY));
	AttachTurretToParent();
}

void ATurretComponent::CreateMuzzleFlashObject()
{
	AAnimatableObject* gun = GetGunAnimation();
	ALocatorSet& locators = *gun->GetLocatorSet();
	m_apMuzzleLocators[0] = locators.GetLocator("bld_loc2");
	m_apMuzzleLocators[1] = locators.GetLocator("bld_loc3");
	m_apShellLocators[0] = locators.GetLocator("bld_loc5");
	m_apShellLocators[1] = locators.GetLocator("bld_loc6");
	const TVector3 position = GetOwner()->GetSteer().GetPosition();
	for (int i = 0; i < 2; ++i)
	{
		auto* flash = static_cast<AVisibleUnit*>(
		    AUnitManager::GetUnitManager()->CreateUnit(m_sMuzzleFlashUnitName, position, TVector3::VEC_POSY));
		m_apMuzzleFlashes[i] = jpog::GetUnitProxy(*flash);
		AAnimatableObject* object = flash->GetAnimatableObject();
		object->SetVisible(false);
		object->AttachToUnit(gun, m_apMuzzleLocators[i], nullptr);
		if (Toshi::TGFXFileInstanceObject* model = object->GetModelInstance()->m_pInstanceNode->GetInstance())
			model->GetTransformObject()->SetParent(jpog::GetSceneLights(jpog::LIGHTS_GROUND));
	}
}

void ATurretComponent::AttachTurretToParent()
{
	GetGunAnimation()->AttachToUnit(GetOwnerAnimation(), m_pLocator, nullptr);
	GetCameraUnit()->SetVisible(true);
	GetCameraUnit()->SetRender(true);
}

void ATurretComponent::PlayEmergAnimations(float)
{
	PlayBuildingAnimation(*GetGunAnimation(), m_sTurrentEmergAnimation);
	PlayBuildingAnimation(*GetOwnerAnimation(), m_sDoorOpenAnimation);
	PlayEmergeSound(false);
}

void ATurretComponent::PlaySubmergAnimations(float)
{
	PlayBuildingAnimation(*GetGunAnimation(), m_sTurrentSubmergAnimation);
	PlayBuildingAnimation(*GetOwnerAnimation(), m_sDoorCloseAnimation);
	PlayEmergeSound(true);
}

void ATurretComponent::ForceEmergedAnimations()
{
	if (m_eControlState != CONTROL_USER)
		return;
	PlayBuildingAnimation(*GetGunAnimation(), m_sForcedOpenAnimation);
	PlayBuildingAnimation(*GetOwnerAnimation(), m_sForcedOpenAnimation);
	GetOwnerAnimation()->SetLockLastPose(OBJECT_ANIM_BLD, m_sForcedOpenAnimation, true);
}

void ATurretComponent::Update_AIControlled(float time)
{
	switch (m_iTurretState)
	{
	case TURRET_SUBMERGED:
		DoSubmergedState(time);
		break;
	case TURRET_EMERGING:
	case TURRET_SUBMERGING:
		DoGunEmergingState(time, m_fAnimationWaitTime);
		break;
	case TURRET_IDLE:
		DoIdleState(time);
		break;
	case TURRET_TARGETTING:
		DoTargettingState(time);
		break;
	case TURRET_FIRING:
		DoFiringState(time);
		break;
	case TURRET_TURNING_BACK:
		DoPrepareToSubmergeState(time);
		break;
	default:
		break;
	}
	AlignTurret();
}

void ATurretComponent::Update_UserControlled(float time)
{
	switch (m_iTurretState)
	{
	case TURRET_EMERGING:
	case TURRET_SUBMERGING:
		DoGunEmergingState(time, m_fAnimationWaitTime);
		break;
	case TURRET_IDLE:
		ForceEmergedAnimations();
		break;
	case TURRET_TARGETTING:
		m_iTurretState = TURRET_IDLE;
		break;
	case TURRET_FIRING:
		DoUserControlledFiringState(time);
		break;
	case TURRET_TURNING_BACK:
		DoPrepareToSubmergeState(time);
		ForceEmergedAnimations();
		break;
	default:
		break;
	}
	AlignTurret();

	if (m_bIsReloading)
	{
		m_fReloadTime += time;
		if (m_fReloadTime > AConstants::GetFloatConstant(Types::TurretMagazineRefilTime))
		{
			// Quirk `turret-reload`: the magazine then fills within four seconds.
			const float maxBullets = AConstants::GetFloatConstant(Types::TurretMaxBullets);
			m_fBulletsLeft = maxBullets / 4.0f * time + m_fBulletsLeft;
			if (m_fBulletsLeft >= maxBullets)
			{
				m_fBulletsLeft = maxBullets;
				m_bIsReloading = false;
				m_bHasClicked = false;
			}
		}
	}
	m_pTurnMotor->SetMotorSpeed(m_fTurnMotorSpeed);
	m_pPitchMotor->SetMotorSpeed(m_fPitchMotorSpeed);
	m_fPitchMotorSpeed = 0.0f;
	m_fTurnMotorSpeed = 0.0f;
}

void ATurretComponent::DoIdleState(float)
{
	if (TryToFindValidTarget() && !GetOwnerBuilding()->IsDamagedStopWorking())
	{
		m_iTurretState = TURRET_TARGETTING;
		HideMuzzleFlashs(true);
		return;
	}
	m_vDesiredFacing = m_vInitialFacing;
	m_bHasUnitTarget = false;
	m_iTurretState = TURRET_TURNING_BACK;
	m_pTurnMotor->DestroySound();
	HideMuzzleFlashs(true);
}

void ATurretComponent::DoTargettingState(float time)
{
	AUnit* target = AUnit::GetUnitFromProxy(m_pFollowedUnit);
	if (target == nullptr || TVector3::DistanceSq(GetOwner()->GetSteer().GetPosition(),
	                                              target->GetSteer().GetPosition()) > m_fVisionRangeSquared)
	{
		m_iTurretState = TURRET_IDLE;
		return;
	}
	if (!FollowTarget(time))
		return;
	m_iTurretState = TURRET_FIRING;
	m_fBurstDuration = GetRandomBurstTime();
	m_fSilenceDuration = GetRandomSilenceTime();
	m_fEchoTime = 0.0f;
}

void ATurretComponent::DoFiringState(float time)
{
	AUnit* target = AUnit::GetUnitFromProxy(m_pFollowedUnit);
	if (target == nullptr || GetOwnerBuilding()->IsDamagedStopWorking() || target->IsUnitDead() ||
	    TVector3::DistanceSq(GetOwner()->GetSteer().GetPosition(), target->GetSteer().GetPosition()) >
	        m_fVisionRangeSquared)
	{
		HideMuzzleFlashs(true);
		m_iTurretState = TURRET_IDLE;
		return;
	}
	if (!FollowTarget(time))
	{
		HideMuzzleFlashs(true);
		return;
	}

	m_fFamesSinceLastFired += 1.0f;
	if (m_fFamesSinceLastFired > m_fFireFrameDelta && m_eBurstState == BURST_FIRING)
	{
		m_fFamesSinceLastFired = 0.0f;
		FireGun();
	}
	else
		HideMuzzleFlashs(true);

	switch (m_eBurstState)
	{
	case BURST_FIRING:
		m_fBurstTime += time;
		m_fDamageDeltaTime += time;
		if (m_fDamageDeltaTime > m_fDamageRate && m_fBurstDuration > m_fBurstTime)
		{
			m_fDamageDeltaTime = 0.0f;
			target->HurtUnit(m_fGunDamage, HURT_TURRET, GetOwner());
			EjectShell();
		}
		if (m_fBurstDuration < m_fBurstTime)
		{
			m_fBurstTime = 0.0f;
			m_fBurstDuration = GetRandomBurstTime();
			m_eBurstState = BURST_ECHO;
			PlayEchoSound();
		}
		break;
	case BURST_ECHO:
		m_fEchoTime += time;
		if (m_fEchoTime > ECHO_TIME)
		{
			m_fEchoTime = 0.0f;
			m_eBurstState = BURST_SILENT;
		}
		break;
	case BURST_SILENT:
		m_fSilenceTime += time;
		if (m_fSilenceTime > m_fSilenceDuration)
		{
			m_fSilenceTime = 0.0f;
			m_fSilenceDuration = GetRandomSilenceTime();
			m_eBurstState = BURST_FIRING;
		}
		break;
	}
}

// One shot, and then its echo.
void ATurretComponent::DoUserControlledFiringState(float time)
{
	const float end = m_fDamageRate + USER_ECHO_TIME;
	m_fDamageDeltaTime += time;
	if (CanFireGun() && m_fDamageDeltaTime < end && !m_bHasFired)
	{
		m_bHasFired = true;
		FireGun();
		EjectShell();
		m_bHasEchoed = false;
		const AGeom* geom = nullptr;
		AUnit* target = jpog::GetTarget()->GetTargettedUnit(GetOwner(), &geom, nullptr);
		if (geom != nullptr && target != nullptr && !target->IsVisitor() && target->IsDinosaur())
			target->HurtUnit(m_fGunDamage, HURT_TURRET, GetOwner());
		m_fBulletsLeft += -1.0f;
		if (m_fBulletsLeft <= 0.0f)
		{
			m_bIsReloading = true;
			m_fReloadTime = 0.0f;
		}
		return;
	}
	if (m_fDamageDeltaTime < end)
		return;
	if (m_bIsReloading && !m_bHasClicked)
	{
		ASoundManager::GetInstance()->PlaySound3D(SOUND_EMPTY, GetOwner()->GetSteer().GetPosition());
		m_bHasClicked = true;
		HideMuzzleFlashs(true);
	}
	else if (!m_bHasEchoed)
	{
		PlayEchoSound();
		m_fDamageDeltaTime = 0.0f;
		m_iTurretState = TURRET_IDLE;
		m_bHasFired = false;
		m_bHasEchoed = true;
	}
}

void ATurretComponent::DoSubmergedState(float time)
{
	m_fSubmergedTime += time;
	if (GetOwnerBuilding()->IsDamagedStopWorking() || m_fSubmergedTime <= sm_fSubmergedUpdateDelta)
		return;
	m_fSubmergedTime = 0.0f;
	if (!TryToFindValidTarget())
		return;
	m_fYaw = 0.0f;
	m_vCurrentFacing = m_vInitialFacing;
	m_iTurretState = TURRET_EMERGING;
	PlayEmergAnimations(time);
}

void ATurretComponent::DoGunEmergingState(float time, const float& duration)
{
	if (m_fAnimationPlayTime <= duration)
	{
		m_fAnimationPlayTime += time;
		return;
	}
	m_fAnimationPlayTime = 0.0f;
	if (m_iTurretState == TURRET_EMERGING)
	{
		m_pTurnMotor->CreateSound(GetOwner()->GetSteer().GetPosition());
		m_iTurretState = TURRET_TARGETTING;
	}
	else if (m_iTurretState == TURRET_SUBMERGING)
		m_iTurretState = TURRET_SUBMERGED;
}

void ATurretComponent::DoPrepareToSubmergeState(float time)
{
	if (!FollowTarget(time))
		return;
	PlaySubmergAnimations(time);
	m_iTurretState = TURRET_SUBMERGING;
}

bool ATurretComponent::FollowTarget(float time)
{
	if (m_bHasUnitTarget)
		m_vDesiredFacing.SetXZFromVector3(AUnit::GetUnitFromProxy(m_pFollowedUnit)->GetSteer().GetPosition() -
		                                  GetOwner()->GetSteer().GetPosition());
	const auto angle =
	    static_cast<float>(std::atan2(static_cast<double>(TVector2::CrossProduct(m_vCurrentFacing, m_vDesiredFacing)),
	                                  static_cast<double>(TVector2::DotProduct(m_vDesiredFacing, m_vCurrentFacing))));
	// The further it has to turn, the faster it is.
	const float rate = TMath::LERP(m_fMinGunTurnRate, m_fMaxGunTurnRate, std::fabs(1.0f / TMath::PI * angle));
	float speed = std::fabs(1.0f / m_fMaxGunTurnRate * rate);
	TMath::Clip(speed, 0.0f, 1.0f);
	m_pTurnMotor->SetMotorSpeed(speed);
	const float tolerance = TMath::PI / 180.0f * GOAL_TOLERANCE;
	if (angle > tolerance)
		m_fYaw = -(time * rate) + m_fYaw;
	else if (angle < -tolerance)
		m_fYaw = time * rate + m_fYaw;
	else
		return true;
	return false;
}

bool ATurretComponent::TryToFindValidTarget()
{
	DinoType type;
	switch (m_iTargetState)
	{
	case TARGET_CARNIVORES:
		type = DINO_CARNIVORE;
		break;
	case TARGET_HERBIVORES:
		type = DINO_HERBIVORE;
		break;
	case TARGET_ALL:
		type = DINO_ANY_TYPE;
		break;
	default:
		return false;
	}
	DinoState state = DINO_ANY_STATE;
	AUnitDinosaur* dinosaur = ScanForSickOrEnragedDino(state, type, true, true);
	if (dinosaur == nullptr)
		return false;
	SetFollowTarget(dinosaur);
	return true;
}

void ATurretComponent::DebugRender()
{
}

void ATurretComponent::AlignTurret()
{
	m_vCurrentFacing = m_vInitialFacing;
	m_vCurrentFacing.Rotate(m_fYaw);
	TQuaternion rotation = TQuaternion::IDENTITY;
	rotation.RotateAroundAxis(TVector3::VEC_NEGZ, -TMath::HALF_PI + m_fYaw);
	if (m_fPitch != 0.0f)
	{
		TQuaternion pitch = TQuaternion::IDENTITY;
		pitch.RotateAroundAxis(TVector3::VEC_NEGY, m_fPitch);
		rotation *= pitch;
	}
	GetGunAnimation()->AttachedTransform().Transform().SetQuat(rotation);
}

void ATurretComponent::FireGun()
{
	for (const auto& flash : m_apMuzzleFlashes)
		static_cast<AVisibleUnit*>(AUnit::GetUnitFromProxy(flash))->SetVisible(m_bBarrelToggle);
	m_bBarrelToggle = !m_bBarrelToggle;
}

void ATurretComponent::EjectShell()
{
	ALocator* locator = m_apShellLocators[m_bBarrelToggle ? 0 : 1];
	TVector3 position;
	TVector3 direction;
	locator->GetTranslate(position);
	locator->GetForwardX(direction);
	jpog::GetParticleSystem()->CreateShell(position, direction, AParticleSystem::MESH_GUNSHELL);
	PlayFireSound();
}

void ATurretComponent::HideMuzzleFlashs(bool)
{
	for (const auto& flash : m_apMuzzleFlashes)
		static_cast<AVisibleUnit*>(AUnit::GetUnitFromProxy(flash))->SetVisible(false);
}

void ATurretComponent::PlayFireSound()
{
	ASoundManager::GetInstance()->PlaySound3D(SOUND_FIRE, GetOwner()->GetSteer().GetPosition());
}

void ATurretComponent::PlayEchoSound()
{
	ASoundManager::GetInstance()->PlaySound3D(SOUND_ECHO, GetOwner()->GetSteer().GetPosition());
}

void ATurretComponent::PlayEmergeSound(bool)
{
}

float ATurretComponent::GetRandomSilenceTime()
{
	return jpog::GetGameRandom().GetFloat() + AConstants::GetFloatConstant(Types::TurretBaseSilenceTime);
}

float ATurretComponent::GetRandomBurstTime()
{
	return jpog::GetGameRandom().GetFloat() + AConstants::GetFloatConstant(Types::TurretBaseFireBurstTime);
}

AAnimatableObject* ATurretComponent::GetOwnerAnimation()
{
	return GetOwnerBuilding()->GetAnimatableObject();
}

AAnimatableObject* ATurretComponent::GetGunAnimation()
{
	return GetCameraUnit()->GetAnimatableObject();
}

void ATurretComponent::StopServoMotorSounds()
{
	if (m_pTurnMotor != nullptr)
		m_pTurnMotor->DestroySound();
	if (m_pPitchMotor != nullptr)
		m_pPitchMotor->DestroySound();
}

const float& ATurretComponent::GetBulletsLeft()
{
	return m_fBulletsLeft;
}

TVector3 ATurretComponent::GetFacing()
{
	return m_vCurrentFacing.GetVector3XZ();
}

const TVector2& ATurretComponent::GetFacing2D()
{
	return m_vCurrentFacing;
}

void ATurretComponent::SetState_AutoControlled()
{
	m_eControlState = CONTROL_AUTO;
	m_fPitch = 0.0f;
}

void ATurretComponent::SetState_UserControlled()
{
	m_eControlState = CONTROL_USER;
	m_fPitch = 0.0f;
	m_fBulletsLeft = AConstants::GetFloatConstant(Types::TurretMaxBullets);
	m_bIsReloading = false;
}

bool ATurretComponent::CanControlGun()
{
	return m_iTurretState == TURRET_SUBMERGED && !GetOwnerBuilding()->IsDamagedStopWorking();
}

bool ATurretComponent::CanFireGun()
{
	return m_fDamageDeltaTime > m_fDamageRate && !m_bIsReloading;
}

const TQuaternion& ATurretComponent::GetQuat()
{
	return m_oQuat;
}

#include "game/AShootingUnitComponent.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/AAnimationStates.h"
#include "game/AAttachedTransform.h"
#include "game/ALocator.h"
#include "game/AParticleSystem.h"
#include "game/ASaveData.h"
#include "game/AShellParticles.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AVisibleUnit.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSceneObject.h"

#include <algorithm>
#include <cmath>

using namespace Toshi;

JPOG_DEFINE_CLASS(AShootingUnitComponent, AUnitComponent)

namespace
{

constexpr auto SOUND_EMPTY_CHAMBER = static_cast<ASound::SFXID>(0x2E5);
constexpr auto SOUND_LOAD = static_cast<ASound::SFXID>(0x2E4);
constexpr auto SOUND_RIFLE = static_cast<ASound::SFXID>(0x2E3);
constexpr auto SOUND_TRANQUILISER = static_cast<ASound::SFXID>(0x2E6);
constexpr auto SOUND_REPLACED = static_cast<ASound::SFXID>(0x302);
constexpr auto SOUND_REPLACEMENT = static_cast<ASound::SFXID>(0x2D6);
constexpr unsigned int TRAIT_HEALTH = 0;
constexpr unsigned int TRAIT_SIZE = 6;
constexpr float RECOIL_TIME = 1.0f;
constexpr float SHELL_FORCE = 0.1f;
constexpr float EMPTY_WAIT = 999.0f;
constexpr float AIM_SPEED = 0.05f; // for each update
constexpr float KILL = -1.0f;

float GetConstant(AConstantTypes::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

// Turns the model without its position.
void TurnModel(AAnimatableObject& model, float angle)
{
	TMatrix44 matrix = TMatrix44::IDENTITY;
	matrix.RotateY(angle);
	model.AttachedTransform().Transform().SetMatrix(matrix);
}

bool IsRifle(AShootingUnitComponent::Weapon weapon)
{
	return weapon == AShootingUnitComponent::WEAPON_SNIPER_RIFLE ||
	       weapon == AShootingUnitComponent::WEAPON_HUNTING_RIFLE ||
	       weapon == AShootingUnitComponent::WEAPON_TRANQUILISER;
}

// A looped animation, which is mixed with others by its weight.
void PlayLoop(AAnimatableObject& model, OBJECT_ANIM_STATES state, const TCString& name, float weight, float blendIn)
{
	model.PlayAnimExplicit(state, name, weight, AAnimationRef::DEFAULT_ANIM_SPEED, -1.0f,
	                       AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY, blendIn,
	                       AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	                       AAnimationRef::DEFAULT_ANIM_END);
}

} // namespace

const float AShootingUnitComponent::m_scfMaxRecoilAngle = TMath::PI / 16.0f;
const TCString AShootingUnitComponent::m_scoShooterBaseAnim("");
const TCString AShootingUnitComponent::m_scoShooterLeftAnim("_Lt");
const TCString AShootingUnitComponent::m_scoShooterRightAnim("_Rt");
const TCString AShootingUnitComponent::m_scoShooterRelaxAnim("_lp");
const TCString AShootingUnitComponent::m_scoShooterRecoilAnim("_rc");
const TCString AShootingUnitComponent::m_scoSniperRifleModelName("Data/Models/snprifle");
const TCString AShootingUnitComponent::m_scoTazerModelName("Data/Models/tazer");
const TCString AShootingUnitComponent::m_scoShooterHandLocatorName("h_R_Hand");
const float AShootingUnitComponent::m_scfReloadTime = 1.0f;
const float AShootingUnitComponent::m_scfMaxShootSampleTime = 0.5f;
const float AShootingUnitComponent::m_scfMaxAimWait = 4.0f;
const float AShootingUnitComponent::m_scfRecoilRecoveryTime = 1.0f;

// The values of a constant for all weapons.
#define JPOG_WEAPON_CONSTANTS(name) \
	{AConstantTypes::GAMEYEARS_TO_ACTUALSECONDS, \
	 AConstantTypes::SniperRifle##name, \
	 AConstantTypes::HuntingRifle##name, \
	 AConstantTypes::Tazer##name, \
	 AConstantTypes::Missile##name, \
	 AConstantTypes::Tranquiliser##name}

const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caAimWaitBase[] = JPOG_WEAPON_CONSTANTS(AimWaitBase);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caAimWaitLongRange[] =
    JPOG_WEAPON_CONSTANTS(AimWaitLongRange);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caAimWaitSmallTarget[] =
    JPOG_WEAPON_CONSTANTS(AimWaitSmallTarget);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caAimWaitNotMoving[] =
    JPOG_WEAPON_CONSTANTS(AimWaitNotMoving);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caAimWaitFastMoving[] =
    JPOG_WEAPON_CONSTANTS(AimWaitFastMoving);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caHitChanceBase[] =
    JPOG_WEAPON_CONSTANTS(HitChanceBase);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caHitChanceLongRange[] =
    JPOG_WEAPON_CONSTANTS(HitChanceLongRange);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caHitChanceSmallTarget[] =
    JPOG_WEAPON_CONSTANTS(HitChanceSmallTarget);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caHitChanceNotMoving[] =
    JPOG_WEAPON_CONSTANTS(HitChanceNotMoving);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caHitChanceFastMoving[] =
    JPOG_WEAPON_CONSTANTS(HitChanceFastMoving);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caMinRange[] = JPOG_WEAPON_CONSTANTS(MinRange);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caMaxRange[] = JPOG_WEAPON_CONSTANTS(MaxRange);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caLongRange[] = JPOG_WEAPON_CONSTANTS(LongRange);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caTimeToLoadRound[] =
    JPOG_WEAPON_CONSTANTS(TimeToLoadRound);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caRecoilMagnitude[] =
    JPOG_WEAPON_CONSTANTS(RecoilMagnitude);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caRecoilTime[] = JPOG_WEAPON_CONSTANTS(RecoilTime);
const AConstantTypes::eFloatConstants AShootingUnitComponent::s_caReloadWait[] = JPOG_WEAPON_CONSTANTS(ReloadWait);
const AConstantTypes::eIntConstants AShootingUnitComponent::s_caShotsPerClip[] = {
    AConstantTypes::MaxDinoPopulation,        AConstantTypes::SniperRifleShotsPerClip,
    AConstantTypes::HuntingRifleShotsPerClip, AConstantTypes::TazerShotsPerClip,
    AConstantTypes::MissileShotsPerClip,      AConstantTypes::TranquiliserShotsPerClip};

#undef JPOG_WEAPON_CONSTANTS

AShootingUnitComponent::AShootingUnitComponent() : AUnitComponent(true)
{
}

AShootingUnitComponent::~AShootingUnitComponent() = default;

void AShootingUnitComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	SetAnimName(TCString("Hel"));
	m_oShooterHandLocatorName = TSystem::GetCStringPool()->Get(m_scoShooterHandLocatorName);
	SetWeaponOwner(owner);
}

bool AShootingUnitComponent::Serialise(ASaveData& data)
{
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pTarget);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pWeaponOwner);
	data.PutValue("Weapon", static_cast<int>(m_eWeapon));
	data.PutValue("AttackType", static_cast<int>(m_eAttackType));
	data.PutValue("PlayingRecoilAnim", m_bPlayingRecoilAnim);
	data.PutValue("RecoilAnimAngle", m_fRecoilAnimAngle);
	data.PutValue("RecoilAnimTime", m_fRecoilAnimTime);
	data.PutValue("ShootDistMin", m_fShootDistMin);
	data.PutValue("ShootDistMax", m_fShootDistMax);
	data.PutValue("ShootAngleLeft", m_fShootAngleLeft);
	data.PutValue("ShootAngleRight", m_fShootAngleRight);
	data.PutValue("ShootAngleBase", m_fShootAngleBase);
	data.PutValue("BulletsLeftInMag", m_iBulletsLeftInMag);
	data.PutValue("ReloadWait", m_fReloadWait);
	data.PutValue("Aiming", m_bAiming);
	data.PutValue("AimWait", m_fAimWait);
	data.PutValue("HitTarget", m_bHitTarget);
	data.PutValue("ShootType", static_cast<int>(m_eShootType));
	data.PutValue("TargetShot", m_bTargetShot);
	data.PutValue("TargetInvalid", m_bTargetInvalid);
	data.PutValue("PlayAnimations", m_bPlayAnimations);
	data.PutValue("PlayRecoilAnimation", m_bPlayRecoilAnimation);
	data.PutValue("TurnToFaceAim", m_bTurnToFaceAim);
	data.PutValue("ShootAnimName", m_oShootAnimName);
	data.PutValue("ShootAngleLeft", m_fShootAngleLeft); // again
	data.PutValue("ShooterHandLocatorName", m_oShooterHandLocatorName);
	return true;
}

bool AShootingUnitComponent::Deserialise(ASaveData& data)
{
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pTarget);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pWeaponOwner);
	int value = 0; // undefined in the original if the save has none
	data.GetValue("Weapon", value);
	m_eWeapon = static_cast<Weapon>(value);
	data.GetValue("AttackType", value);
	m_eAttackType = static_cast<AUnit::UnitHurtType>(value);
	data.GetValue("PlayingRecoilAnim", m_bPlayingRecoilAnim);
	data.GetValue("RecoilAnimAngle", m_fRecoilAnimAngle);
	data.GetValue("RecoilAnimTime", m_fRecoilAnimTime);
	data.GetValue("ShootDistMin", m_fShootDistMin);
	data.GetValue("ShootDistMax", m_fShootDistMax);
	data.GetValue("ShootAngleLeft", m_fShootAngleLeft);
	data.GetValue("ShootAngleRight", m_fShootAngleRight);
	data.GetValue("ShootAngleBase", m_fShootAngleBase);
	data.GetValue("BulletsLeftInMag", m_iBulletsLeftInMag);
	data.GetValue("ReloadWait", m_fReloadWait);
	data.GetValue("Aiming", m_bAiming);
	data.GetValue("AimWait", m_fAimWait);
	data.GetValue("HitTarget", m_bHitTarget);
	data.GetValue("ShootType", value);
	m_eShootType = static_cast<ShootType>(value);
	data.GetValue("TargetShot", m_bTargetShot);
	data.GetValue("TargetInvalid", m_bTargetInvalid);
	data.GetValue("PlayAnimations", m_bPlayAnimations);
	data.GetValue("PlayRecoilAnimation", m_bPlayRecoilAnimation);
	data.GetValue("TurnToFaceAim", m_bTurnToFaceAim);
	data.GetValue("ShootAnimName", m_oShootAnimName);
	data.GetValue("ShootAngleLeft", m_fShootAngleLeft);
	SetAnimName(TCString(m_oShootAnimName));
	data.GetValue("ShooterHandLocatorName", m_oShooterHandLocatorName);
	return true;
}

// Loads the model of the weapon, which also fills its magazine.
void AShootingUnitComponent::PostDeserialiseLink()
{
	const Weapon weapon = m_eWeapon;
	SetWeapon(WEAPON_NONE);
	SetWeapon(weapon);
}

void AShootingUnitComponent::SetWeaponOwner(AUnit& unit, TPCString& locator)
{
	if (!locator.GetCString().IsEmpty())
		m_oShooterHandLocatorName = locator;
	SetWeaponOwner(unit);
}

void AShootingUnitComponent::SetWeaponOwner(AUnit& unit)
{
	RemoveWeaponOwner();
	m_pWeaponOwner = jpog::GetUnitProxy(unit);
	if (m_bPlayAnimations)
		GetShooterUnit()->GetAnimatableObject()->PlayAnim(OBJECT_ANIM_IDLE, m_oRelaxAnim, true, false);
	AttachWeaponToUnit();
}

void AShootingUnitComponent::RemoveWeaponOwner()
{
	if (m_pWeaponModel != nullptr && m_pWeaponModel->IsAttached())
		m_pWeaponModel->DetachFromUnit(nullptr);
	m_pWeaponOwner = nullptr;
}

void AShootingUnitComponent::SetWeapon(Weapon weapon)
{
	if (weapon != m_eWeapon)
	{
		m_pWeaponModel.reset();
		if (IsRifle(weapon))
			m_pWeaponModel.reset(AAnimatableObject::LoadAnimatableObject(m_scoSniperRifleModelName,
			                                                             static_cast<AFadeDist::Type>(3), true));
		else if (weapon == WEAPON_TAZER)
			m_pWeaponModel.reset(
			    AAnimatableObject::LoadAnimatableObject(m_scoTazerModelName, static_cast<AFadeDist::Type>(3), true));
		m_eWeapon = weapon;
		if (weapon == WEAPON_NONE)
			m_iBulletsLeftInMag = 0;
		else
		{
			m_iBulletsLeftInMag = GetWeaponConstant(weapon, s_caShotsPerClip);
			SetShootDistance(GetWeaponConstant(m_eWeapon, s_caMinRange), GetWeaponConstant(m_eWeapon, s_caMaxRange));
		}
	}
	AttachWeaponToUnit();
}

// Quirk `shoot-reload`: it reloads the last weapon and not the new one.
void AShootingUnitComponent::CmdShootUnit(AUnit* target, Weapon weapon, ShootType type)
{
	m_pTarget = jpog::GetUnitProxy(*target);
	m_bTargetShot = false;
	ReloadWeapon();
	m_eShootType = type;
	SetWeapon(weapon != WEAPON_NONE ? weapon : WEAPON_SNIPER_RIFLE);
}

float AShootingUnitComponent::GetRangeScore(AUnit* target)
{
	float distance;
	float angle;
	if (!CanShootUnit(target, distance, angle))
		return 0.0f;
	const float left = std::fabs(m_fShootAngleLeft - m_fShootAngleBase);
	const float right = std::fabs(m_fShootAngleRight - m_fShootAngleBase);
	return 1.0f - std::fabs(angle - m_fShootAngleBase) / std::max(left, right);
}

ASound::SFXID AShootingUnitComponent::GetEmptyChamberSound(Weapon weapon)
{
	return IsRifle(weapon) ? SOUND_EMPTY_CHAMBER : ASound::SFX_NONE;
}

ASound::SFXID AShootingUnitComponent::GetReloadClipSound(Weapon weapon)
{
	return IsRifle(weapon) ? SOUND_LOAD : ASound::SFX_NONE;
}

ASound::SFXID AShootingUnitComponent::GetLoadRoundSound(Weapon weapon)
{
	return IsRifle(weapon) ? SOUND_LOAD : ASound::SFX_NONE;
}

ASound::SFXID AShootingUnitComponent::GetFireRoundSound(Weapon weapon)
{
	if (weapon == WEAPON_TRANQUILISER)
		return SOUND_TRANQUILISER;
	return IsRifle(weapon) ? SOUND_RIFLE : ASound::SFX_NONE;
}

void AShootingUnitComponent::SetAnimName(const TCString& name)
{
	m_oShootAnimName = name;
	const auto set = [this](TCString& animation, const TCString& ending)
	{
		animation = m_oShootAnimName;
		animation.Concat(ending, -1);
	};
	set(m_oBaseAnim, m_scoShooterBaseAnim);
	set(m_oLeftAnim, m_scoShooterLeftAnim);
	set(m_oRightAnim, m_scoShooterRightAnim);
	set(m_oRelaxAnim, m_scoShooterRelaxAnim);
	set(m_oRecoilAnim, m_scoShooterRecoilAnim);
}

void AShootingUnitComponent::PlaySound(ASound::SFXID sound)
{
	TVector3 position;
	GetShooterUnit()->GetSteer().GetPosition(position);
	ASoundManager::GetInstance()->PlaySound3D(sound == SOUND_REPLACED ? SOUND_REPLACEMENT : sound, position);
}

bool AShootingUnitComponent::CanShootUnit(AUnit* target, float& distance, float& angle)
{
	if (target == nullptr)
		return false;
	ASteer& steer = GetShooterUnit()->GetSteer();
	TVector3 targetPosition;
	target->GetSteer().GetPosition(targetPosition);
	TVector3 position;
	steer.GetPosition(position);
	TVector2 way(targetPosition.x - position.x, targetPosition.z - position.z);
	distance = way.Magnitude();
	if (distance <= m_fShootDistMin || distance >= m_fShootDistMax || distance <= TMath::FLOATEPSILON)
		return false;
	way.Divide(distance);
	TVector3 facing;
	steer.GetFacingDir(facing);
	const TVector2 forward(facing.x, facing.z);
	angle = static_cast<float>(std::atan2(static_cast<double>(TVector2::CrossProduct(way, forward)),
	                                      static_cast<double>(TVector2::DotProduct(forward, way))));
	return angle > m_fShootAngleLeft && angle < m_fShootAngleRight;
}

bool AShootingUnitComponent::ShootUnit(AUnit* target, float distance, float angle)
{
	const float random = jpog::GetGameRandom().GetFloat();
	const float probability = CalcHitProbability(target, distance, angle);
	const bool isHit = random < probability;
	AVisibleUnit* shooter = GetShooterUnit();
	AAnimatableObject* model = shooter->GetAnimatableObject();
	m_bPlayingRecoilAnim = true;
	if (m_bPlayRecoilAnimation)
		model->PlayAnim(OBJECT_ANIM_SHOOT, m_oRecoilAnim, false, false);

	TVector3 hand;
	model->GetLocatorSet()->GetLocator(m_oShooterHandLocatorName.GetCString())->GetTranslate(hand);
	TVector3 direction;
	shooter->GetSteer().GetFacingDir(direction);
	direction.Normalise();
	direction.RotateY(TMath::HALF_PI);
	direction.y = -TMath::HALF_PI; // up; the original uses the angle here too
	if (AShellParticles* shell =
	        jpog::GetParticleSystem()->CreateShell(hand, direction, AParticleSystem::MESH_GUNSHELL))
		shell->SetEjectionForce(SHELL_FORCE);

	m_fRecoilAnimTime = RECOIL_TIME;
	m_fRecoilAnimAngle = m_scfMaxRecoilAngle;
	TurnModel(*model, -m_fRecoilAnimAngle);
	PlaySound(GetFireRoundSound(m_eWeapon));

	bool isDone = false;
	if (isHit)
	{
		switch (static_cast<int>(m_eShootType))
		{
		case SHOOT_HURT:
			target->HurtUnit(GetWeaponDamage(probability, *target, m_eWeapon), m_eAttackType, shooter);
			isDone = target->IsUnitDead();
			break;
		case SHOOT_SUBDUE:
		{
			auto* dinosaur = static_cast<AUnitDinosaur*>(target);
			isDone = true;
			if (!dinosaur->IsComatose())
			{
				isDone = !dinosaur->DecreaseRampageTime(GetConstant(AConstantTypes::RangerDecreaseRampageTime));
				dinosaur->SubdueDino(GetConstant(AConstantTypes::RangerSubdueDinoTime));
			}
			break;
		}
		case 2:
		case 3:
		case 4:
		case 5:
			isDone = true;
			break;
		default:
			break;
		}
	}
	ReloadWeapon();
	return isDone;
}

void AShootingUnitComponent::ShooterAim(bool isAiming, float angle)
{
	AAnimatableObject* model = GetShooterUnit()->GetAnimatableObject();
	if (!m_bPlayAnimations)
		return;
	if (!isAiming)
	{
		PlayLoop(*model, OBJECT_ANIM_IDLE, m_oRelaxAnim, AAnimationRef::DEFAULT_ANIM_WEIGHT, 2.0f);
		return;
	}
	m_fAimBlend = TMath::LERP(m_fAimBlend, angle - m_fShootAngleBase, AIM_SPEED);
	const bool isRight = m_fAimBlend > 0.0f;
	float weight = m_fAimBlend / ((isRight ? m_fShootAngleRight : m_fShootAngleLeft) - m_fShootAngleBase);
	TMath::Clip(weight, 0.0f, 1.0f);
	PlayLoop(*model, OBJECT_ANIM_SHOOT, m_oBaseAnim, 1.0f - weight, 1.0f);
	PlayLoop(*model, OBJECT_ANIM_SHOOT, isRight ? m_oRightAnim : m_oLeftAnim, weight, 1.0f);
}

// Quirk `shoot-magazine`: an ordinary shot fills the magazine again, so that it is only ever empty without a weapon.
void AShootingUnitComponent::ReloadWeapon()
{
	ASound::SFXID sound;
	if (m_iBulletsLeftInMag == 0)
	{
		m_fReloadWait = EMPTY_WAIT;
		sound = GetEmptyChamberSound(m_eWeapon);
	}
	else if (m_iBulletsLeftInMag == 1)
	{
		m_iBulletsLeftInMag = GetWeaponConstant(m_eWeapon, s_caShotsPerClip);
		m_fReloadWait = GetWeaponConstant(m_eWeapon, s_caReloadWait);
		sound = GetReloadClipSound(m_eWeapon);
	}
	else
	{
		m_iBulletsLeftInMag = GetWeaponConstant(m_eWeapon, s_caShotsPerClip);
		m_fReloadWait = GetWeaponConstant(m_eWeapon, s_caTimeToLoadRound);
		sound = GetLoadRoundSound(m_eWeapon);
	}
	PlaySound(sound);
}

float AShootingUnitComponent::CalcAimWait(AUnit* target, float distance, float)
{
	float wait = GetWeaponConstant(m_eWeapon, s_caAimWaitBase);
	if (distance > GetWeaponConstant(m_eWeapon, s_caLongRange))
		wait *= GetWeaponConstant(m_eWeapon, s_caAimWaitLongRange);
	if (target->GetTrait(TRAIT_SIZE) < GetConstant(AConstantTypes::ShootTargetSmallSize))
		wait *= GetWeaponConstant(m_eWeapon, s_caAimWaitSmallTarget);
	const float speed = target->GetSteer().GetSpeed();
	if (speed < GetConstant(AConstantTypes::ShootTargetNotMovingSpeed))
		wait *= GetWeaponConstant(m_eWeapon, s_caAimWaitNotMoving);
	else if (speed > GetConstant(AConstantTypes::ShootTargetFastMovingSpeed))
		wait *= GetWeaponConstant(m_eWeapon, s_caAimWaitFastMoving);
	return jpog::GetGameRandom().GetFloat() * wait;
}

float AShootingUnitComponent::CalcHitProbability(AUnit* target, float distance, float)
{
	if (m_eWeapon == WEAPON_NONE)
		return 0.0f;
	float chance = GetWeaponConstant(m_eWeapon, s_caHitChanceBase);
	if (distance > GetWeaponConstant(m_eWeapon, s_caLongRange))
		chance *= GetWeaponConstant(m_eWeapon, s_caHitChanceLongRange);
	if (target->GetTrait(TRAIT_SIZE) < GetConstant(AConstantTypes::ShootTargetSmallSize))
		chance *= GetWeaponConstant(m_eWeapon, s_caHitChanceSmallTarget);
	const float speed = target->GetSteer().GetSpeed();
	if (speed < GetConstant(AConstantTypes::ShootTargetNotMovingSpeed))
		chance *= GetWeaponConstant(m_eWeapon, s_caHitChanceNotMoving);
	else if (speed > GetConstant(AConstantTypes::ShootTargetFastMovingSpeed))
		chance *= GetWeaponConstant(m_eWeapon, s_caHitChanceFastMoving);
	return chance;
}

void AShootingUnitComponent::Update(float time)
{
	AAnimatableObject* model = GetShooterUnit()->GetAnimatableObject();
	if (m_bPlayingRecoilAnim)
	{
		m_fRecoilAnimTime -= time;
		if (m_fRecoilAnimTime >= 0.0f)
		{
			m_fRecoilAnimAngle = m_fRecoilAnimTime * m_scfMaxRecoilAngle / RECOIL_TIME;
			TurnModel(*model, -m_fRecoilAnimAngle);
			return;
		}
		m_fRecoilAnimTime = 0.0f;
		m_bPlayingRecoilAnim = false;
		model->AttachedTransform().RemoveTransform();
		if (m_bHitTarget)
		{
			ShooterAim(false, 0.0f);
			m_bHitTarget = false;
			m_bTargetShot = true;
		}
		return;
	}
	if (m_eWeapon == WEAPON_NONE || m_bTargetShot)
	{
		m_bAiming = false;
		return;
	}
	AUnit* target = GetTarget();
	if (target == nullptr)
	{
		m_bTargetShot = true; // it is gone
		return;
	}
	float distance;
	float angle;
	const bool canShoot = CanShootUnit(target, distance, angle);
	ShooterAim(canShoot, canShoot ? angle : 0.0f);
	if (m_fReloadWait > 0.0f)
		m_fReloadWait -= time;
	else if (m_bAiming && m_fAimWait > 0.0f)
		m_fAimWait -= time;
	else if (canShoot && !m_bAiming)
	{
		m_bAiming = true;
		m_fAimWait = CalcAimWait(target, distance, angle);
	}
	else if (canShoot)
	{
		m_bHitTarget = ShootUnit(target, distance, angle);
		m_bAiming = false;
	}
}

void AShootingUnitComponent::Imp_UpdateControl(float time)
{
	if (GetShooterUnit() != nullptr)
		Update(time);
}

void AShootingUnitComponent::AttachWeaponToUnit()
{
	AVisibleUnit* shooter = GetShooterUnit();
	if (m_pWeaponModel == nullptr || shooter == nullptr || m_pWeaponModel->IsAttached())
		return;
	AAnimatableObject* model = shooter->GetAnimatableObject();
	if (ALocator* hand = model->GetLocatorSet()->GetLocator(m_oShooterHandLocatorName.GetCString()))
		m_pWeaponModel->AttachToUnit(model, hand, nullptr);
}

AVisibleUnit* AShootingUnitComponent::GetShooterUnit()
{
	return static_cast<AVisibleUnit*>(AUnit::GetUnitFromProxy(m_pWeaponOwner));
}

float AShootingUnitComponent::GetWeaponDamage(float hitProbability, AUnit& target, Weapon weapon)
{
	switch (weapon)
	{
	case WEAPON_SNIPER_RIFLE:
		return target.GetTrait(TRAIT_HEALTH) * hitProbability;
	case WEAPON_HUNTING_RIFLE:
	case WEAPON_TAZER:
		return KILL;
	default:
		return 0.0f;
	}
}

int AShootingUnitComponent::GetWeaponConstant(Weapon weapon, const AConstantTypes::eIntConstants* const constants)
{
	return AConstants::GetIntConstant(constants[weapon]);
}

float AShootingUnitComponent::GetWeaponConstant(Weapon weapon, const AConstantTypes::eFloatConstants* const constants)
{
	return AConstants::GetFloatConstant(constants[weapon]);
}

int AShootingUnitComponent::GetWeaponConstant(const AConstantTypes::eIntConstants* const constants)
{
	return GetWeaponConstant(m_eWeapon, constants);
}

float AShootingUnitComponent::GetWeaponConstant(const AConstantTypes::eFloatConstants* const constants)
{
	return GetWeaponConstant(m_eWeapon, constants);
}

void AShootingUnitComponent::SetAttackType(AUnit::UnitHurtType type)
{
	m_eAttackType = type;
}

void AShootingUnitComponent::ResetTargetShot()
{
	m_pTarget = nullptr;
	m_bTargetShot = false;
}

void AShootingUnitComponent::SetShootDistance(float min, float max)
{
	m_fShootDistMin = min;
	m_fShootDistMax = max;
}

void AShootingUnitComponent::SetShootRange(float left, float base, float right)
{
	m_fShootAngleLeft = left;
	m_fShootAngleRight = right;
	m_fShootAngleBase = base;
}

void AShootingUnitComponent::SetTargetShot(bool isShot)
{
	m_bTargetShot = isShot;
}

float AShootingUnitComponent::GetMaxRange(Weapon weapon)
{
	return GetWeaponConstant(weapon, s_caMaxRange);
}

float AShootingUnitComponent::GetMinRange(Weapon weapon)
{
	return GetWeaponConstant(weapon, s_caMinRange);
}

float AShootingUnitComponent::GetRecoilTime(Weapon weapon)
{
	return GetWeaponConstant(weapon, s_caRecoilTime);
}

float AShootingUnitComponent::GetRecoilMagnitude(Weapon weapon)
{
	return GetWeaponConstant(weapon, s_caRecoilMagnitude);
}

float AShootingUnitComponent::GetTimeToLoadRound(Weapon weapon)
{
	return GetWeaponConstant(weapon, s_caTimeToLoadRound);
}

float AShootingUnitComponent::GetReloadWait(Weapon weapon)
{
	return GetWeaponConstant(weapon, s_caReloadWait);
}

int AShootingUnitComponent::GetShotsPerClip(Weapon weapon)
{
	return GetWeaponConstant(weapon, s_caShotsPerClip);
}

void AShootingUnitComponent::SetTurnToAim(bool isTurning)
{
	m_bTurnToFaceAim = isTurning;
}

void AShootingUnitComponent::SetPlayRecoilAnimation(bool isPlayed)
{
	m_bPlayRecoilAnimation = isPlayed;
}

void AShootingUnitComponent::SetPlayAnimations(bool isPlayed)
{
	m_bPlayAnimations = isPlayed;
}

bool AShootingUnitComponent::IsPlayingRecoilAnim() const
{
	return m_bPlayingRecoilAnim;
}

bool AShootingUnitComponent::HasTarget() const
{
	return GetTarget() != nullptr;
}

bool AShootingUnitComponent::IsTargetShot() const
{
	return m_bTargetShot;
}

AUnit* AShootingUnitComponent::GetTarget() const
{
	return AUnit::GetUnitFromProxy(m_pTarget);
}

AShootingUnitComponent::Weapon AShootingUnitComponent::GetWeapon() const
{
	return m_eWeapon;
}

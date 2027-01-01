#include "game/units/AUnitRangerHelicopter.h"

#include "game/AAnimatableObject.h"
#include "game/AConstants.h"
#include "game/ADeployArtifactServiceTarget.h"
#include "game/AHelicopterSteer.h"
#include "game/ALocator.h"
#include "game/AMiniGameController.h"
#include "game/AMiniGameState.h"
#include "game/ANamedAnimation.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParticleSystem.h"
#include "game/APlayerInfo.h"
#include "game/ARangerControllerList.h"
#include "game/ARootStateController.h"
#include "game/ARopeParticles.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AUnitArtifact.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVaccinateServiceTarget.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

constexpr int SOUND_WINCH = 0x2E7; // our names
constexpr int SOUND_ERROR = 0xB;
constexpr float WINCH_PITCH_LOWERING = 2.5f;
constexpr float WINCH_PITCH_RAISING = 2.0f;
constexpr float LOWERING_SPEED = 10.0f;
constexpr float RAISING_SPEED = 8.0f;

float ToRadians(float degrees)
{
	return TMath::PI * 0.00555555569f * degrees;
}

AVisibleUnit* GetUnit(const Toshi::TManagedPtr<AUnitProxy>& proxy)
{
	return static_cast<AVisibleUnit*>(AUnit::GetUnitFromProxy(proxy));
}

TVector3 GetPosition(AUnit& unit)
{
	return unit.GetSteerPointer()->GetPosition();
}

} // namespace

namespace jpog
{

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnitRangerHelicopter, AUnitHelicopterCommon, 0x50000)
JPOG_DEFINE_CREATE_FUNCTIONS(AUnitRangerHelicopter)

const Toshi::TCString AUnitRangerHelicopter::HARNESS_MODEL("Data/Models/rgrharn");
const Toshi::TCString AUnitRangerHelicopter::HARNESS_LOCATOR("harn01");
const Toshi::TCString AUnitRangerHelicopter::HARNESS_PERSON_LOCATOR("Point01");
const Toshi::TCString AUnitRangerHelicopter::SEAT_LOCATOR("Point10");
const Toshi::TCString AUnitRangerHelicopter::SHOOTER_LOCATOR("Point01");
const Toshi::TCString AUnitRangerHelicopter::PERSON_LOCATOR("h");

void AUnitRangerHelicopter::InitialiseStatic()
{
}

void AUnitRangerHelicopter::DeinitialiseStatic()
{
}

AUnitRangerHelicopter::AUnitRangerHelicopter()
    : m_vStartPosition(TVector3::VEC_ZERO), m_vHarnessHome(TVector3::VEC_ZERO),
      m_qHarnessRotation(Toshi::TQuaternion::IDENTITY), m_vRescuePosition(TVector3::VEC_ZERO),
      m_fShootAngleLeft(ToRadians(-65.0f)), m_fShootAngleBase(ToRadians(-20.0f)), m_fShootAngleRight(ToRadians(20.0f)),
      m_pCarnivoreLure(AUnitManager::GetUnitManager()->GetUnitType("lurecrn")),
      m_pHerbivoreLure(AUnitManager::GetUnitManager()->GetUnitType("lurehrb"))
{
}

// Quirk `ranger-population`: the population grows once more.
AUnitRangerHelicopter::~AUnitRangerHelicopter()
{
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_RANGER_HELICOPTER_POPULATION, 1.0f);
	if (m_pRope)
		GetParticleSystem()->StopParticles(m_pRope);
	delete m_pHarness;
}

bool AUnitRangerHelicopter::OnCreate()
{
	AUnitHelicopter::OnCreate();
	m_pSeatLocator = GetAnimatableObject()->GetLocatorSet()->GetLocator(SEAT_LOCATOR);
	m_pHarness = AAnimatableObject::LoadAnimatableObject(HARNESS_MODEL, AFadeDist::TYPE_VEHICLE, true);
	m_pHarnessPersonLocator = m_pHarness->GetLocatorSet()->GetLocator(HARNESS_PERSON_LOCATOR);
	m_pHarnessLocator = GetAnimatableObject()->GetLocatorSet()->GetLocator(HARNESS_LOCATOR);
	AttachHarness();
	return true;
}

void AUnitRangerHelicopter::OnPostCreate()
{
	auto* shooter = static_cast<AVisibleUnit*>(AUnitManager::GetUnitManager()->CreateUnit(
	    AUnitManager::GetUnitManager()->GetUnitType("ranger"), TVector3::VEC_ZERO, TVector3::VEC_POSX));
	shooter->AddNewComponent(AShootingUnitComponent::m_sClass);
	AttachShooterUnit(shooter, SHOOTER_LOCATOR);
	GetShooterComponent()->SetWeapon(AShootingUnitComponent::WEAPON_SNIPER_RIFLE);
	GetShooterComponent()->SetShootRange(m_fShootAngleLeft, m_fShootAngleBase, m_fShootAngleRight);

	TVector3 offset;
	m_pHarnessPersonLocator->GetTranslateTest(offset);
	m_fHarnessPersonHeight = TMath::Abs(offset.y);
	m_pHarnessLocator->GetTranslateTest(offset);
	m_fHarnessAngle = static_cast<float>(std::atan2(static_cast<double>(-offset.x), static_cast<double>(-offset.y)));
	m_fHarnessDistance = TMath::Sqrt(offset.y * offset.y + offset.x * offset.x);
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_RANGER_HELICOPTER_POPULATION, 1.0f);
}

bool AUnitRangerHelicopter::Serialise(ASaveData& data)
{
	constexpr float NO_DISTANCE = -1.0f;
	AUnitHelicopterCommon::Serialise(data);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pRescueUnit);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pUnusedUnit);
	data.PutValue("HarnessLocatorAngle", m_fHarnessAngle);
	data.PutValue("HarnessLocatorDist", m_fHarnessDistance);
	data.PutValue("HarnessHomePos", m_vHarnessHome);
	data.PutValue("HarnessHomeOrientation", m_qHarnessRotation);
	data.PutValue("HarnessLocatorHeight", m_fHarnessPersonHeight);
	data.PutValue("HarnessHeight", m_fHarnessHeight);
	data.PutValue("RescueUnitPos", m_vRescuePosition);
	data.PutValue("ShootDistMin", NO_DISTANCE); // no longer used
	data.PutValue("ShootDistMax", NO_DISTANCE);
	data.PutValue("ShootAngleLeft", m_fShootAngleLeft);
	data.PutValue("ShootAngleBase", m_fShootAngleBase);
	data.PutValue("ShootAngleRight", m_fShootAngleRight);
	data.PutValue("ShootRight", m_bShootRight);
	data.PutValue("DiseaseSample", static_cast<int>(m_eSample));
	data.PutValue("NumVaccines", static_cast<int>(DISEASE_COUNT));
	data.PutValue("Vaccinate", m_abVaccinate, DISEASE_COUNT);
	data.PutValue("DeployArtifactTime", m_fTimeSinceDrop);
	data.PutValue("Deploy_ArtifactType", m_iArtifactType);
	data.PutValue("AllowFlyButton", m_bIsUserControlAllowed);
	data.PutValue("WinchSoundChannel", m_iWinchSound);
	data.PutValue("UnitInBeingRescuedState", m_bIsUnitBeingRescued);
	return true;
}

bool AUnitRangerHelicopter::Deserialise(ASaveData& data)
{
	AUnitHelicopterCommon::Deserialise(data);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pRescueUnit);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pUnusedUnit);
	data.GetValue("HarnessLocatorAngle", m_fHarnessAngle);
	data.GetValue("HarnessLocatorDist", m_fHarnessDistance);
	data.GetValue("HarnessHomePos", m_vHarnessHome);
	data.GetValue("HarnessHomeOrientation", m_qHarnessRotation);
	data.GetValue("HarnessLocatorHeight", m_fHarnessPersonHeight);
	data.GetValue("HarnessHeight", m_fHarnessHeight);
	data.GetValue("RescueUnitPos", m_vRescuePosition);
	float unusedDistance = 0.0f;
	data.GetValue("ShootDistMin", unusedDistance);
	data.GetValue("ShootDistMax", unusedDistance);
	data.GetValue("ShootAngleLeft", m_fShootAngleLeft);
	data.GetValue("ShootAngleBase", m_fShootAngleBase);
	data.GetValue("ShootAngleRight", m_fShootAngleRight);
	data.GetValue("ShootRight", m_bShootRight);
	int number = DISEASE_COUNT;
	data.GetValue("DiseaseSample", number);
	m_eSample = static_cast<DISEASE_TYPES>(number);
	data.GetValue("NumVaccines", number);
	data.GetValue("Vaccinate", m_abVaccinate, DISEASE_COUNT);
	data.GetValue("DeployArtifactTime", m_fTimeSinceDrop);
	data.GetValue("Deploy_ArtifactType", m_iArtifactType);

	// Older text files don't have these.
	const auto isSaved = [&data](const char* name) { return !data.IsASCII() || data.IsLabelValid(name); };
	if (isSaved("AllowFlyButton"))
		data.GetValue("AllowFlyButton", m_bIsUserControlAllowed);
	int winchSound = -1;
	if (isSaved("WinchSoundChannel"))
		data.GetValue("WinchSoundChannel", winchSound);
	StopWinchSound();
	if (winchSound >= 0)
	{
		ASoundManager* sounds = ASoundManager::GetInstance();
		m_iWinchSound = sounds->PlaySound3D(SOUND_WINCH, GetPosition(*this));
		sounds->SetPitch(m_iWinchSound, m_eState == STATE_RESCUE_LOWERING ? WINCH_PITCH_LOWERING : WINCH_PITCH_RAISING);
	}
	m_bIsUnitBeingRescued = false;
	if (isSaved("UnitInBeingRescuedState"))
		data.GetValue("UnitInBeingRescuedState", m_bIsUnitBeingRescued);
	m_bIsDeserialised = true;
	return true;
}

void AUnitRangerHelicopter::PostDeserialiseLink()
{
	AUnitHelicopterCommon::PostDeserialiseLink();
	if (AVisibleUnit* shooter = DetachShooterUnit())
		AttachShooterUnit(shooter, SHOOTER_LOCATOR);
	switch (m_eState)
	{
	case STATE_RESCUE_LOWERING:
	case STATE_RESCUE_FASTENING:
	case STATE_RESCUE_RAISING:
		m_pHarness->DetachFromUnit(nullptr);
		SetHarnessPosition();
		if (m_eState != STATE_RESCUE_LOWERING)
			AttachToHarness();
		break;
	case STATE_FLYING_AWAY:
	case STATE_RETURNING_FROM_TASK:
		if (GetPassengerCount() > 0)
			SeatPassenger(GetUnit(GetPassenger(0)));
		break;
	default:
		break;
	}
	UpdatePassengerModels();
}

// Orders

void AUnitRangerHelicopter::AllowUserControl(bool isAllowed)
{
	m_bIsUserControlAllowed = isAllowed;
}

bool AUnitRangerHelicopter::IsUserControlAllowed() const
{
	return AUnitHelicopterCommon::Imp_IsOrderAllowed_FlyControlOrder() && m_bIsUserControlAllowed;
}

bool AUnitRangerHelicopter::Imp_IsOrderAllowed_FlyControlOrder() const
{
	return IsUserControlAllowed();
}

bool AUnitRangerHelicopter::Imp_ExecuteOrder_FlyControlOrder()
{
	if (m_eState == STATE_USER_CONTROL)
		ClearBusyFlag();
	UnclaimTask();
	AMiniGameState* game = AParkManager::GetMiniGameController()->CreateMiniGame(
	    this, AMiniGameController::MINI_GAME_RANGER_ATTACK, -1, false);
	GetRootStateController().GetCurrentGameState().TransferControl(game);
	return true;
}

bool AUnitRangerHelicopter::Imp_IsOrderAllowed_JumpToRangerDepot()
{
	return GetDepot() != nullptr;
}

bool AUnitRangerHelicopter::Imp_IsOrderAllowed_JumpToDinoVetDepot()
{
	return false;
}

void AUnitRangerHelicopter::OrdersBroken()
{
	m_pHarness->DetachFromUnit(nullptr);
	AttachHarness();
	AVisibleUnit* unit = GetUnit(m_pRescueUnit);
	if (unit && m_bIsUnitBeingRescued)
	{
		unit->GetAnimatableObject()->DetachFromUnit(nullptr);
		unit->UnitExitPark();
	}
	m_bMiniGameRunning = false;
	m_bIsUnitBeingRescued = false;
	m_pRescueUnit = nullptr;
	AUnitHelicopterCommon::OrdersBroken();
}

void AUnitRangerHelicopter::StaffFiredByDepot()
{
	if (AUnit* unit = GetUnit(m_pRescueUnit))
		unit->UnitExitPark();
	AUnitStaff::StaffFiredByDepot();
}

bool AUnitRangerHelicopter::AssignTask(const AServiceTarget* target)
{
	using Component = AShootingUnitComponent;
	m_bMiniGameRunning = false;
	if (m_pServiceTarget)
	{
		AParkManager::GetParkManager()->GetRangerControllerList()->RemoveServiceTarget(m_pServiceTarget);
		m_pServiceTarget = nullptr;
	}
	if (!target)
		return false;
	// These have no names in AServiceTarget and AShootingUnitComponent yet.
	constexpr int TARGET_TAKE_SAMPLE = 5;
	constexpr int TARGET_TRANQUILISE = 7;
	constexpr int TARGET_RESCUE = 9;
	constexpr int SHOOT_SAMPLE = 2;
	constexpr int SHOOT_VACCINATE = 3;
	constexpr int SHOOT_HEAL = 4;
	constexpr int SHOOT_TRANQUILISE = 5;
	switch (static_cast<int>(target->GetType()))
	{
	case AServiceTarget::TARGET_RETIRE:
		Shoot(*target, Component::WEAPON_SNIPER_RIFLE, Component::WEAPON_SNIPER_RIFLE, Component::SHOOT_HURT,
		      STATE_RETIRING);
		return true;
	case AServiceTarget::TARGET_SUBDUE:
		Shoot(*target, Component::WEAPON_TRANQUILISER, Component::WEAPON_TRANQUILISER, Component::SHOOT_SUBDUE,
		      STATE_SUBDUING);
		return true;
	case TARGET_TAKE_SAMPLE:
		m_eSample = DISEASE_FLU;
		Shoot(*target, Component::WEAPON_TRANQUILISER, Component::WEAPON_TRANQUILISER, SHOOT_SAMPLE,
		      STATE_TAKING_SAMPLE);
		return true;
	case AServiceTarget::TARGET_VACCINATE:
		Shoot(*target, Component::WEAPON_TRANQUILISER, Component::WEAPON_TRANQUILISER, SHOOT_VACCINATE,
		      STATE_VACCINATING);
		for (int i = DISEASE_FLU + 1; i < DISEASE_COUNT; ++i)
			m_abVaccinate[i] =
			    static_cast<const AVaccinateServiceTarget*>(target)->GetVaccinate(static_cast<DISEASE_TYPES>(i));
		return true;
	case TARGET_TRANQUILISE:
		Shoot(*target, Component::WEAPON_TRANQUILISER, Component::WEAPON_TRANQUILISER, SHOOT_TRANQUILISE,
		      STATE_TRANQUILISING);
		return true;
	case TARGET_RESCUE:
	{
		AUnit* unit = target->GetUnit();
		if (!unit)
		{
			m_eState = STATE_IDLE;
			return true;
		}
		if (GetPassengerCount() >= GetMaxPassengerCount())
			return false;
		StartRescue(*unit);
		return true;
	}
	case AServiceTarget::TARGET_HEAL:
		Shoot(*target, Component::WEAPON_TRANQUILISER, Component::WEAPON_TRANQUILISER, SHOOT_HEAL, STATE_HEALING);
		return true;
	case AServiceTarget::TARGET_DEPLOY_ARTIFACT:
	{
		auto& drop =
		    const_cast<ADeployArtifactServiceTarget&>(static_cast<const ADeployArtifactServiceTarget&>(*target));
		TVector3 position = drop.GetTargetPos();
		position.y = GetCopterSteer().GetFlyingHeight(position);
		CmdFlyTo(position, 0.0f);
		m_fTimeSinceDrop = 0.0f;
		m_iArtifactType = drop.GetArtifactType();
		m_eState = STATE_DROPPING_LURE;
		return true;
	}
	default:
		return false;
	}
}

void AUnitRangerHelicopter::Shoot(const AServiceTarget& target, AShootingUnitComponent::Weapon range,
                                  AShootingUnitComponent::Weapon weapon, int type, RangerState state)
{
	AUnit* unit = target.GetUnit();
	FlyToShoot(*unit, range);
	GetShooterComponent()->CmdShootUnit(unit, weapon, static_cast<AShootingUnitComponent::ShootType>(type));
	m_eState = state;
}

void AUnitRangerHelicopter::FlyToShoot(AUnit& target, AShootingUnitComponent::Weapon weapon)
{
	constexpr float MAX_DISTANCE = 20.0f;
	const float side = m_bShootRight ? 1.0f : -1.0f;
	const float angle = (m_fShootAngleLeft + m_fShootAngleRight) * 0.5f * side + TMath::HALF_PI;
	const float distance = std::max(std::min(AShootingUnitComponent::GetMaxRange(weapon), MAX_DISTANCE),
	                                AShootingUnitComponent::GetMinRange(weapon));
	CmdFlyTo(target, distance, angle);
	GetShooterComponent()->SetDoUpdate(true);
}

void AUnitRangerHelicopter::CmdMiniGameGotoUnit(AUnit* unit)
{
	if (!Imp_IsOrderAllowed_FlyControlOrder())
		return;
	UnclaimTask();
	CmdFlyToStrafe(*unit, 50.0f, 0.0f, 10.0f, 100.0f);
	m_bMiniGameRunning = true;
	m_eState = STATE_MINIGAME_FOLLOWING;
}

void AUnitRangerHelicopter::CmdMiniGameGotoPosition(const TVector3& position)
{
	UnclaimTask();
	CmdFlyTo(position, 0.0f);
	m_bMiniGameRunning = true;
	m_eState = STATE_MINIGAME_FLYING;
}

void AUnitRangerHelicopter::CmdMiniGameDropArtifact(const TVector3&, int type)
{
	UnclaimTask();
	m_fTimeSinceDrop = 0.0f;
	m_iArtifactType = type;
	SetBusyFlag();
	m_bMiniGameRunning = true;
	m_eState = STATE_DROPPING_LURE;
}

// It is above the visitor at once.
void AUnitRangerHelicopter::CmdMiniGameRescueUnit(AUnit* unit)
{
	if (!static_cast<AVisitorInterface*>(unit)->CanBeRescued())
		return;
	UnclaimTask();
	SetBusyFlag();
	m_bMiniGameRunning = true;
	AHelicopterSteer& steer = GetCopterSteer();
	m_vStartPosition = steer.GetPosition();
	StartRescue(*unit);
	m_bIsUnitBeingRescued = unit->SetBeingRescued();

	TVector3 position = ::GetPosition(*unit);
	position.y = -steer.GetFlyingHeight(position);
	TVector3 offset = steer.GetFacingDir();
	offset.y = 0.0f;
	offset.RotateY(m_fHarnessAngle);
	offset.Multiply(m_fHarnessDistance);
	position.Subtract(offset);
	steer.SetPosition(position);
	steer.Command_Hover();
	steer.ResetOrientationAesthetics();
	Imp_UpdateAesthetics(0.1f);
	m_eState = STATE_RESCUE_APPROACHING;
}

bool AUnitRangerHelicopter::IsRescuingVisitor()
{
	return m_eState >= STATE_RESCUE_APPROACHING && m_eState <= STATE_RESCUE_RAISING;
}

// What it does

void AUnitRangerHelicopter::Imp_UpdateControl(float time)
{
	if (m_eState == STATE_IDLE && GetPassengerCount() >= GetMaxPassengerCount() && !IsBusy())
	{
		CmdReturnToDepot(true);
		SetBusyFlag();
	}
	AUnitHelicopterCommon::Imp_UpdateControl(time);
	switch (m_eState)
	{
	case STATE_RETIRING:
	case STATE_SUBDUING:
	case STATE_TAKING_SAMPLE:
	case STATE_VACCINATING:
	case STATE_TRANQUILISING:
	case STATE_HEALING:
		if (GetShooterComponent()->IsTargetShot())
			UpdateShooting();
		break;
	case STATE_RESCUE_APPROACHING:
		UpdateRescueApproach();
		break;
	case STATE_RESCUE_LOWERING:
		LowerHarness(time);
		break;
	case STATE_RESCUE_FASTENING:
		SetHarnessPosition();
		m_eState = STATE_RESCUE_RAISING;
		break;
	case STATE_RESCUE_RAISING:
		RaiseHarness(time);
		break;
	case STATE_BRINGING_SAMPLE:
		if (GetCopterSteer().HasArrived())
		{
			AUnitManager::GetUnitManager()->GetDiseaseManager()->FoundDisease(m_eSample);
			TaskCompleted();
		}
		break;
	case STATE_DROPPING_LURE:
		if (GetCopterSteer().HasArrived() || m_bMiniGameRunning)
		{
			DropLure();
			m_eState = STATE_LURE_DROPPED;
		}
		break;
	case STATE_LURE_DROPPED:
		m_fTimeSinceDrop += time;
		if (m_fTimeSinceDrop > AConstants::GetFloatConstant(AConstantTypes::DeployArtifactWaitTime))
			TaskCompleted();
		break;
	default:
		break;
	}
}

void AUnitRangerHelicopter::UpdateShooting()
{
	auto* target = static_cast<AUnitDinosaur*>(GetShooterComponent()->GetTarget());
	if (m_eState == STATE_TAKING_SAMPLE)
	{
		if (!target)
		{
			TaskInvalid();
			return;
		}
		m_eSample = static_cast<DISEASE_TYPES>(target->GetDisease());
		if (AUnit* place = GetSamplePlace())
		{
			CmdLand(*static_cast<AUnitBuilding*>(place));
			m_eState = STATE_BRINGING_SAMPLE;
			return;
		}
		CmdFlyAway(TVector3::VEC_ZERO);
		m_eState = STATE_FLYING_AWAY;
		return;
	}
	if (target && m_eState == STATE_VACCINATING)
	{
		for (int i = DISEASE_FLU + 1; i < DISEASE_COUNT; ++i)
		{
			const auto disease = static_cast<DISEASE_TYPES>(i);
			if (!m_abVaccinate[i])
				continue;
			if (!target->IsVaccinated(disease))
			{
				target->Vaccinate(disease);
				continue;
			}
			// The money back.
			const float cost = AUnitManager::GetUnitManager()->GetDiseaseManager()->GetVaccineCost(disease);
			AParkManager::GetPlayerInfo()->EarnProfit(static_cast<int>(cost), APlayerInfo::MONEY_FOSSILS_SOLD);
		}
	}
	else if (target && m_eState == STATE_HEALING)
	{
		const bool isBetter = AParkManager::GetParkManager()->GetRangerControllerList()->HaveUpgrade(
		    ARangerControllerList::UPGRADE_HEALING_COMPOUND);
		const float share = AConstants::GetFloatConstant(isBetter ? AConstantTypes::RangerSuperHealingCompoundRate
		                                                          : AConstantTypes::RangerHealingCompoundRate);
		if (target->IsComatose())
			target->ClearComatose();
		target->HealDino(share);
	}
	TaskCompleted();
}

AUnit* AUnitRangerHelicopter::GetSamplePlace()
{
	AUnit* institute = AParkManager::GetParkManager()->GetJpiBuilding();
	return institute ? institute : GetDepot();
}

// Backwards, or in a mini game almost forwards.
void AUnitRangerHelicopter::DropLure()
{
	constexpr unsigned int MAX_LURES = 15;
	constexpr float SPEED = 5.0f;
	AHelicopterSteer& steer = GetCopterSteer();
	TVector3 direction = steer.GetFacingDir();
	const TVector3 position = steer.GetPosition();

	AUnitFactoryUnitType* type = nullptr;
	int cost = 0;
	if (m_iArtifactType == ARTIFACT_CARNIVORE_LURE)
	{
		type = m_pCarnivoreLure;
		cost = AConstants::GetIntConstant(AConstantTypes::CarnDinoLureCost);
	}
	else if (m_iArtifactType == ARTIFACT_HERBIVORE_LURE)
	{
		type = m_pHerbivoreLure;
		cost = AConstants::GetIntConstant(AConstantTypes::HerbDinoLureCost);
	}
	AUnitArtifact* lure = nullptr;
	if (type && AParkManager::GetPlayerInfo()->HaveCost(cost, APlayerInfo::MONEY_DINOSAURS) &&
	    type->GetNumUnits() < MAX_LURES)
	{
		ShowPlayerCost(-cost);
		lure = static_cast<AUnitArtifact*>(AUnitManager::GetUnitManager()->CreateUnit(type, position, direction));
	}
	if (!lure)
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_ERROR);
		return;
	}
	if (!IsBusy())
		SetBusyFlag();
	TVector3 velocity = steer.GetVelocity();
	direction.RotateY(m_bMiniGameRunning ? ToRadians(35.0f) : TMath::PI);
	direction.Multiply(SPEED);
	velocity.Add(direction);
	lure->SetVelocity(velocity);
}

// Rescuing a visitor

void AUnitRangerHelicopter::StartRescue(AUnit& unit)
{
	m_pRescueUnit = GetUnitProxy(unit);
	CmdFlyTo(unit, m_fHarnessDistance, m_fHarnessAngle);
	m_bIsUnitBeingRescued = false;
	m_eState = STATE_RESCUE_APPROACHING;
}

void AUnitRangerHelicopter::ReturnToStart()
{
	if (m_bMiniGameRunning)
		GetCopterSteer().SetPosition(m_vStartPosition);
}

void AUnitRangerHelicopter::CancelRescue()
{
	ReturnToStart();
	StopWinchSound();
	m_pRescueUnit = nullptr;
	TaskInvalid();
}

void AUnitRangerHelicopter::StopWinchSound()
{
	if (m_iWinchSound < 0)
		return;
	ASoundManager::GetInstance()->StopSound(m_iWinchSound);
	m_iWinchSound = -1;
}

void AUnitRangerHelicopter::AttachHarness()
{
	m_pHarness->AttachToUnit(GetAnimatableObject(), m_pHarnessLocator, nullptr);
}

void AUnitRangerHelicopter::SetHarnessPosition()
{
	m_pHarness->SetQuatDirect(m_qHarnessRotation);
	m_pHarness->SetTranslateDirect(TVector3(m_vHarnessHome.x, -m_fHarnessHeight, m_vHarnessHome.z));
}

void AUnitRangerHelicopter::UpdateRescueApproach()
{
	constexpr float DISTANCE_TO_STOP_UNIT = 5.0f;
	AVisibleUnit* unit = GetUnit(m_pRescueUnit);
	if (!unit || unit->IsUnitDead())
	{
		CancelRescue();
		return;
	}
	AHelicopterSteer& steer = GetCopterSteer();
	if (!steer.HasArrived())
	{
		if (m_bIsUnitBeingRescued)
			return;
		TVector3 distance = steer.GetPosition();
		distance.Subtract(::GetPosition(*unit));
		distance.y = 0.0f;
		if (distance.MagnitudeSq() >= DISTANCE_TO_STOP_UNIT * DISTANCE_TO_STOP_UNIT)
			return;
		if (!unit->SetBeingRescued())
		{
			CancelRescue();
			return;
		}
		m_bIsUnitBeingRescued = true;
		if (!m_bMiniGameRunning)
			SetBusyFlag();
		return;
	}

	if (!m_bIsUnitBeingRescued && !unit->SetBeingRescued())
	{
		CancelRescue();
		return;
	}
	steer.Command_Hover();
	m_pHarnessLocator->GetTranslate(m_vHarnessHome);
	m_pHarnessLocator->GetQuaternion(m_qHarnessRotation);
	m_pHarness->DetachFromUnit(nullptr);
	m_pHarness->SetTranslateDirect(m_vHarnessHome);
	m_fHarnessHeight = -m_vHarnessHome.y;
	unit->GetAnimatableObject()->GetLocatorSet()->GetLocator(PERSON_LOCATOR)->GetTranslateTest(m_vRescuePosition);
	m_vRescuePosition.y -= m_fHarnessPersonHeight;
	ASoundManager* sounds = ASoundManager::GetInstance();
	m_iWinchSound = sounds->PlaySound3D(SOUND_WINCH, steer.GetPosition());
	sounds->SetPitch(m_iWinchSound, WINCH_PITCH_LOWERING);
	if (!m_bMiniGameRunning && !m_bIsUnitBeingRescued)
		SetBusyFlag();
	m_bIsUnitBeingRescued = true;
	m_eState = STATE_RESCUE_LOWERING;
}

void AUnitRangerHelicopter::LowerHarness(float time)
{
	m_pHarnessLocator->GetQuaternion(m_qHarnessRotation);
	m_fHarnessHeight -= time * LOWERING_SPEED;
	const float lowest = -m_vRescuePosition.y;
	if (lowest > m_fHarnessHeight)
	{
		m_fHarnessHeight = lowest;
		AVisibleUnit* unit = GetUnit(m_pRescueUnit);
		if (unit && !unit->IsDying() && unit->IsVisitor())
		{
			ASoundManager* sounds = ASoundManager::GetInstance();
			if (m_iWinchSound == -1)
				m_iWinchSound = sounds->PlaySound3D(SOUND_WINCH, ::GetPosition(*this));
			sounds->SetPitch(m_iWinchSound, WINCH_PITCH_RAISING);
			if (m_bIsUnitBeingRescued && unit->IsBeingRescued())
				AttachToHarness();
		}
		m_eState = STATE_RESCUE_FASTENING;
	}
	m_pHarnessLocator->GetTranslate(m_vHarnessHome);
	SetHarnessPosition();
}

void AUnitRangerHelicopter::RaiseHarness(float time)
{
	m_pHarnessLocator->GetTranslate(m_vHarnessHome);
	m_pHarnessLocator->GetQuaternion(m_qHarnessRotation);
	m_fHarnessHeight += time * RAISING_SPEED;
	SetHarnessPosition();
	if (m_fHarnessHeight > -m_vHarnessHome.y)
		FinishRescue();
}

void AUnitRangerHelicopter::FinishRescue()
{
	AVisibleUnit* unit = GetUnit(m_pRescueUnit);
	StopWinchSound();
	AttachHarness();
	if (!unit)
	{
		CancelRescue();
		return;
	}
	unit->SetRescued();
	unit->GetSteerPointer()->SetPosition(TVector3(m_vHarnessHome.x, -m_fHarnessHeight, m_vHarnessHome.z));
	if (!AddPassenger(m_pRescueUnit))
		unit->UnitExitPark();
	m_pRescueUnit = nullptr;
	if (m_bMiniGameRunning)
		AParkManager::GetPlayerInfo()->EarnProfit(
		    AConstants::GetIntConstant(AConstantTypes::MiniGameRangerRescueProfit), APlayerInfo::MONEY_FOSSILS_SOLD);
	ReturnToStart();
	TaskCompleted();
}

void AUnitRangerHelicopter::AttachToHarness()
{
	AVisibleUnit* unit = GetUnit(m_pRescueUnit);
	if (!unit)
		return;
	AAnimatableObject* person = unit->GetAnimatableObject();
	person->PlayAnim(OBJECT_ANIM_OBJ, "harn_lp", true, false);
	person->AttachToUnit(m_pHarness, m_pHarnessPersonLocator, person->GetLocatorSet()->GetLocator(PERSON_LOCATOR));
}

// The passengers

void AUnitRangerHelicopter::SeatPassenger(AVisibleUnit* unit)
{
	if (!unit)
		return;
	AAnimatableObject* person = unit->GetAnimatableObject();
	person->DetachFromUnit(nullptr);
	person->StopAllUserAnimationsInstant(true);
	person->PlayAnim(OBJECT_ANIM_SIT, "hel_lp", true, false);
	person->AttachToUnit(GetAnimatableObject(), m_pSeatLocator, person->GetLocatorSet()->GetLocator(PERSON_LOCATOR));
	unit->SetVisible(true);
}

void AUnitRangerHelicopter::UpdatePassengerModels()
{
	if (GetPassengerCount() == 0)
		return;
	SeatPassenger(GetUnit(GetPassenger(0)));
	for (int i = 1; i < GetPassengerCount(); ++i)
	{
		AVisibleUnit* unit = GetUnit(GetPassenger(i));
		if (!unit || !unit->IsVisitor())
			continue;
		unit->GetAnimatableObject()->DetachFromUnit(nullptr);
		unit->SetVisible(false);
	}
}

bool AUnitRangerHelicopter::AddPassenger(const Toshi::TManagedPtr<AUnitProxy>& unit)
{
	if (!AUnitHelicopter::AddPassenger(unit))
		return false;
	UpdatePassengerModels();
	return true;
}

void AUnitRangerHelicopter::RemovePassenger(const Toshi::TManagedPtr<AUnitProxy>& unit)
{
	AUnitHelicopter::RemovePassenger(unit);
	AVisibleUnit* visitor = GetUnit(unit);
	if (visitor && visitor->IsVisitor())
		visitor->GetAnimatableObject()->DetachFromUnit(nullptr);
	UpdatePassengerModels();
}

// The rope

void AUnitRangerHelicopter::Imp_UpdateAesthetics(float time)
{
	constexpr float ROPE_WIDTH = 0.5f;
	AUnitHelicopter::Imp_UpdateAesthetics(time);
	if (m_eState < STATE_RESCUE_LOWERING || m_eState > STATE_RESCUE_RAISING)
	{
		if (m_pRope)
			GetParticleSystem()->StopParticles(m_pRope);
		m_pRope = nullptr;
		return;
	}
	TVector3 top;
	TVector3 bottom;
	m_pHarnessLocator->GetTranslate(top);
	m_pHarness->GetTranslateDirect(bottom);
	if (!m_pRope)
	{
		m_pRope = GetParticleSystem()->CreateRopeParticles();
		m_pRope->SetRopeWidth(ROPE_WIDTH);
	}
	m_pRope->ResetPoints();
	m_pRope->AddPoint(top);
	m_pRope->AddPoint(bottom);
}

} // namespace jpog

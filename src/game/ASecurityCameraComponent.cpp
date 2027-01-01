#include "game/ASecurityCameraComponent.h"

#include "game/AAnimatableObject.h"
#include "game/AAttachedTransform.h"
#include "game/AConstants.h"
#include "game/ALocator.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASecurityManager.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSceneObject.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(ASecurityCameraComponent, AUnitComponent, 0x10000)
JPOG_DEFINE_CREATE_FUNCTIONS(ASecurityCameraComponent)

AAccessorTable ASecurityCameraComponent::sm_oAccessorTable;
float ASecurityCameraComponent::m_fCameraTurnRate = 0.3f;
float ASecurityCameraComponent::m_fCameraGoalTolerance = 0.02f;
float ASecurityCameraComponent::m_fDinoScanDelta = 5.0f;
float ASecurityCameraComponent::m_fVisitorSecurityDelta = 5.0f;
float ASecurityCameraComponent::m_fVisitorSecurityOffset = 0.05f;

namespace
{

constexpr unsigned int MAX_UNITS = 500;
constexpr float CHECK_PERIOD = 5.0f; // of dinosaurs and visitors
constexpr float LOOK_PERIOD = 4.0f;
constexpr float LOOK_DISTANCE = 5.0f;
constexpr int EVENT_BREAKOUT = 0x2D;
constexpr int EVENT_ENRAGED = 0x2E;
constexpr int EVENT_SICK_CARNIVORE = 0x43;
constexpr int EVENT_SICK_HERBIVORE = 0x44;

// From `from` to `to`.
float GetAngle(const TVector2& from, const TVector2& to)
{
	return static_cast<float>(std::atan2(static_cast<double>(TVector2::CrossProduct(from, to)),
	                                     static_cast<double>(TVector2::DotProduct(from, to))));
}

// Whether something of the terrain is between them.
bool IsObstructed(const TVector3& from, const TVector3& to)
{
	const auto cell = [](float value) { return static_cast<unsigned int>(static_cast<int>(value)); };
	return AParkManager::GetTerrain()->IsLineObstructed(cell(from.x), cell(from.z), cell(to.x), cell(to.z), nullptr,
	                                                    true, false);
}

} // namespace

void ASecurityCameraComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	using Get = void (ASecurityCameraComponent::*)(PPropertyValue&);
	using Set = void (ASecurityCameraComponent::*)(const PPropertyValue&);
	using CanModify = void (ASecurityCameraComponent::*)(bool&, bool&);
	const auto add = [](const char* name, Get get, CanModify canModify, Set modify)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	using This = ASecurityCameraComponent;
	// As in the original, CanViewCameraVision isn't used.
	add("ViewCamera", nullptr, nullptr, &This::ViewCameraVision);
	add("DinoDetected", &This::GetDinoEnragedState, &This::CanChangeDinoEnragedState, &This::ModifyDinoEnragedState);
	add("BreakoutDetected", &This::GetBreakoutDetectedState, &This::CanChangeBreakoutDetectedState,
	    &This::ModifyBreakoutDetectedState);
}

void ASecurityCameraComponent::DeinitialiseStatic()
{
}

ASecurityCameraComponent::ASecurityCameraComponent()
    : AUnitComponent(true), m_eTriggerOnEnragedDino(TRIGGER_OFF), m_eTriggerOnBreakoutDetected(TRIGGER_ON),
      m_iCameraLookState(LOOK_TURN), m_fVisionRangeSquared(625.0f), m_fVisionRange(25.0f),
      m_fDSinceLastRandomLook(0.0f), m_vDesiredFacing3D(0.0f, 0.0f, 0.0f), m_vDesiredFacing(TVector2::VEC_POSX),
      m_vCurrentFacing(TVector2::VEC_POSX), m_vTarget(0.0f, 0.0f, 0.0f), m_vLocatorFacing(0.0f, 0.0f, 0.0f),
      m_fYaw(0.0f), m_fPitch(0.0f), m_fDLastDinoSearch(0.0f), m_fDLastMailPost(60.0f), m_fDLastBreakoutMailPost(60.0f),
      m_fMailInterval(60.0f), m_fDLastVisitorSecurity(0.0f), m_pLocator(nullptr), m_fMaxTurnAngle(0.0f),
      m_fFollowTargetRange(16.0f), m_i8C(0), m_bIsFacingForced(false)
{
	m_fVisitorSecurityDelta = AConstants::GetFloatConstant(AConstantTypes::VisNearCameraCheckPeriod);
	m_fVisitorSecurityOffset = AConstants::GetFloatConstant(AConstantTypes::VisSecBoostNearCamera);
}

ASecurityCameraComponent::~ASecurityCameraComponent()
{
	if (ASecurityManager* manager = AParkManager::GetSecurityManager()) // the original expects one
		manager->RemoveCamera(this);
	if (AVisibleUnit* camera = GetCameraUnit()) // and a camera
		camera->UnitExitPark();
}

void ASecurityCameraComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	const auto read = [&](auto& value, const char* name)
	{ return AUnitFactoryUnitType::GetUnitAttribute(value, name, properties); };
	TPCString locator;
	if (read(locator, "LocatorName"))
	{
		m_pLocator = GetOwnerBuilding()->GetAnimatableObject()->GetLocatorSet()->GetLocator(locator.GetCString());
		m_pLocator->GetForwardX(m_vLocatorFacing);
	}
	read(m_fMailInterval, "MailInterval");
	if (read(m_fVisionRange, "VisionRange"))
		m_fVisionRangeSquared = m_fVisionRange * m_fVisionRange;
	if (read(m_fMaxTurnAngle, "MaxTurnAngle"))
		m_fMaxTurnAngle = TMath::PI / 180.0f * m_fMaxTurnAngle;
	else
		m_fMaxTurnAngle = 0.0f;
	read(m_fFollowTargetRange, "FollowTargetRange");
	m_vCurrentFacing.SetXZFromVector3(GetOwnerBuilding()->GetSteer().GetFacingDir());
}

void ASecurityCameraComponent::PostDeserialiseLink()
{
	ASecurityCameraComponent::OnPostCreate(); // the same code in the original
}

void ASecurityCameraComponent::OnPostCreate()
{
	CreateCameraObject();
	GetCameraUnit()->GetAnimatableObject()->AttachToUnit(GetOwnerBuilding()->GetAnimatableObject(), m_pLocator,
	                                                     nullptr);
	LookAtTarget(GetRandomLookAtTarget());
	AParkManager::GetSecurityManager()->AddCamera(this);
}

bool ASecurityCameraComponent::Serialise(ASaveData& data)
{
	data.PutValue("m_eTriggerOnEnragedDino", static_cast<unsigned int>(m_eTriggerOnEnragedDino));
	data.PutValue("m_eTriggerOnBreakoutDetected", static_cast<unsigned int>(m_eTriggerOnBreakoutDetected));
	data.PutValue("m_iCameraLookState", m_iCameraLookState);
	data.PutValue("m_fDSinceLastRandomLook", m_fDSinceLastRandomLook);
	data.PutValue("m_vDesiredFacing3D", m_vDesiredFacing3D);
	data.PutValue("m_vDesiredFacing", m_vDesiredFacing);
	data.PutValue("m_vCurrentFacing", m_vCurrentFacing);
	data.PutValue("m_vTarget", m_vTarget);
	data.PutValue("m_fYaw", m_fYaw);
	data.PutValue("m_fPitch", m_fPitch);
	data.PutValue("m_fDLastDinoSearch", m_fDLastDinoSearch);
	data.PutValue("m_fDLastMailPost", m_fDLastMailPost);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pFollowedUnit);
	return true;
}

bool ASecurityCameraComponent::Deserialise(ASaveData& data)
{
	unsigned int value = 0;
	data.GetValue("m_eTriggerOnEnragedDino", value);
	m_eTriggerOnEnragedDino = static_cast<TriggerState>(value);
	data.GetValue("m_eTriggerOnBreakoutDetected", value);
	m_eTriggerOnBreakoutDetected = static_cast<TriggerState>(value);
	data.GetValue("m_iCameraLookState", m_iCameraLookState);
	data.GetValue("m_fDSinceLastRandomLook", m_fDSinceLastRandomLook);
	data.GetValue("m_vDesiredFacing3D", m_vDesiredFacing3D);
	data.GetValue("m_vDesiredFacing", m_vDesiredFacing);
	data.GetValue("m_vCurrentFacing", m_vCurrentFacing);
	data.GetValue("m_vTarget", m_vTarget);
	data.GetValue("m_fYaw", m_fYaw);
	data.GetValue("m_fPitch", m_fPitch);
	data.GetValue("m_fDLastDinoSearch", m_fDLastDinoSearch);
	data.GetValue("m_fDLastMailPost", m_fDLastMailPost);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pFollowedUnit);
	return true;
}

AAccessorTable* ASecurityCameraComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* ASecurityCameraComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void ASecurityCameraComponent::Imp_UpdateControl(float time)
{
	UpdateLookAt(time);
	if (GetOwnerBuilding()->IsDamagedStopWorking())
		return;
	if (m_fDLastVisitorSecurity > CHECK_PERIOD)
	{
		m_fDLastVisitorSecurity = 0.0f;
		UpdateVisitorSecurity();
	}
	if (m_fDLastDinoSearch > CHECK_PERIOD)
	{
		DinoState state;
		if (const AUnitDinosaur* dinosaur = ScanForSickOrEnragedDino(state, DINO_ANY_TYPE, false, true))
		{
			if (!dinosaur->IsComatose() && HasMinMailTimeElapsed() && m_eTriggerOnEnragedDino == TRIGGER_ON &&
			    state != DINO_ANY_STATE)
			{
				const int event = state == DINO_ENRAGED     ? EVENT_ENRAGED
				                  : dinosaur->IsCarnivore() ? EVENT_SICK_CARNIVORE
				                                            : EVENT_SICK_HERBIVORE;
				AParkManager::GetParkEventSystem()->AddUnitEvent(
				    event, jpog::GetUnitProxy(*dinosaur), PPropertyValue(dinosaur->GetTypeInfo()->GetScreenName()));
				ResetMinMailTimeElapsed();
			}
		}
		m_fDLastDinoSearch = 0.0f;
	}
	m_fDLastDinoSearch += time;
	m_fDLastMailPost += time;
	m_fDLastBreakoutMailPost += time;
	m_fDLastVisitorSecurity += time;
}

// Quirk `camera-height`: the height of the camera counts, but not that of the place.
bool ASecurityCameraComponent::AlertBreakout(const TVector2& position, const Toshi::TManagedPtr<AUnitProxy>& unit)
{
	if (!HasMinMailTimeElapsed_Breakout())
		return false;
	const TVector3 place(position.x, 0.0f, position.y);
	if (TVector3::DistanceSq(GetOwner()->GetSteer().GetPosition(), place) > m_fVisionRangeSquared)
		return false;
	if (m_eTriggerOnBreakoutDetected == TRIGGER_ON)
	{
		AParkManager::GetParkEventSystem()->AddUnitEvent(
		    EVENT_BREAKOUT, unit, PPropertyValue(AUnit::GetUnitFromProxy(unit)->GetTypeInfo()->GetScreenName()));
		ResetMinMailTimeElapsed_Breakout();
	}
	return true;
}

void ASecurityCameraComponent::GetBreakoutDetectedState(PPropertyValue& value)
{
	value = static_cast<int>(m_eTriggerOnBreakoutDetected);
}

void ASecurityCameraComponent::CanChangeBreakoutDetectedState(bool& canDecrease, bool& canIncrease)
{
	canDecrease = true;
	canIncrease = true;
}

void ASecurityCameraComponent::ModifyBreakoutDetectedState(const PPropertyValue&)
{
	m_eTriggerOnBreakoutDetected = m_eTriggerOnBreakoutDetected == TRIGGER_ON ? TRIGGER_OFF : TRIGGER_ON;
}

// Only sets the first one.
void ASecurityCameraComponent::CanViewCameraVision(bool& canDecrease, bool&)
{
	canDecrease = !GetOwnerBuilding()->IsDamagedStopWorking();
}

void ASecurityCameraComponent::ViewCameraVision(const PPropertyValue&)
{
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(5),
	                                        static_cast<ASoundManager::VOICETYPE>(6));
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(
	    jpog::CreateSecurityCameraState(*GetOwnerBuilding()));
}

void ASecurityCameraComponent::GetDinoEnragedState(PPropertyValue& value)
{
	value = static_cast<int>(m_eTriggerOnEnragedDino);
}

void ASecurityCameraComponent::CanChangeDinoEnragedState(bool& canDecrease, bool& canIncrease)
{
	canDecrease = true;
	canIncrease = true;
}

void ASecurityCameraComponent::ModifyDinoEnragedState(const PPropertyValue&)
{
	m_eTriggerOnEnragedDino = m_eTriggerOnEnragedDino == TRIGGER_ON ? TRIGGER_OFF : TRIGGER_ON;
}

AUnit* ASecurityCameraComponent::FindVisitorInArea()
{
	const TVector3 position = GetOwner()->GetSteer().GetPosition();
	unsigned int count;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(position, m_fFollowTargetRange, count,
	                                                                             false, MAX_UNITS, false, nullptr);
	TVector2 facing;
	facing.SetXZFromVector3(m_vLocatorFacing);
	facing.Normalise();
	AUnit* dinosaur = nullptr;
	AUnit* vehicle = nullptr;
	AUnit* visitor = nullptr;
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		const bool isDinosaur = unit->IsDinosaur();
		const bool isVehicle = unit->IsVehicle();
		const bool isVisitor = unit->IsVisitor();
		if ((!isDinosaur && !isVehicle && !isVisitor) || unit->IsUnitDead() || (dinosaur && isDinosaur) ||
		    (vehicle && isVehicle) || (visitor && isVisitor))
			continue;
		if (m_fMaxTurnAngle != 0.0f)
		{
			TVector2 way;
			way.SetXZFromVector3(unit->GetSteer().GetPosition() - position);
			way.Normalise();
			if (std::fabs(GetAngle(way, facing)) > std::fabs(m_fMaxTurnAngle))
				continue;
		}
		if (IsObstructed(position, unit->GetSteer().GetPosition()))
			continue;
		if (isDinosaur)
			dinosaur = unit;
		else if (isVisitor)
			visitor = unit;
		else
			vehicle = unit;
	}
	return dinosaur ? dinosaur : vehicle ? vehicle : visitor;
}

TVector3 ASecurityCameraComponent::GetRandomLookAtTarget()
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	TVector3 target;
	if (m_fMaxTurnAngle != 0.0f)
	{
		const float angle = random.GetFloat2() * m_fMaxTurnAngle;
		target = m_vLocatorFacing;
		target.RotateY(angle);
	}
	else
	{
		target.x = random.GetFloat2();
		target.y = 0.0f;
		target.z = random.GetFloat2();
	}
	target.Multiply(LOOK_DISTANCE);
	target.Add(GetOwner()->GetSteer().GetPosition());
	return target;
}

AUnitDinosaur* ASecurityCameraComponent::ScanForSickOrEnragedDino(DinoState& state, DinoType type, bool isFiltered,
                                                                  bool isSightChecked)
{
	const TVector3 position = GetOwner()->GetSteer().GetPosition();
	unsigned int count;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    position, m_fVisionRange, count, false, MAX_UNITS, false, AUnitDinosaur::MatchIsLiveDinosaur);
	for (unsigned int i = 0; i < count; ++i)
	{
		auto* dinosaur = static_cast<AUnitDinosaur*>(units[i].m_pUnit);
		if (isSightChecked && IsObstructed(position, dinosaur->GetSteer().GetPosition()))
			continue;
		const bool isEnraged = dinosaur->IsEnraged() && !dinosaur->IsComatose();
		if (!isFiltered)
		{
			state = isEnraged ? DINO_ENRAGED : dinosaur->IsSick() ? DINO_SICK : DINO_ANY_STATE;
			return dinosaur;
		}
		if ((state == DINO_ENRAGED && !isEnraged) || (state == DINO_SICK && !dinosaur->IsSick()))
			continue;
		const bool isCarnivore =
		    dinosaur->GetDinoInfo()->GetFoodGroup() == static_cast<ADinoConstants::DinoClassEatGroup>(1);
		if (type == DINO_ANY_TYPE || (type == DINO_CARNIVORE && isCarnivore) ||
		    (type == DINO_HERBIVORE && !isCarnivore))
			return dinosaur;
	}
	return nullptr;
}

void ASecurityCameraComponent::LookAtTarget(const TVector3& target)
{
	m_vTarget = target;
	m_vDesiredFacing3D = target - GetOwner()->GetSteer().GetPosition();
	m_vDesiredFacing.SetXZFromVector3(m_vDesiredFacing3D);
	m_vDesiredFacing.Normalise();
	m_iCameraLookState = LOOK_TURN;
}

void ASecurityCameraComponent::SetFollowTarget(AUnit* unit)
{
	m_pFollowedUnit = jpog::GetUnitProxy(*unit);
	LookAtTarget(unit->GetSteer().GetPosition());
	m_iCameraLookState = LOOK_FOLLOW;
}

void ASecurityCameraComponent::UpdateLookAt(float time)
{
	if (m_iCameraLookState == LOOK_WAIT)
	{
		m_fDSinceLastRandomLook += time;
		if (m_fDSinceLastRandomLook <= LOOK_PERIOD)
			return;
		if (AUnit* unit = FindVisitorInArea())
			SetFollowTarget(unit);
		else
			LookAtTarget(GetRandomLookAtTarget());
		m_fDSinceLastRandomLook = 0.0f;
		return;
	}
	if (m_iCameraLookState == LOOK_FOLLOW)
	{
		AUnit* unit = AUnit::GetUnitFromProxy(m_pFollowedUnit);
		if (unit == nullptr ||
		    TVector3::DistanceSq(GetOwner()->GetSteer().GetPosition(), unit->GetSteer().GetPosition()) >
		        m_fFollowTargetRange * m_fFollowTargetRange ||
		    unit->IsUnitDead())
		{
			m_iCameraLookState = LOOK_WAIT;
			return;
		}
		if (!m_vTarget.IsEqual(unit->GetSteer().GetPosition()))
		{
			LookAtTarget(unit->GetSteer().GetPosition());
			m_iCameraLookState = LOOK_FOLLOW;
		}
	}
	AAnimatableObject* model = GetCameraUnit()->GetAnimatableObject();
	if (!m_bIsFacingForced && !model->IsVisible())
		return;

	const float angle = GetAngle(m_vCurrentFacing, m_vDesiredFacing);
	if (!GetOwnerBuilding()->IsDamagedStopWorking())
	{
		if (angle > m_fCameraGoalTolerance)
			m_fYaw = -(m_fCameraTurnRate * time) + m_fYaw;
		else if (angle < -m_fCameraGoalTolerance)
			m_fYaw = m_fCameraTurnRate * time + m_fYaw;
		else if (m_iCameraLookState != LOOK_FOLLOW)
			m_iCameraLookState = LOOK_WAIT;
	}
	m_vCurrentFacing.SetXZFromVector3(m_vLocatorFacing);
	m_vCurrentFacing.Rotate(m_fYaw);
	Toshi::TQuaternion rotation = Toshi::TQuaternion::IDENTITY;
	rotation.RotateAroundAxis(TVector3::VEC_NEGZ, m_fYaw);
	model->AttachedTransform().Transform().SetQuat(rotation);
}

void ASecurityCameraComponent::UpdateVisitorSecurity()
{
	unsigned int count;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    GetOwner()->GetSteer().GetPosition(), m_fVisionRange, count, false, MAX_UNITS, false,
	    AVisitorInterface::MatchIsLiveVisitor);
	for (unsigned int i = 0; i < count; ++i)
	{
		auto* visitor = static_cast<AVisitorInterface*>(units[i].m_pUnit);
		if (visitor->GetCurrentState() == AVisitorData::VSTATE_NORMAL)
			visitor->ChangeVisitorDrive(AVisitorInterface::DRIVE_SECURITY, m_fVisitorSecurityOffset,
			                            static_cast<AVisitorData::VisitorThoughts>(0xC));
		else if (visitor->IsOrderAllowed_Rescue())
			visitor->SetWaitToBeRescued(true, false, true);
	}
}

void ASecurityCameraComponent::CreateCameraObject()
{
	m_pCameraUnit = jpog::GetUnitProxy(*AUnitManager::GetUnitManager()->CreateUnit(
	    "camera", GetOwner()->GetSteer().GetPosition(), TVector3::VEC_POSY));
}

// Quirk `camera-facing`: the angle between the building and its camera is only worked out once, for the first camera
// that asks.
TVector2 ASecurityCameraComponent::CameraFacingRelativeToLocatorFacing()
{
	TVector3 direction;
	m_pLocator->GetForward(direction);
	TVector2 locatorFacing;
	locatorFacing.SetXZFromVector3(direction);
	TVector2 buildingFacing;
	buildingFacing.SetXZFromVector3(GetOwnerBuilding()->GetSteer().GetFacingDir());
	static const float s_fAngle = GetAngle(buildingFacing, locatorFacing);
	TVector2 facing = m_vCurrentFacing;
	facing.Rotate(s_fAngle);
	return facing;
}

AUnitBuilding* ASecurityCameraComponent::GetOwnerBuilding()
{
	return static_cast<AUnitBuilding*>(GetOwner());
}

AVisibleUnit* ASecurityCameraComponent::GetCameraUnit()
{
	return static_cast<AVisibleUnit*>(AUnit::GetUnitFromProxy(m_pCameraUnit));
}

const TVector2& ASecurityCameraComponent::CameraFacing()
{
	return m_vCurrentFacing;
}

void ASecurityCameraComponent::ShowCameraAttachment()
{
	GetCameraUnit()->SetVisible(true);
}

void ASecurityCameraComponent::HideCameraAttachment()
{
	GetCameraUnit()->SetVisible(false);
}

void ASecurityCameraComponent::ResetMinMailTimeElapsed_Breakout()
{
	m_fDLastBreakoutMailPost = 0.0f;
}

bool ASecurityCameraComponent::HasMinMailTimeElapsed_Breakout()
{
	return m_fDLastBreakoutMailPost > m_fMailInterval;
}

void ASecurityCameraComponent::ResetMinMailTimeElapsed()
{
	m_fDLastMailPost = 0.0f;
}

bool ASecurityCameraComponent::HasMinMailTimeElapsed()
{
	return m_fDLastMailPost > m_fMailInterval;
}

void ASecurityCameraComponent::ForceFacingUpdate(bool isForced)
{
	m_bIsFacingForced = isForced;
}

void ASecurityCameraComponent::SetMaxCameraRange(const float& angle)
{
	m_fMaxTurnAngle = angle;
}

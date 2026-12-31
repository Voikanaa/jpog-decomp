#include "game/AVisBalloonComponent.h"

#include "game/AAnimatableObject.h"
#include "game/ABalloonSteer.h"
#include "game/ABalloonWaypointState.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ADoorAnimation.h"
#include "game/ALocale.h"
#include "game/ALocator.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitStaff.h"
#include "game/AVisitorTemptation.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

constexpr int SOUND_ERROR = 0xB;
constexpr int SOUND_JUMP = 0x2AD;
constexpr int EVENT_CRASH = 0x8A;

constexpr int TEXT_PLACE_WAYPOINTS = 0x1471;
constexpr int TEXT_NO_MONEY = 0x1082; // the heading of the next
constexpr int TEXT_CANNOT_PAY = 0x1084;
constexpr int TEXT_NOT_POSSIBLE = 0x1009; // the heading of the next
constexpr int TEXT_HAS_BALLOON = 0x1086;
constexpr int TEXT_BUY_FOR = 0x244B;

constexpr float MIN_QUALITY = 0.3f;
constexpr float EJECT_DISTANCE = 3.0f;
constexpr float MIN_WAIT_TIME = 2.0f;
constexpr float MIN_CRASH_TIME = 600.0f;
constexpr float CRASH_TIME_RANGE = 300.0f;
constexpr float SEA_HEIGHT = 10.0f; // waypoints don't get lower
constexpr float SKY_HEIGHT = 40.0f;

using Waypoint = Toshi::TNodeWrapper<AUnit>;

int GetPrice()
{
	return AConstants::GetIntConstant(AConstantTypes::ReplaceBalloonCost);
}

void ShowMessage(const TLString& heading, int text)
{
	auto* state = new AMessagePopupState(heading, Toshi::TSystem::GetLocale()->Get(text), true,
	                                     AGUICommands::COMMAND_OK, AGUICommands::COMMAND_NONE,
	                                     AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, 60.0f);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(state);
}

void ShowError(int heading, int text)
{
	ASoundManager::GetInstance()->PlaySound(SOUND_ERROR);
	ShowMessage(Toshi::TSystem::GetLocale()->Get(heading), text);
}

} // namespace

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AVisBalloonComponent, AVisRideComponent, 0x10001)
JPOG_DEFINE_CREATE_FUNCTIONS(AVisBalloonComponent)

AAccessorTable AVisBalloonComponent::sm_oAccessorTable;
const TCString AVisBalloonComponent::m_scoBalloonVisitorLocatorName("bld_loc1");
const TCString AVisBalloonComponent::m_scoWaypointUnitName("waypoint");
const TCString AVisBalloonComponent::m_scoBalloonLocatorName("bld_loc1");
const TCString AVisBalloonComponent::m_scoDoorUpAnimName("door_up");
const TCString AVisBalloonComponent::m_scoDoorDownAnimName("door_dn");
const float AVisBalloonComponent::m_scfDefaultViewingRadius = 120.0f;
const float AVisBalloonComponent::sm_cfWaypointHeightIncrease = 3.0f;

void AVisBalloonComponent::InitialiseStatic()
{
	using This = AVisBalloonComponent;
	sm_oAccessorTable.Initialise(AVisRideComponent::StaticGetAccessorTable());
	const auto add = [](const char* name, void (This::*get)(PPropertyValue&),
	                    void (This::*canModify)(bool&, bool&) = nullptr,
	                    void(This::* modify)(const PPropertyValue&) = nullptr)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	add("SetWaypoint", nullptr, &This::CanCreatePath, &This::CreatePath);
	add("PurchaseBalloon", nullptr, &This::CanPurchaseBalloon, &This::PurchaseBalloon);
	add("ViewPhotos", nullptr, &This::CanViewPhotos, &This::ViewPhotos);
	add("ViolentExperience", &This::GetViolentExperience);
	add("NonviolentExperience", &This::GetNonviolentExperience);
	add("EnvironmentExperience", &This::GetEnvironmentExperience);
	add("ExperienceScore", &This::GetExperienceScore);
}

void AVisBalloonComponent::DeinitialiseStatic()
{
}

AVisBalloonComponent::AVisBalloonComponent()
{
	m_fMinWait = MIN_WAIT_TIME;
	CalcNextCrashTime();
}

AVisBalloonComponent::~AVisBalloonComponent()
{
	if (m_oVisitors.GetNumElements() > 0)
		AVisBalloonComponent::DetachVisitorsFromRide();
	if (AUnit* balloon = GetBalloonUnit())
	{
		AUnitManager::GetUnitManager()->DestroyUnit(balloon);
		m_pBalloon = nullptr;
	}
	DeleteWaypoints();
}

AAccessorTable* AVisBalloonComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AVisBalloonComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AVisRideComponent::Initialise(owner, properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iRideDoorAnimation, "RideOpenDoor", properties);
}

void AVisBalloonComponent::OnPostCreate()
{
	if (m_eState != BALLOON_NONE && !m_pBalloon)
		SpawnBalloon();
}

bool AVisBalloonComponent::Serialise(ASaveData& data)
{
	AVisRideComponent::Serialise(data);
	data.StartSubSection("AVisBalloonComponent");
	data.PutValue("RideOpen", m_bRideDoorsOpen);
	data.PutValue("RideOpenDoorAnim", m_iRideDoorAnimation);
	data.PutValue("CapsuleDoorOpen", m_bBalloonDoorOpen);
	data.PutValue("State", static_cast<int>(m_eState));
	data.StartSubSection("WaypointList");
	const int count = m_oWaypoints.Count();
	data.PutValue("WaypointListCount", count);
	int next = -1; // none, or the way back
	int index = 0;
	for (Waypoint* waypoint = m_oWaypoints.Begin(); waypoint != m_oWaypoints.End(); waypoint = waypoint->Next())
	{
		data.StartSubSection("ListItem");
		waypoint->m_pObject->Serialise(data);
		data.EndSubSection("ListItem");
		if (waypoint == m_pNextWaypoint)
			next = index;
		++index;
	}
	data.EndSubSection("WaypointList");
	data.PutValue("NextWaypointNum", next);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pBalloon);
	data.PutValue("RideComplete", m_bRideComplete);
	data.PutValue("WaitTillNextCrash", m_fTimeUntilCrash);
	const char* analyser = m_oAnalyser.GetClass().GetName();
	data.StartSubSection(analyser);
	m_oAnalyser.Serialise(data);
	data.EndSubSection(analyser);
	data.EndSubSection("AVisBalloonComponent");
	return true;
}

// The original leaves the numbers unset if the save doesn't have them.
bool AVisBalloonComponent::Deserialise(ASaveData& data)
{
	AVisRideComponent::Deserialise(data);
	data.StartSubSection("AVisBalloonComponent");
	data.GetValue("RideOpen", m_bRideDoorsOpen);
	int doorAnimation = 0; // the building's settings have it
	data.GetValue("RideOpenDoorAnim", doorAnimation);
	data.GetValue("CapsuleDoorOpen", m_bBalloonDoorOpen);
	int state = m_eState;
	data.GetValue("State", state);
	m_eState = static_cast<BalloonState>(state);
	data.StartSubSection("WaypointList");
	int count = 0;
	data.GetValue("WaypointListCount", count);
	for (int i = 0; i < count; ++i)
	{
		data.StartSubSection("ListItem");
		AUnitStaff* unit = CreateWaypointUnit();
		unit->Deserialise(data);
		m_oWaypoints.InsertTail(new Waypoint(unit));
		data.EndSubSection("ListItem");
	}
	data.EndSubSection("WaypointList");
	int next = 0;
	data.GetValue("NextWaypointNum", next);
	m_pNextWaypoint = m_oWaypoints.Begin(); // also if it was on the way back
	for (int i = 0; i < next && m_pNextWaypoint != m_oWaypoints.End(); ++i)
		m_pNextWaypoint = m_pNextWaypoint->Next();
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pBalloon);
	data.GetValue("RideComplete", m_bRideComplete);
	data.GetValue("WaitTillNextCrash", m_fTimeUntilCrash);
	const char* analyser = m_oAnalyser.GetClass().GetName();
	data.StartSubSection(analyser);
	m_oAnalyser.Deserialise(data);
	data.EndSubSection(analyser);
	m_bPathComplete = m_oWaypoints.Count() > 0;
	data.EndSubSection("AVisBalloonComponent");
	return true;
}

void AVisBalloonComponent::PostDeserialiseLink()
{
	if (m_eState != BALLOON_NONE && !m_pBalloon)
		SpawnBalloon();
	if (BalloonExists())
	{
		for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
			if (AUnit* visitor = m_oVisitors[i] ? m_oVisitors[i]->GetUnit() : nullptr)
				AttachUnit(visitor);
		const bool isOpen = m_bBalloonDoorOpen;
		m_bBalloonDoorOpen = !isOpen;
		SetBalloonDoorOpen(isOpen);
	}
	m_oStranded.Clear();
}

void AVisBalloonComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	const float value = CalculateTemptationValue();
	const auto attract = [this, &temptation, value](AVisitorTemptation::TYPES type, AQualities::QualityTypes quality)
	{ temptation.SetValueIfHigher(type, (m_oAnalyser.GetCurrentQualities().GetValueCapped(quality) + value) * 0.5f); };
	attract(AVisitorTemptation::TYPE_DINO_VIOLENT, AQualities::QUALITY_VIOLENT);
	attract(AVisitorTemptation::TYPE_DINO_NON_VIOLENT, AQualities::QUALITY_NON_VIOLENT);
	attract(AVisitorTemptation::TYPE_DINO_ENVIRONMENTAL, AQualities::QUALITY_ENVIRONMENTAL);
}

bool AVisBalloonComponent::HasPostCreatedGameState()
{
	return true;
}

void AVisBalloonComponent::RunPostCreatedGameState()
{
	CreatePath(PPropertyValue());
	ShowMessage(TLString(), TEXT_PLACE_WAYPOINTS);
}

void AVisBalloonComponent::DebugCreateAllSlaveUnits()
{
	constexpr float STEP = 5.0f;

	DeleteWaypoints();
	TVector3 position = GetOwner()->GetSteer().GetPosition();
	const auto count = static_cast<int>(AConstants::GetFloatConstant(AConstantTypes::BalloonRideMaxWaypoints));
	for (int i = 0; i < count; ++i)
	{
		AUnitStaff* unit = CreateWaypointUnit();
		const float x = jpog::GetGameRandom().GetFloat2();
		const float z = jpog::GetGameRandom().GetFloat2();
		TVector3 direction(x, 0.0f, z);
		direction.Normalise();
		position.Add(direction * STEP);
		ASimJPTerrain* terrain = AParkManager::GetTerrain();
		terrain->ClampPositionToTerrain(position);
		const float height = std::max(SEA_HEIGHT, terrain->GetHeightField()->GetHeight(position.x, position.z));
		TMath::Clip(position.y, -SKY_HEIGHT, -height);
		unit->GetSteer().SetPosition(position);
		m_oWaypoints.InsertTail(new Waypoint(unit));
	}
}

// The balloon

AUnitStaff* AVisBalloonComponent::GetBalloonUnit() const
{
	return m_pBalloon ? static_cast<AUnitStaff*>(m_pBalloon->GetUnit()) : nullptr;
}

bool AVisBalloonComponent::BalloonExists() const
{
	return m_pBalloon && m_pBalloon->GetUnit() != nullptr;
}

ABalloonSteer& AVisBalloonComponent::GetBalloonSteer()
{
	return static_cast<ABalloonSteer&>(GetBalloonUnit()->GetSteer());
}

Toshi::TManagedPtr<AUnitProxy>& AVisBalloonComponent::GetRideUnit()
{
	return m_pBalloon;
}

TLString AVisBalloonComponent::GetUnitName()
{
	return AUnitManager::GetUnitManager()->GetUnitType("balloon")->GetScreenName();
}

AEnclosureAnalyser* AVisBalloonComponent::GetEnclosureAnalyser()
{
	return &m_oAnalyser;
}

void AVisBalloonComponent::SpawnBalloon()
{
	TVector3 position;
	TVector3 facing;
	GetLandingData(position, facing);
	AUnit* balloon = AUnitManager::GetUnitManager()->CreateUnit("balloon", position, facing);
	m_pBalloon = jpog::GetUnitProxy(*balloon);
	GetBalloonUnit()->SetDepot(GetOwner());
	SetBalloonDoorOpen(true);
	m_oAnalyser.Create(*GetBalloonUnit(), m_scfDefaultViewingRadius, MIN_QUALITY);
	m_oAnalyser.FixQualities(true);
	m_eState = BALLOON_AT_DEPOT;
	m_oAnalyser.SetOwner(balloon);
	m_oAnalyser.FixQualities(true);
}

void AVisBalloonComponent::GetLandingData(TVector3& position, TVector3& facing) const
{
	ALocator* locator = GetOwnerBuilding()->GetAnimatableObject()->GetLocatorSet()->GetLocator(m_scoBalloonLocatorName);
	locator->GetTranslateTest(position);
	locator->GetForwardX(facing);
}

void AVisBalloonComponent::SetRideDoorsOpen(bool isOpen)
{
	if (isOpen == m_bRideDoorsOpen)
		return;
	m_bRideDoorsOpen = isOpen;
	auto& door = static_cast<ADoorAnimation&>(GetOwnerBuilding()->GetBuildingAnimation(m_iRideDoorAnimation));
	if (isOpen)
		door.RequestDoorOpen();
	else
		door.StopRequestingDoorOpen();
}

void AVisBalloonComponent::SetBalloonDoorOpen(bool isOpen)
{
	if (isOpen == m_bBalloonDoorOpen)
		return;
	m_bBalloonDoorOpen = isOpen;
	GetBalloonUnit()->GetAnimatableObject()->PlayAnim(
	    OBJECT_ANIM_VHC, isOpen ? m_scoDoorUpAnimName : m_scoDoorDownAnimName, false, false);
}

bool AVisBalloonComponent::IsBalloonDoorAnimPlaying() const
{
	return GetBalloonUnit()->GetAnimatableObject()->IsAnimExplicitPlaying(
	    OBJECT_ANIM_VHC, m_bBalloonDoorOpen ? m_scoDoorUpAnimName : m_scoDoorDownAnimName, false);
}

void AVisBalloonComponent::ReturnToDepot()
{
	m_eState = BALLOON_RETURNS;
	TVector3 position;
	TVector3 facing;
	GetLandingData(position, facing);
	position.y = GetBalloonSteer().GetFlyingHeight(position);
	GetBalloonSteer().Command_FlyTo(position, 0.0f);
}

bool AVisBalloonComponent::IsCloseRideWeather() const
{
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	return weather == AWeatherManager::WEATHER_HEAVY_RAIN || weather == AWeatherManager::WEATHER_TORNADO;
}

// The ride

void AVisBalloonComponent::Imp_UpdateControl(float time)
{
	AVisRideComponent::Imp_UpdateControl(time);
	const bool isOpen = CanRideBeOpen() && !GetOwnerBuilding()->IsBuildingClosed();
	if (m_bRideDoorsOpen != isOpen)
		SetRideDoorsOpen(isOpen);

	switch (m_eState)
	{
	case BALLOON_NONE:
	case BALLOON_AT_DEPOT:
		break;
	case BALLOON_LANDS:
		if (GetBalloonSteer().HasArrived())
		{
			m_bRideComplete = true;
			SetBalloonDoorOpen(true);
			m_oAnalyser.FixQualities(true);
			m_eState = BALLOON_AT_DEPOT;
		}
		break;
	case BALLOON_RETURNS:
		if (GetBalloonSteer().HasArrived())
		{
			TVector3 position;
			TVector3 facing;
			GetLandingData(position, facing);
			GetBalloonSteer().Command_Land(position);
			m_eState = BALLOON_LANDS;
		}
		else if (IsCloseRideWeather() && UpdateCrashProbability(time))
		{
			StartCrash(true);
		}
		break;
	case BALLOON_FLIES:
		if (GetOwnerBuilding()->IsOverrideFlagSet(AUnitBuilding::OVERRIDE_PLAYER))
		{
			ReturnToDepot(); // the player has closed it
		}
		else if (GetBalloonSteer().HasArrived())
		{
			if (m_pNextWaypoint == m_oWaypoints.End())
			{
				ReturnToDepot();
				break;
			}
			GetBalloonSteer().Command_FlyTo(m_pNextWaypoint->m_pObject->GetSteer().GetPosition(), 1.0f);
			m_pNextWaypoint = m_pNextWaypoint->Next();
		}
		else if (IsCloseRideWeather() && UpdateCrashProbability(time))
		{
			StartCrash(true);
		}
		break;
	case BALLOON_CRASHES:
	{
		AUnitStaff* balloon = GetBalloonUnit();
		if (balloon == nullptr || !balloon->CmdCrashBalloon())
			FinishCrash();
		break;
	}
	}
}

void AVisBalloonComponent::FinishCrash()
{
	AUnit* visitor = nullptr; // the last one, who is where the balloon was
	for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
	{
		visitor = m_oVisitors[i] ? m_oVisitors[i]->GetUnit() : nullptr;
		if (visitor != nullptr)
			DetachUnit(visitor);
	}
	EjectVisitorsFromUnit(visitor, EJECT_DISTANCE, true);
	while (m_oStranded.GetNumElements() != 0) // nobody waits for another balloon
		m_oStranded.Pop();
	m_oAnalyser.SetOwner(GetOwner());
	m_oAnalyser.FixQualities(true);
	m_pBalloon = nullptr;
	m_eState = BALLOON_NONE;
}

bool AVisBalloonComponent::CommenceRide()
{
	if (m_oWaypoints.Count() <= 0 || !BalloonExists())
		return false;
	GetBalloonUnit()->SetVisible(true);
	m_pNextWaypoint = m_oWaypoints.Begin();
	TVector3 position = GetBalloonSteer().GetPosition();
	position.y = GetBalloonSteer().GetFlyingHeight(position);
	GetBalloonSteer().Command_Takeoff(position);
	m_bRideComplete = false;
	m_eState = BALLOON_FLIES;
	m_oAnalyser.FixQualities(false);
	return true;
}

bool AVisBalloonComponent::IsRideComplete()
{
	return m_bRideComplete && m_eState == BALLOON_AT_DEPOT;
}

bool AVisBalloonComponent::PreRideComplete()
{
	return !IsBalloonDoorAnimPlaying();
}

bool AVisBalloonComponent::PostRideComplete()
{
	return !IsBalloonDoorAnimPlaying();
}

bool AVisBalloonComponent::AttachVisitorsToRide()
{
	for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
		if (AUnit* visitor = m_oVisitors[i] ? m_oVisitors[i]->GetUnit() : nullptr)
			AttachUnit(visitor);
	SetBalloonDoorOpen(false);
	return true;
}

void AVisBalloonComponent::AttachRescuedVisitorToRide(AVisibleUnit*)
{
}

bool AVisBalloonComponent::DetachVisitorsFromRide()
{
	for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
		if (AUnit* visitor = m_oVisitors[i] ? m_oVisitors[i]->GetUnit() : nullptr)
			DetachUnit(visitor);
	return true;
}

bool AVisBalloonComponent::AttachUnit(AUnit* unit)
{
	auto& visitor = static_cast<AVisitorInterface&>(*unit);
	AAnimatableObject* balloon = GetBalloonUnit()->GetAnimatableObject();
	ALocator* locator = balloon->GetLocatorSet()->GetLocator(m_scoBalloonVisitorLocatorName);
	visitor.GetAnimatableObject()->AttachToUnit(balloon, locator, nullptr);
	visitor.GetSteer().SetSpeed(0.0f);
	visitor.SetMovement(false);
	visitor.SetSelectable(false);
	visitor.SetVisitorFlag(AVisitorInterface::VISITOR_NO_ICONS, true);
	return true;
}

bool AVisBalloonComponent::DetachUnit(AUnit* unit)
{
	auto& visitor = static_cast<AVisitorInterface&>(*unit);
	visitor.GetAnimatableObject()->DetachFromUnit(nullptr);
	visitor.SetMovement(true);
	visitor.SetSelectable(true);
	visitor.SetVisitorFlag(AVisitorInterface::VISITOR_NO_ICONS, false);
	return true;
}

bool AVisBalloonComponent::UpdateVisitorsOnRide(float time)
{
	if (m_eState == BALLOON_NONE)
		return true;
	m_oAnalyser.OnUpdate(time);
	for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
	{
		AUnit* visitor = m_oVisitors[i] ? m_oVisitors[i]->GetUnit() : nullptr;
		if (visitor == nullptr)
			continue;
		visitor->GetSteer().SetPosition(GetBalloonSteer().GetPosition());
		m_oAnalyser.UpdateVisitorExperience(static_cast<AVisitorInterface&>(*visitor), time);
	}
	return true;
}

void AVisBalloonComponent::PurchaseNewUnit()
{
	SpawnBalloon();
	ResetRide();
	AParkManager::GetPlayerInfo()->HaveCost(GetPrice(), APlayerInfo::MONEY_UPKEEP);
}

bool AVisBalloonComponent::CanRideBeOpen()
{
	return m_bPathComplete && m_eState != BALLOON_CRASHES && m_eState != BALLOON_NONE && m_oWaypoints.Count() > 0 &&
	       !IsCloseRideWeather() && !AParkManager::GetParkManager()->IsEmergencyMode() && BalloonExists();
}

void AVisBalloonComponent::UpdateBuildingStatus()
{
	AVisRideComponent::UpdateBuildingStatus();
	if (!BalloonExists())
		m_eStatus = STATUS_NO_UNIT;
	else if (m_eStatus != STATUS_NONE && m_eStatus != STATUS_QUEUE_FULL)
		return;
	else if (!m_bPathComplete || m_oWaypoints.Count() <= 0)
		m_eStatus = STATUS_NO_PATH;
	else if (IsCloseRideWeather())
		m_eStatus = STATUS_WEATHER;
	else if (AParkManager::GetParkManager()->IsEmergencyMode())
		m_eStatus = STATUS_CLOSED;
	else if (m_eState == BALLOON_AT_DEPOT)
		m_eStatus = STATUS_READY;
	else if (m_eState == BALLOON_NONE || m_eState == BALLOON_CRASHES)
		m_eStatus = STATUS_NO_UNIT;
	else
		m_eStatus = STATUS_ON_RIDE;
}

void AVisBalloonComponent::CanJumpToUnit(bool& canDecrease, bool&)
{
	canDecrease = static_cast<bool>(m_pBalloon);
}

void AVisBalloonComponent::JumpToUnit(const PPropertyValue&)
{
	ASoundManager::GetInstance()->PlaySound(SOUND_JUMP);
	JumpTo(GetBalloonUnit());
}

// Crashes

void AVisBalloonComponent::CalcNextCrashTime()
{
	m_fTimeUntilCrash = jpog::GetGameRandom().GetFloat2() * CRASH_TIME_RANGE + MIN_CRASH_TIME;
}

bool AVisBalloonComponent::UpdateCrashProbability(float time)
{
	m_fTimeUntilCrash = -time + m_fTimeUntilCrash;
	return m_fTimeUntilCrash < 0.0f;
}

void AVisBalloonComponent::SetTimeUntilCrash(float time)
{
	m_fTimeUntilCrash = time;
}

bool AVisBalloonComponent::CanCrashBalloon()
{
	if (!m_pBalloon || (m_eState != BALLOON_FLIES && m_eState != BALLOON_RETURNS) || !IsCloseRideWeather())
		return false;
	const TVector3 position = GetBalloonSteer().GetPosition();
	const auto x = static_cast<unsigned int>(static_cast<int>(position.x));
	const auto z = static_cast<unsigned int>(static_cast<int>(position.z));
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	return !terrain.IsBuilding(x, z) && !terrain.IsRoad(x, z) && !terrain.IsWater(x, z);
}

bool AVisBalloonComponent::StartCrash(bool withLightning)
{
	if (!CanCrashBalloon())
		return false;
	if (withLightning)
	{
		const TVector3 position = GetBalloonSteer().GetPosition();
		AParkManager::GetWeatherManager()->CreateLightningAtPos(position.x, position.z);
		AParkManager::GetWeatherManager()->CreateThunderFlash();
	}
	Imp_StartCrash();
	return true;
}

void AVisBalloonComponent::Imp_StartCrash()
{
	CalcNextCrashTime();
	AParkManager::GetParkEventSystem()->AddUnitEvent(EVENT_CRASH, m_pBalloon);
	m_eState = BALLOON_CRASHES;
	GetBalloonUnit()->SetSelectable(false);
	GetBalloonUnit()->CmdCrashBalloon();
}

// The waypoints

void AVisBalloonComponent::SetPathComplete()
{
	m_bPathComplete = true;
}

AUnitStaff* AVisBalloonComponent::CreateWaypointUnit() const
{
	auto* unit = static_cast<AUnitStaff*>(AUnitManager::GetUnitManager()->CreateUnit(
	    m_scoWaypointUnitName.GetString(0), TVector3::VEC_ZERO, TVector3::VEC_POSX));
	unit->SetDepot(GetOwnerBuilding());
	return unit;
}

void AVisBalloonComponent::DeleteWaypoints()
{
	while (!m_oWaypoints.IsEmpty())
	{
		Waypoint* waypoint = m_oWaypoints.Begin();
		AUnitManager::GetUnitManager()->DestroyUnit(waypoint->m_pObject);
		m_oWaypoints.Remove(waypoint);
		delete waypoint;
	}
}

// The dialog

void AVisBalloonComponent::CanCreatePath(bool& canDecrease, bool&)
{
	canDecrease = m_eState == BALLOON_NONE || m_eState == BALLOON_AT_DEPOT;
}

void AVisBalloonComponent::CreatePath(const PPropertyValue&)
{
	constexpr float DISTANCE = 8.0f; // of the camera's focal point, behind the building

	ASteer& steer = GetOwnerBuilding()->GetSteer();
	const TVector3 focus = steer.GetPosition() - steer.GetFacingDir() * DISTANCE;
	ACameraManager::GetCameraManager()->GetActiveCamera()->SetFocalPoint(focus, true);
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	m_bPathComplete = false;
	jpog::GetRootStateController().TransferControl(new ABalloonWaypointState(*GetOwner(), m_oWaypoints));
}

void AVisBalloonComponent::CanPurchaseBalloon(bool& canDecrease, bool&)
{
	canDecrease = m_eState == BALLOON_NONE;
}

void AVisBalloonComponent::PurchaseBalloon(const PPropertyValue&)
{
	if (m_eState != BALLOON_NONE)
	{
		ShowError(TEXT_NOT_POSSIBLE, TEXT_HAS_BALLOON);
		return;
	}
	if (GetPrice() > AParkManager::GetPlayerInfo()->GetPlayerMoney())
	{
		ShowError(TEXT_NO_MONEY, TEXT_CANNOT_PAY);
		return;
	}
	ConfirmUnitPurchase(ALocale::FormatTags(TEXT_BUY_FOR, PPropertyValue(ALocale::FormatMoney(GetPrice()))));
}

void AVisBalloonComponent::GetExperienceScore(PPropertyValue& value)
{
	value = TMath::RoundToInt(m_oAnalyser.GetExperienceScore() * 100.0f);
}

void AVisBalloonComponent::GetEnvironmentExperience(PPropertyValue& value)
{
	value = m_oAnalyser.GetCurrentQualities().GetValueCapped(AQualities::QUALITY_ENVIRONMENTAL);
}

void AVisBalloonComponent::GetViolentExperience(PPropertyValue& value)
{
	value = m_oAnalyser.GetCurrentQualities().GetValueCapped(AQualities::QUALITY_VIOLENT);
}

void AVisBalloonComponent::GetNonviolentExperience(PPropertyValue& value)
{
	value = m_oAnalyser.GetCurrentQualities().GetValueCapped(AQualities::QUALITY_NON_VIOLENT);
}

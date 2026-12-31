#include "game/AVisSafariComponent.h"

#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ADoorAnimation.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/ASafariLayingState.h"
#include "game/ASafariNetwork.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASafariPath.h"
#include "game/ASafariSteer.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ATreeManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitVehicle.h"
#include "game/AUpgradeAccessor.h"
#include "game/AVisitorTemptation.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr int SOUND_ERROR = 0xB;
constexpr int SOUND_JUMP = 0x2AD;

constexpr int TEXT_BUILD_WAY = 0x1472;
constexpr int TEXT_NO_MONEY = 0x1082; // the heading of the next
constexpr int TEXT_CANNOT_PAY = 0x1083;
constexpr int TEXT_NOT_POSSIBLE = 0x1009; // the heading of the next
constexpr int TEXT_HAS_CAR = 0x1085;
constexpr int TEXT_BUY_FOR = 0x244A;

constexpr float MIN_QUALITY = 0.3f;
constexpr float DOOR_TIME = 2.0f; // seconds in the states
constexpr float UNLOAD_TIME = 5.0f;
constexpr float DESTROYED_TIME = 3.0f;
constexpr float EJECT_DISTANCE = 3.0f;
constexpr float STRANDED_DISTANCE_SQUARED = 400.0f;
constexpr float REST_DISTANCE = 4.0f; // from the middle of the building
constexpr float WAY_DISTANCE = 16.0f; // from the rest point

int GetPrice()
{
	return AConstants::GetIntConstant(AConstantTypes::ReplaceExplorerCost);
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

void RemoveTrees(const TVector3& position)
{
	AParkManager::GetTreeManager()->RemoveTrees(static_cast<unsigned int>(static_cast<int>(position.x)),
	                                            static_cast<unsigned int>(static_cast<int>(position.z)));
}

} // namespace

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AVisSafariComponent, AVisRideComponent, 0x10001)
JPOG_DEFINE_CREATE_FUNCTIONS(AVisSafariComponent)

AAccessorTable AVisSafariComponent::sm_oAccessorTable;
const float AVisSafariComponent::DEFAULT_VIEWING_RADIUS = 100.0f;
const float AVisSafariComponent::sm_fGarageDoorOpenTime = 2.0f;

void AVisSafariComponent::InitialiseStatic()
{
	using This = AVisSafariComponent;
	sm_oAccessorTable.Initialise(AVisRideComponent::StaticGetAccessorTable());
	const auto add = [](const char* name, void (This::*get)(PPropertyValue&),
	                    void (This::*canModify)(bool&, bool&) = nullptr,
	                    void(This::* modify)(const PPropertyValue&) = nullptr)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	add("CreatePath", nullptr, &This::CanCreatePath, &This::CreatePath);
	add("ViewPhotos", nullptr, &This::CanViewPhotos, &This::ViewPhotos);
	add("DeletePath", nullptr, &This::CanDeletePath, &This::DeletePath);
	add("UserControlled", &This::GetUserControlledState, &This::CanChangeUserControlledState,
	    &This::ModifyUserControlledState);
	add("ViolentExperience", &This::GetViolentExperience);
	add("NonviolentExperience", &This::GetNonviolentExperience);
	add("EnvironmentExperience", &This::GetEnvironmentExperience);
	add("ExperienceScore", &This::GetExperienceScore);
	add("PurchaseJeep", nullptr, &This::CanPurchaseJeep, &This::PurchaseJeep);
	sm_oAccessorTable.AddAccessor(
	    new AUpgradeAccessor("ParkEntranceUmbrellas", static_cast<AAccessor::SetMethod>(&This::SetUpgradeUmbrellas)));
}

void AVisSafariComponent::DeinitialiseStatic()
{
}

AVisSafariComponent::AVisSafariComponent() = default;

AVisSafariComponent::~AVisSafariComponent()
{
	if (m_oVisitors.GetNumElements() > 0)
		AVisSafariComponent::DetachVisitorsFromRide();
	if (m_bOwnsJeep)
	{
		if (AUnitVehicle* jeep = GetJeep()) // the original doesn't expect that it is gone
		{
			GetJeepSteer().StopSteer();
			jeep->UnitExitPark();
		}
	}
	ASafariNetworkManager* networks = AParkManager::GetSafariNetworkManager();
	networks->RemoveSafariComponentReference(this);
	if (m_pNetwork != nullptr)
		networks->RemoveNetwork(m_pNetwork);
	if (m_pUnused != nullptr)
		m_pUnused->Delete();
}

AAccessorTable* AVisSafariComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AVisSafariComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AVisSafariComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AVisRideComponent::Initialise(owner, properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iDoorAnimation, "FrontDoorAnim", properties);
	ASafariNetworkManager* networks = AParkManager::GetSafariNetworkManager();
	if (m_pNetwork == nullptr)
		m_pNetwork = networks->CreateNetwork();
	networks->AddSafariComponentReference(this);
}

void AVisSafariComponent::OnPostCreate()
{
	if (!m_bOwnsJeep)
		InitialiaseJeep();
	TVector3 position = m_vConnection.GetVector3XZ();
	RemoveTrees(position);
	TVector3 direction = GetFacing();
	direction.RotateY(-TMath::PI / 2.0f);
	position.Add(direction * static_cast<float>(ASimJPTerrain::s_uiTerrainUIBlockSize));
	RemoveTrees(position);
}

bool AVisSafariComponent::Serialise(ASaveData& data)
{
	AVisRideComponent::Serialise(data);
	data.PutValue("State", static_cast<int>(m_eState));
	data.PutValue("Owns_Jeep", m_bOwnsJeep);
	data.PutValue("Ride_Complete", m_bRideComplete);
	data.PutValue("Loading_Visitors", m_bLoadingVisitors);
	data.PutValue("Front_Door", m_bDoorOpen);
	data.PutValue("Visitor_UnloadTime", m_fStateTime);
	data.PutValue("Front_Door_Anim", m_iDoorAnimation);
	data.PutValue("m_vPathConnectionPoint", m_vConnection);
	data.PutValue("m_vRestPoint", m_vRestPoint);
	if (m_bOwnsJeep)
		AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pJeep);
	data.StartSubSection("m_oAnalyser");
	m_oAnalyser.Serialise(data);
	data.EndSubSection("m_oAnalyser");
	data.StartSubSection("m_poRoadNetwork");
	m_pNetwork->Serialise(data);
	data.EndSubSection("m_poRoadNetwork");
	return true;
}

bool AVisSafariComponent::Deserialise(ASaveData& data)
{
	AVisRideComponent::Deserialise(data);
	int state = m_eState;
	data.GetValue("State", state);
	m_eState = static_cast<SafariState>(state);
	data.GetValue("Owns_Jeep", m_bOwnsJeep);
	data.GetValue("Ride_Complete", m_bRideComplete);
	data.GetValue("Loading_Visitors", m_bLoadingVisitors);
	data.GetValue("Front_Door", m_bDoorOpen);
	data.GetValue("Visitor_UnloadTime", m_fStateTime);
	data.GetValue("Front_Door_Anim", m_iDoorAnimation);
	data.GetValue("m_vPathConnectionPoint", m_vConnection);
	data.GetValue("m_vRestPoint", m_vRestPoint);
	if (m_bOwnsJeep)
		AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pJeep);
	data.StartSubSection("m_oAnalyser");
	m_oAnalyser.Deserialise(data);
	data.EndSubSection("m_oAnalyser");
	if (m_pNetwork == nullptr)
		m_pNetwork = AParkManager::GetSafariNetworkManager()->CreateNetwork();
	data.StartSubSection("m_poRoadNetwork");
	m_pNetwork->Deserialise(data);
	data.EndSubSection("m_poRoadNetwork");
	SetGarageDoorState(m_bDoorOpen);
	return true;
}

void AVisSafariComponent::PostDeserialiseLink()
{
	AVisRideComponent::PostDeserialiseLink();
	if (m_bOwnsJeep)
	{
		GetJeep()->SetOwnerComponent(this);
		GetJeepSteer().AssignSafariNetwork(m_pNetwork);
		GetJeepSteer().SetRestPoint(m_vRestPoint);
		GetJeep()->SetSelectable(m_eState == SAFARI_DRIVES);
	}
	SetGarageDoorState(m_bDoorOpen);
}

bool AVisSafariComponent::IsPathAllowed(const AUnit& unit, int path)
{
	if (!unit.IsVisitor())
		return false;
	switch (path)
	{
	case PATH_QUEUE:
		return true;
	case PATH_ENTER:
		return !CanRideBeOpen() || !m_bEntryLocked; // when it is closed they walk through
	case PATH_LEAVE:
		if (CanRideBeOpen())
			return !m_bExitLocked;
		if (FindUserInList(unit) == -1)
			return true;
		return m_eRideState != RIDE_STARTING && m_eRideState != RIDE_RUNNING && m_eRideState != RIDE_ENDING;
	default:
		return false;
	}
}

void AVisSafariComponent::UnitEnteredPath(AUnit& unit, int path)
{
	if (path != PATH_ENTER)
	{
		AVisRideComponent::UnitEnteredPath(unit, path);
		return;
	}
	static_cast<AVisitorInterface&>(unit).SetVisitorFlag(AVisitorInterface::VISITOR_NO_DRIVES, true);
	m_fTimeSinceArrival = 0.0f;
	if (CanRideBeOpen())
		AddVisitor(unit);
}

float AVisSafariComponent::GetDinoQuality(AQualities::QualityTypes type) const
{
	return m_oAnalyser.GetCurrentQualities().GetValueCapped(type);
}

void AVisSafariComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	const float value = CalculateTemptationValue();
	const auto attract = [this, &temptation, value](AVisitorTemptation::TYPES type, AQualities::QualityTypes quality)
	{ temptation.SetValueIfHigher(type, (GetDinoQuality(quality) + value) * 0.5f); };
	attract(AVisitorTemptation::TYPE_DINO_VIOLENT, AQualities::QUALITY_VIOLENT);
	attract(AVisitorTemptation::TYPE_DINO_NON_VIOLENT, AQualities::QUALITY_NON_VIOLENT);
	attract(AVisitorTemptation::TYPE_DINO_ENVIRONMENTAL, AQualities::QUALITY_ENVIRONMENTAL);
}

bool AVisSafariComponent::HasPostCreatedGameState()
{
	return true;
}

void AVisSafariComponent::RunPostCreatedGameState()
{
	CreatePath(PPropertyValue());
	ShowMessage(TLString(), TEXT_BUILD_WAY);
}

void AVisSafariComponent::Imp_UpdateControl(float time)
{
	AVisRideComponent::Imp_UpdateControl(time);
	CheckJeepState(time);
}

AVisitorInterface::VisitorDrive AVisSafariComponent::GetPrimaryVisitorDrive() const
{
	return AVisitorInterface::DRIVE_DINO_EXPERIENCE;
}

float AVisSafariComponent::GetServiceQuality() const
{
	float total = 0.0f;
	for (int i = 0; i < AQualities::QUALITY_COUNT; ++i)
		total = total + GetDinoQuality(static_cast<AQualities::QualityTypes>(i));
	return total / 3.0f;
}

const AHQualities* AVisSafariComponent::GetDinoHabitatQualities() const
{
	return &m_oAnalyser.GetCurrentQualities();
}

AEnclosureAnalyser* AVisSafariComponent::GetEnclosureAnalyser()
{
	return &m_oAnalyser;
}

Toshi::TManagedPtr<AUnitProxy>& AVisSafariComponent::GetRideUnit()
{
	return m_pJeep;
}

TLString AVisSafariComponent::GetUnitName()
{
	return GetJeep()->GetTypeInfo()->GetScreenName();
}

Toshi::TManagedPtr<AUnitProxy> AVisSafariComponent::GetSafariJeep()
{
	return m_pJeep;
}

AUnitVehicle* AVisSafariComponent::GetJeep()
{
	return m_pJeep ? static_cast<AUnitVehicle*>(m_pJeep->GetUnit()) : nullptr;
}

ASafariSteer& AVisSafariComponent::GetJeepSteer()
{
	return static_cast<ASafariSteer&>(GetJeep()->GetSteer());
}

AVisSafariComponent::SafariState AVisSafariComponent::GetState() const
{
	return m_eState;
}

TVector2 AVisSafariComponent::GetSafariStart()
{
	return m_vConnection;
}

TVector2 AVisSafariComponent::GetSafariEnd()
{
	return m_vConnection;
}

// The ride

bool AVisSafariComponent::CommenceRide()
{
	if (!m_bOwnsJeep)
		return false;
	if (m_eState != SAFARI_AT_DEPOT)
	{
		if (m_bStartsWithoutVisitors)
			GetJeepSteer().SetFlag(ASafariSteer::FLAG_WANTS_USER_CONTROL);
		return false;
	}
	m_eState = SAFARI_DOOR_OPENS;
	SetGarageDoorState(true);
	m_fStateTime = 0.0f;
	GetJeepSteer().WantsUserControl(m_bUserControlled);
	return true;
}

bool AVisSafariComponent::IsRideComplete()
{
	return m_eState == SAFARI_ENDS;
}

bool AVisSafariComponent::AttachVisitorsToRide()
{
	AUnitVehicle& jeep = *GetJeep();
	for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
	{
		auto* visitor = m_oVisitors[i] ? static_cast<AVisitorInterface*>(m_oVisitors[i]->GetUnit()) : nullptr;
		if (visitor == nullptr)
			continue;
		visitor->SetVisitorFlag(AVisitorInterface::VISITOR_NO_ICONS, true);
		AAnimatableObject* object = visitor->GetAnimatableObject();
		if (object->IsAttached())
			object->DetachFromUnit(nullptr);
		object->AttachToUnit(jeep.GetAnimatableObject(), jeep.GetVisitorAttachPoint(), nullptr);
		visitor->SetVisible(false);
	}
	return true;
}

void AVisSafariComponent::AttachRescuedVisitorToRide(AVisibleUnit* unit)
{
	AAnimatableObject* object = unit->GetAnimatableObject();
	object->AttachToUnit(GetJeep()->GetAnimatableObject(), GetJeep()->GetVisitorAttachPoint(), nullptr);
	object->SetVisible(false);
}

bool AVisSafariComponent::DetachVisitorsFromRide()
{
	for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
	{
		auto* visitor = m_oVisitors[i] ? static_cast<AVisitorInterface*>(m_oVisitors[i]->GetUnit()) : nullptr;
		if (visitor == nullptr)
			continue;
		visitor->SetVisitorFlag(AVisitorInterface::VISITOR_NO_ICONS, false);
		visitor->GetAnimatableObject()->DetachFromUnit(nullptr);
		visitor->SetVisible(true);
	}
	return true;
}

bool AVisSafariComponent::UpdateVisitorsOnRide(float time)
{
	m_oAnalyser.OnUpdate(time);
	for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
	{
		if (AUnit* visitor = m_oVisitors[i] ? m_oVisitors[i]->GetUnit() : nullptr)
			m_oAnalyser.UpdateVisitorExperience(static_cast<AVisitorInterface&>(*visitor), time);
	}
	return true;
}

void AVisSafariComponent::PurchaseNewUnit()
{
	InitialiaseJeep();
	GetJeep()->ResetJeep();
	m_eState = SAFARI_IS_BACK;
	m_iIsBurnt = 0;
	ResetRide();
	AParkManager::GetPlayerInfo()->HaveCost(GetPrice(), APlayerInfo::MONEY_UPKEEP);
}

bool AVisSafariComponent::IsWayComplete()
{
	return m_pNetwork->IsNetworkComplete(m_vConnection, m_vConnection);
}

bool AVisSafariComponent::CanRideBeOpen()
{
	return m_bOwnsJeep && IsWayComplete() && !IsPreventedByWeather() && m_eState != SAFARI_DESTROYED &&
	       !AParkManager::GetParkManager()->IsEmergencyMode();
}

bool AVisSafariComponent::IsPreventedByWeather()
{
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	return weather == AWeatherManager::WEATHER_TORNADO ||
	       (weather == AWeatherManager::WEATHER_HEAVY_RAIN && !m_bHasUmbrellas);
}

void AVisSafariComponent::UpdateBuildingStatus()
{
	AVisRideComponent::UpdateBuildingStatus();
	if (m_eStatus != STATUS_NONE)
		return;
	if (!m_bOwnsJeep)
		m_eStatus = STATUS_NO_UNIT;
	else if (!IsWayComplete())
		m_eStatus = STATUS_NO_PATH;
	else if (IsPreventedByWeather())
		m_eStatus = STATUS_WEATHER;
	else if (AParkManager::GetParkManager()->IsEmergencyMode())
		m_eStatus = STATUS_CLOSED;
	else if (m_eState == SAFARI_AT_DEPOT)
		m_eStatus = STATUS_READY;
	else
		m_eStatus = m_eState == SAFARI_DESTROYED ? STATUS_NO_UNIT : STATUS_ON_RIDE;
}

void AVisSafariComponent::CanJumpToUnit(bool& canDecrease, bool&)
{
	canDecrease = m_bOwnsJeep && m_eState != SAFARI_AT_DEPOT;
}

void AVisSafariComponent::JumpToUnit(const PPropertyValue&)
{
	ASoundManager::GetInstance()->PlaySound(SOUND_JUMP);
	JumpTo(GetJeep());
}

void AVisSafariComponent::SetGarageDoorState(bool isOpen)
{
	if (m_iDoorAnimation == -1)
		return;
	auto& door = static_cast<ADoorAnimation&>(GetOwnerBuilding()->GetBuildingAnimation(m_iDoorAnimation));
	m_bDoorOpen = isOpen;
	if (isOpen)
		door.ForceDoorOpen();
	else
		door.ForceDoorClosed();
}

const bool& AVisSafariComponent::IsGarageDoorOpen()
{
	return m_bDoorOpen;
}

TVector3 AVisSafariComponent::GetFacing() const
{
	return GetOwnerBuilding()->GetSteer().GetFacingDir();
}

void AVisSafariComponent::SetInitialJeepOrientation()
{
	TVector3 facing = GetFacing();
	facing.RotateY(TMath::PI / 2.0f);
	AUnitVehicle* jeep = GetJeep();
	jeep->SetPosition(m_vRestPoint);
	jeep->SetFacing(facing);
}

void AVisSafariComponent::InitialiaseJeep()
{
	if (!m_bOwnsJeep)
	{
		SpawnJeep();
		m_bOwnsJeep = true;
		m_oAnalyser.Create(*GetJeep(), DEFAULT_VIEWING_RADIUS, MIN_QUALITY);
		m_oAnalyser.FixQualities(true);
	}
	SetInitialJeepOrientation();
}

void AVisSafariComponent::SpawnJeep()
{
	TVector3 direction = GetFacing(); // from the way into the garage
	direction.RotateY(-TMath::PI / 2.0f);
	TVector3 position = GetOwnerBuilding()->GetSteer().GetPosition();
	position.Subtract(direction * REST_DISTANCE);
	position.y = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(position.x, position.z);
	AUnit* jeep = AUnitManager::GetUnitManager()->CreateUnit("jeep", position, TVector3::VEC_POSY);
	m_pJeep = jpog::GetUnitProxy(*jeep);
	GetJeep()->SetDepot(GetOwnerBuilding());
	GetJeep()->SetOwnerComponent(this);
	GetJeepSteer().AssignSafariNetwork(m_pNetwork);
	GetJeepSteer().SetRestPoint(position);
	m_vRestPoint = position;
	m_vConnection.SetXZFromVector3(position - direction * WAY_DISTANCE);
}

void AVisSafariComponent::CheckJeepState(float time)
{
	switch (m_eState)
	{
	case SAFARI_AT_DEPOT:
		break;
	case SAFARI_DOOR_OPENS:
		m_fStateTime += time;
		if (m_fStateTime > sm_fGarageDoorOpenTime)
		{
			m_fStateTime = 0.0f;
			m_eState = SAFARI_STARTS;
		}
		break;
	case SAFARI_STARTS:
		GetJeepSteer().AssignSafariNetwork(m_pNetwork);
		GetJeep()->ResetJeep();
		GetJeep()->RepairJeep();
		GetJeep()->SoundState_StartEngine();
		SetInitialJeepOrientation();
		m_bLoadingVisitors = false;
		GetJeepSteer().PrepareRide();
		GetJeepSteer().StartSteer();
		m_eState = SAFARI_DRIVES;
		GetJeep()->SetSelectable(true);
		m_fDriveTime = 0.0f;
		break;
	case SAFARI_DRIVES:
		m_fDriveTime += time;
		if (GetJeep()->IsUnitDead() || !GetJeepSteer().HasFuelLeft())
		{
			m_fStateTime = 0.0f;
			m_fDestroyedTime = 0.0f;
			if (jpog::IsMissionSafari(-1))
				DeleteAllContainedVisitors();
			else
				EjectVisitorsFromUnit(GetJeep(), EJECT_DISTANCE, true);
			ResetRide(); // also forgets that they are stranded, as in the original
			m_eState = SAFARI_DESTROYED;
		}
		else if (GetJeepSteer().IsRideComplete())
		{
			m_eState = SAFARI_IS_BACK;
			GetJeep()->SetSelectable(false);
			GetJeepSteer().StopSteer();
			m_bRideComplete = true;
			m_fStateTime = 0.0f;
		}
		break;
	case SAFARI_IS_BACK:
		if (m_fStateTime > UNLOAD_TIME)
		{
			m_eState = SAFARI_ENDS;
			m_fStateTime = 0.0f;
			GetJeepSteer().ResetFuel();
			SetGarageDoorState(false);
			GetJeep()->SoundState_StopEngine();
		}
		m_fStateTime += time;
		break;
	case SAFARI_ENDS:
		if (m_fStateTime > DOOR_TIME)
		{
			m_eState = SAFARI_AT_DEPOT;
			m_bLoadingVisitors = true;
			m_bRideComplete = false;
			GetJeep()->SetSelectable(false);
		}
		m_fStateTime += time;
		break;
	case SAFARI_DESTROYED:
		if (m_oStranded.GetNumElements() <= 0 && m_iIsBurnt == 0 && GetJeep()->FinishedBurning())
			m_iIsBurnt = 1;
		if ((m_iIsBurnt == 0 && m_fDestroyedTime < DESTROYED_TIME) || m_oStranded.GetNumElements() == 0)
			m_fDestroyedTime += time;
		else
			ForgetFarStrandedVisitors();
		break;
	}
}

void AVisSafariComponent::ForgetFarStrandedVisitors()
{
	const TVector3 center = GetJeepSteer().GetPosition();
	for (int i = 0; i < m_oStranded.GetNumElements();)
	{
		AUnit* visitor = m_oStranded[i] ? m_oStranded[i]->GetUnit() : nullptr;
		if (visitor != nullptr &&
		    TVector3::DistanceSq(center, visitor->GetSteer().GetPosition()) <= STRANDED_DISTANCE_SQUARED)
			++i;
		else
			RemoveStrandedVisitor(i);
	}
}

void AVisSafariComponent::SpawnDeadJeepInFrontOfDepot(float angle)
{
	AUnitVehicle* jeep = GetJeep();
	if (jeep == nullptr || !jeep->IsUnitDead() || !jeep->HasBeenRemoved())
		return;
	jeep->ResetJeep();
	jeep->SetFullHealth();
	TVector3 position = m_vConnection.GetVector3XZ();
	AParkManager::GetTerrain()->SafeGetHeight(position);
	jeep->GetSteer().SetPosition(position);
	TVector3 facing = GetFacing();
	facing.RotateY(TMath::HALF_PI + angle);
	jeep->SetPosition(position);
	jeep->SetFacing(facing);
	jeep->SetSelectable(true);
	m_eState = SAFARI_DRIVES;
}

void AVisSafariComponent::SwitchOffUserControlledState()
{
	m_bUserControlled = false;
}

bool AVisSafariComponent::NetworkComplete()
{
	return false;
}

void AVisSafariComponent::InitialiseRoadNetwork()
{
}

void AVisSafariComponent::GarageHelp_EnableEntryArrow(bool)
{
}

// The dialog

void AVisSafariComponent::CanCreatePath(bool& canDecrease, bool&)
{
	canDecrease = m_eState == SAFARI_AT_DEPOT || !m_bOwnsJeep;
}

void AVisSafariComponent::CreatePath(const PPropertyValue&)
{
	TVector2 start = m_vConnection;
	TVector2 end = m_vConnection;
	const TVector3 center = m_vConnection.GetVector3XZ();
	ACameraManager::GetCameraManager()->GetActiveCamera()->SetFocalPoint(TVector3(center.x, 0.0f, center.z), true);
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	m_pNetwork->ResetNetwork();
	const TVector3 facing = GetFacing();
	TVector2 heading(facing.x, facing.z);
	heading.Rotate(TMath::PI / 2.0f);
	unsigned int direction = ASafariPath::DetermineDirectionFromFacing(heading);
	jpog::GetRootStateController().TransferControl(new ASafariLayingState(m_pNetwork, start, end, direction));
}

void AVisSafariComponent::CanDeletePath(bool& canDecrease, bool&)
{
	canDecrease = m_eState == SAFARI_AT_DEPOT || !m_bOwnsJeep;
}

void AVisSafariComponent::DeletePath(const PPropertyValue&)
{
	m_pNetwork->ResetNetwork();
}

void AVisSafariComponent::CanPurchaseJeep(bool& canDecrease, bool& canIncrease)
{
	canIncrease = m_eState == SAFARI_DESTROYED && !jpog::IsMissionSafari(-1);
	canDecrease = canIncrease;
}

void AVisSafariComponent::PurchaseJeep(const PPropertyValue&)
{
	AUnitVehicle* jeep = GetJeep();
	if ((!jeep->IsJeepInactive() && m_eState != SAFARI_DESTROYED) || !jeep->HasBeenRemoved())
	{
		ShowError(TEXT_NOT_POSSIBLE, TEXT_HAS_CAR);
		return;
	}
	if (GetPrice() > AParkManager::GetPlayerInfo()->GetPlayerMoney())
	{
		ShowError(TEXT_NO_MONEY, TEXT_CANNOT_PAY);
		return;
	}
	ConfirmUnitPurchase(ALocale::FormatTags(TEXT_BUY_FOR, PPropertyValue(ALocale::FormatMoney(GetPrice()))));
}

void AVisSafariComponent::CanChangeUserControlledState(bool& canDecrease, bool& canIncrease)
{
	canIncrease = true;
	canDecrease = true;
}

void AVisSafariComponent::GetUserControlledState(PPropertyValue& value)
{
	value = m_bUserControlled;
}

void AVisSafariComponent::ModifyUserControlledState(const PPropertyValue&)
{
	m_bUserControlled = !m_bUserControlled;
	if (m_bUserControlled)
		AParkManager::GetSafariNetworkManager()->SwitchUserControlledState(this);
}

void AVisSafariComponent::GetExperienceScore(PPropertyValue& value)
{
	value = TMath::RoundToInt(m_oAnalyser.GetExperienceScore() * 100.0f);
}

void AVisSafariComponent::GetEnvironmentExperience(PPropertyValue& value)
{
	value = GetDinoQuality(AQualities::QUALITY_ENVIRONMENTAL);
}

void AVisSafariComponent::GetViolentExperience(PPropertyValue& value)
{
	value = GetDinoQuality(AQualities::QUALITY_VIOLENT);
}

void AVisSafariComponent::GetNonviolentExperience(PPropertyValue& value)
{
	value = GetDinoQuality(AQualities::QUALITY_NON_VIOLENT);
}

void AVisSafariComponent::SetUpgradeUmbrellas(const PPropertyValue& value)
{
	m_bHasUmbrellas = value.GetBoolean();
}

void AVisSafariComponent::CanModifyPrice(bool& canDecrease, bool&)
{
	canDecrease = m_eState != SAFARI_DRIVES;
}

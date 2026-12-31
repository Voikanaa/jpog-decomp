#include "game/AVisRideComponent.h"

#include "game/ADefaultState.h"
#include "game/AEnclosureAnalyser.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAlbumDialog.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASelectState.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitSelection.h"
#include "game/AVisibleUnit.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr int TEXT_CLOSED = 0x1040;
constexpr int TEXT_DAMAGED = 0x1041;
constexpr int TEXT_PURCHASE = 0x100A; // the heading
constexpr int STATUS_LABELS[] = {0x103C, 0x103C, 0x1042, 0x1044, 0x1043, 0x1045, 0x1046, TEXT_CLOSED, TEXT_DAMAGED};

constexpr auto RIDE_LEFT = static_cast<AUnit::LeaveBuildingReason>(4);
constexpr auto BUILDING_RESET = static_cast<AUnit::LeaveBuildingReason>(2);
constexpr float EJECT_RANGE = 0.5f; // more or less than the distance

TLString GetText(int id)
{
	return Toshi::TSystem::GetLocale()->Get(id);
}

AUnit* GetUnit(const Toshi::TManagedPtr<AUnitProxy>& proxy)
{
	return proxy ? proxy->GetUnit() : nullptr;
}

void ExitPark(Toshi::TArray<Toshi::TManagedPtr<AUnitProxy>>& units)
{
	for (int i = 0; i < units.GetNumElements(); ++i)
	{
		if (AUnit* unit = GetUnit(units[i]))
			unit->UnitExitPark();
	}
	units.Clear();
}

} // namespace

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AVisRideComponent, AVisComponent, 0x30000)

AAccessorTable AVisRideComponent::sm_oAccessorTable;
const int* const AVisRideComponent::sm_aStatusLabels = STATUS_LABELS;
float AVisRideComponent::m_fRideWaitTime = 10.0f;

TObject* AVisRideComponent::CreateObject()
{
	return nullptr;
}

TObject* AVisRideComponent::CreateObjectInPlace(void*)
{
	return nullptr;
}

void AVisRideComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(AVisComponent::StaticGetAccessorTable());
	const auto add = [](const char* name, void (AVisRideComponent::*get)(PPropertyValue&),
	                    void (AVisRideComponent::*canModify)(bool&, bool&) = nullptr,
	                    void(AVisRideComponent::* modify)(const PPropertyValue&) = nullptr)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	add("Status", &AVisRideComponent::GetGUIBuildingStatus, &AVisRideComponent::CanModifyBuildingStatus,
	    &AVisRideComponent::ModifyBuildingStatus);
	add("JumpToUnit", nullptr, &AVisRideComponent::CanJumpToUnit, &AVisRideComponent::JumpToUnit);
	add("LastDinoEvent", &AVisRideComponent::GetLastDinoEvent);
}

void AVisRideComponent::DeinitialiseStatic()
{
}

AVisRideComponent::AVisRideComponent() = default;

AVisRideComponent::~AVisRideComponent() = default;

AAccessorTable* AVisRideComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AVisRideComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AVisComponent::Initialise(owner, properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iMaxVisitorsOnRide, "MaxVisitorsOnRide", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iMaxVisitorsInQueue, "MaxVisitorsInQue", properties);
	int hasPath = 0;
	m_bCanLeaveQueue =
	    AUnitFactoryUnitType::GetUnitAttribute(hasPath, "ExitFromQueueAvailable", properties) && hasPath != 0;
}

bool AVisRideComponent::Serialise(ASaveData& data)
{
	AVisComponent::Serialise(data);
	data.PutValue("RideActiveTime", m_fRideTime);
	data.PutValue("VisitorsInQue", m_iVisitorsInQueue);
	data.PutValue("RideState", static_cast<int>(m_eRideState));
	data.PutValue("ExitUnlocked", !m_bExitLocked);
	data.PutValue("EntryUnlocked", !m_bEntryLocked);
	data.PutValue("LastArrival", m_fTimeSinceArrival);
	data.PutValue("Closed", m_bClosed);
	data.PutValue("CommenceRideWait", m_fMinWait);
	data.PutValue("ExitFromQueueAvail", m_bCanLeaveQueue);
	data.PutValue("VisitorsContained", m_oVisitors.GetNumElements());
	data.PutValue("StrandedVisitors", m_oStranded.GetNumElements());
	const auto putUnits = [&data](Units& units)
	{
		for (int i = 0; i < units.GetNumElements(); ++i)
			AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, units[i]);
	};
	putUnits(m_oVisitors);
	putUnits(m_oStranded);
	data.PutValue("Status", static_cast<int>(m_eStatus));
	data.PutValue("UnitsRescued", m_oRescued.GetNumElements());
	putUnits(m_oRescued);
	return true;
}

bool AVisRideComponent::Deserialise(ASaveData& data)
{
	AVisComponent::Deserialise(data);
	m_iAttractionName = -1; // rides have none
	if (AEnclosureAnalyser* analyser = GetEnclosureAnalyser())
		const_cast<AHQualities&>(analyser->GetCurrentQualities()).SetSpecialisedQuality(m_iAttractionName);
	if (data.GetClassVersionMinor(GetClass()) == 0)
	{
		int unused = 0;
		data.GetValue("VisitorsInRide", unused);
	}
	data.GetValue("RideActiveTime", m_fRideTime);
	data.GetValue("VisitorsInQue", m_iVisitorsInQueue);
	int state = m_eRideState;
	data.GetValue("RideState", state);
	m_eRideState = static_cast<RideState>(state);
	bool isUnlocked = false;
	data.GetValue("ExitUnlocked", isUnlocked);
	m_bExitLocked = !isUnlocked;
	data.GetValue("EntryUnlocked", isUnlocked);
	m_bEntryLocked = !isUnlocked;
	data.GetValue("LastArrival", m_fTimeSinceArrival);
	data.GetValue("Closed", m_bClosed);
	data.GetValue("CommenceRideWait", m_fMinWait);
	data.GetValue("ExitFromQueueAvail", m_bCanLeaveQueue);
	int numVisitors = 0;
	int numStranded = 0;
	data.GetValue("VisitorsContained", numVisitors);
	data.GetValue("StrandedVisitors", numStranded);
	const auto getUnits = [&data](Units& units, int count)
	{
		units.Clear();
		for (int i = 0; i < count; ++i)
		{
			Toshi::TManagedPtr<AUnitProxy> unit;
			AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, unit);
			units.Push(unit);
		}
	};
	getUnits(m_oVisitors, numVisitors);
	getUnits(m_oStranded, numStranded);
	if (data.GetClassVersionMajor(m_sClass) >= 2)
	{
		int status = m_eStatus;
		data.GetValue("Status", status);
		m_eStatus = static_cast<Status>(status);
	}
	int numRescued = 0;
	if (data.GetClassVersionMajor(m_sClass) >= 3)
		data.GetValue("UnitsRescued", numRescued);
	getUnits(m_oRescued, numRescued);
	return true;
}

void AVisRideComponent::PostDeserialiseLink()
{
}

int AVisRideComponent::GetPathCodeForName(const TPCString& name)
{
	const Toshi::TCString& text = name.GetCString();
	if (text.CompareNoCase("LeaveRide", -1) == 0)
		return PATH_LEAVE;
	if (text.CompareNoCase("EnterRide", -1) == 0)
		return PATH_ENTER;
	if (text.CompareNoCase("Que", -1) == 0)
		return PATH_QUEUE;
	return text.CompareNoCase("LeaveRideFromQueue", -1) == 0 ? PATH_LEAVE_QUEUE : -1;
}

bool AVisRideComponent::IsPathAllowed(const AUnit& unit, int path)
{
	if (!unit.IsVisitor())
		return false;
	switch (path)
	{
	case PATH_QUEUE:
		return true;
	case PATH_ENTER:
		if (m_bCanLeaveQueue && (GetOwnerBuilding()->IsForcedClosed() || !CanRideBeOpen()))
			return false;
		return CanRideBeOpen() && !m_bEntryLocked;
	case PATH_LEAVE:
		return !m_bExitLocked;
	case PATH_LEAVE_QUEUE:
		return m_bCanLeaveQueue && (GetOwnerBuilding()->IsForcedClosed() || !CanRideBeOpen());
	default:
		return false;
	}
}

void AVisRideComponent::UnitEnteredPath(AUnit& unit, int path)
{
	if (!unit.IsVisitor())
		return;
	if (path == PATH_QUEUE)
	{
		++m_iVisitorsInQueue;
	}
	else if (path == PATH_ENTER)
	{
		static_cast<AVisitorInterface&>(unit).SetVisitorFlag(AVisitorInterface::VISITOR_NO_DRIVES, true);
		m_fTimeSinceArrival = 0.0f;
		AddVisitor(unit);
	}
	else
	{
		AUnitComponent::UnitEnteredPath(unit, path);
	}
}

void AVisRideComponent::UnitExitedPath(AUnit& unit, int path)
{
	if (!unit.IsVisitor() || unit.IsDying())
		return;
	if (path == PATH_QUEUE)
	{
		--m_iVisitorsInQueue;
	}
	else if (path == PATH_LEAVE)
	{
		auto& visitor = static_cast<AVisitorInterface&>(unit);
		visitor.SetVisitorFlag(AVisitorInterface::VISITOR_NO_DRIVES, false);
		visitor.VisitorVisitedDinoAttractionBuilding(*this);
		RemoveVisitor(unit);
	}
	else if (path != PATH_ENTER)
	{
		AUnitComponent::UnitExitedPath(unit, path);
	}
}

void AVisRideComponent::Imp_UpdateControl(float time)
{
	switch (m_eRideState)
	{
	case RIDE_CLOSED:
		m_bEntryLocked = true;
		m_bExitLocked = false;
		if (CanRideBeOpen())
		{
			m_eRideState = RIDE_BOARDING;
			m_fTimeSinceArrival = 0.0f;
		}
		break;
	case RIDE_BOARDING:
		if (!CanRideBeOpen())
		{
			m_eRideState = RIDE_CLOSED;
			break;
		}
		m_bEntryLocked = false;
		m_bExitLocked = true;
		m_fTimeSinceArrival += time;
		if ((m_fTimeSinceArrival >= m_fMinWait && m_oVisitors.GetNumElements() >= m_iMaxVisitorsOnRide) ||
		    (m_fTimeSinceArrival >= m_fRideWaitTime && m_oVisitors.GetNumElements() >= m_iMinVisitors) ||
		    m_bStartsWithoutVisitors)
		{
			m_bEntryLocked = true;
			AttachVisitorsToRide();
			m_eRideState = RIDE_STARTING;
		}
		break;
	case RIDE_STARTING:
		if (PreRideComplete())
		{
			CommenceRide();
			if (AEnclosureAnalyser* analyser = GetEnclosureAnalyser())
				analyser->FixQualities(false);
			m_fRideTime = 0.0f;
			m_eRideState = RIDE_RUNNING;
		}
		break;
	case RIDE_RUNNING:
		m_fRideTime += time;
		UpdateVisitorsOnRide(time);
		if (IsRideComplete())
		{
			if (AEnclosureAnalyser* analyser = GetEnclosureAnalyser())
				analyser->FixQualities(true);
			m_eRideState = RIDE_ENDING;
		}
		break;
	case RIDE_ENDING:
		if (PostRideComplete())
		{
			m_bExitLocked = false;
			DetachVisitorsFromRide();
			RemoveRescuedUnits();
			m_eRideState = RIDE_LEAVING;
		}
		break;
	case RIDE_LEAVING:
		if (m_oVisitors.GetNumElements() <= 0)
			m_eRideState = CanRideBeOpen() ? RIDE_BOARDING : RIDE_CLOSED;
		break;
	}
	GetOwnerBuilding()->SetBuildingClosed(!CanBuildingBeOpen());
	UpdateBuildingStatus();
}

AVisitorInterface::VisitorDrive AVisRideComponent::GetPrimaryVisitorDrive() const
{
	return AVisitorInterface::DRIVE_DINO_EXPERIENCE;
}

void AVisRideComponent::GetGUIBuildingStatus(PPropertyValue& value)
{
	switch (m_eStatus)
	{
	case STATUS_NO_UNIT:
	{
		AUnit* unit = GetUnit(GetRideUnit());
		const PPropertyValue name(unit ? unit->GetTypeInfo()->GetScreenName() : GetUnitName());
		value = ALocale::FormatTags(GetText(sm_aStatusLabels[m_eStatus]), name);
		break;
	}
	case STATUS_CLOSED:
		value = GetText(TEXT_CLOSED);
		break;
	case STATUS_DAMAGED:
		value = GetText(TEXT_DAMAGED);
		break;
	default:
		if (m_eStatus > STATUS_NONE && m_eStatus < STATUS_COUNT)
			value = GetText(sm_aStatusLabels[m_eStatus]);
		break;
	}
}

void AVisRideComponent::CanModifyBuildingStatus(bool& canDecrease, bool& canIncrease)
{
	// Not while something else than the player keeps it closed.
	canIncrease = (GetOwnerBuilding()->GetOverrideFlags() & 6) == 0;
	canDecrease = canIncrease;
}

void AVisRideComponent::ModifyBuildingStatus(const PPropertyValue&)
{
	AUnitBuilding* building = GetOwnerBuilding();
	if (building->IsOverrideFlagSet(AUnitBuilding::OVERRIDE_PLAYER))
		building->ClearOverrideFlag(AUnitBuilding::OVERRIDE_PLAYER);
	else
		building->SetOverrideFlag(AUnitBuilding::OVERRIDE_PLAYER);
}

void AVisRideComponent::GetLastDinoEvent(PPropertyValue& value)
{
	if (AEnclosureAnalyser* analyser = GetEnclosureAnalyser())
		value = analyser->GetLastDinosaurEvent();
}

bool AVisRideComponent::CanBuildingBeOpen()
{
	return !IsQueueFull() && CanRideBeOpen() && !GetOwnerBuilding()->IsForcedClosed();
}

bool AVisRideComponent::IsRideFull()
{
	return m_oVisitors.GetNumElements() >= m_iMaxVisitorsOnRide;
}

bool AVisRideComponent::IsQueueFull()
{
	return m_iVisitorsInQueue >= m_iMaxVisitorsInQueue;
}

void AVisRideComponent::UpdateBuildingStatus()
{
	AUnitBuilding* building = GetOwnerBuilding();
	if (building->IsOverrideFlagSet(AUnitBuilding::OVERRIDE_DAMAGED))
		m_eStatus = STATUS_DAMAGED;
	else if (building->IsOverrideFlagSet(AUnitBuilding::OVERRIDE_PLAYER))
		m_eStatus = STATUS_CLOSED;
	else
		m_eStatus = IsQueueFull() ? STATUS_QUEUE_FULL : STATUS_NONE;
}

bool AVisRideComponent::PreRideComplete()
{
	return true;
}

bool AVisRideComponent::PostRideComplete()
{
	return true;
}

int AVisRideComponent::GetRideState()
{
	return m_eRideState;
}

int AVisRideComponent::GetVisitorsInQueCount() const
{
	return m_iVisitorsInQueue;
}

bool AVisRideComponent::IsRideExitLocked()
{
	return m_bExitLocked;
}

bool AVisRideComponent::IsRideEntryLocked()
{
	return m_bEntryLocked;
}

void AVisRideComponent::SetRideExitLocked(bool isLocked)
{
	m_bExitLocked = isLocked;
}

void AVisRideComponent::SetRideEntryLocked(bool isLocked)
{
	m_bEntryLocked = isLocked;
}

int AVisRideComponent::GetMaxVisitorsOnRideCount()
{
	return m_iMaxVisitorsOnRide;
}

int AVisRideComponent::GetVisitorsStrandedCount()
{
	return m_oStranded.GetNumElements();
}

int AVisRideComponent::GetTotalVisitorsInRideCount()
{
	return m_oVisitors.GetNumElements() + m_oRescued.GetNumElements();
}

int AVisRideComponent::GetRescuedUnitCount()
{
	return m_oRescued.GetNumElements();
}

int AVisRideComponent::GetVisitorsInRideCount()
{
	return m_oVisitors.GetNumElements();
}

bool AVisRideComponent::StartRideWithoutVisitors()
{
	return m_bStartsWithoutVisitors;
}

void AVisRideComponent::SetStartRideWithoutVisitors(bool isSet)
{
	m_bStartsWithoutVisitors = isSet;
}

void AVisRideComponent::ResetRide()
{
	m_fMinWait = 0.0f;
	m_iVisitorsInQueue = 0;
	m_eRideState = RIDE_CLOSED;
	m_bExitLocked = false;
	m_bEntryLocked = true;
	m_iUnused = 0;
	m_fTimeSinceArrival = 0.0f;
	GetOwnerBuilding()->RemoveAllUnitsFromBuilding(BUILDING_RESET);
	m_oStranded.Clear();
	m_oVisitors.Clear();
	m_oRescued.Clear();
}

void AVisRideComponent::RescueUnit(AVisibleUnit* unit)
{
	m_oRescued.Push(jpog::GetUnitProxy(*unit));
	AttachRescuedVisitorToRide(unit);
}

bool AVisRideComponent::IsUnitRescued(AVisibleUnit* unit)
{
	for (int i = 0; i < m_oRescued.GetNumElements(); ++i)
	{
		const AUnit* rescued = GetUnit(m_oRescued[i]);
		if (rescued != nullptr && rescued == unit)
			return true;
	}
	return false;
}

void AVisRideComponent::ViewPhotos(const PPropertyValue&)
{
	auto* state = new AModalDialogState(&APhotoAlbumDialog::m_sClass);
	static_cast<APhotoAlbumDialog*>(jpog::GetDialog(*state))->AttachPhotoAlbum(AParkManager::GetPhotoAlbum());
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(state);
}

void AVisRideComponent::CanViewPhotos(bool& canDecrease, bool& canIncrease)
{
	canIncrease = AParkManager::GetPhotoAlbum()->IsPhotoAlbumDialogEnabled();
	canDecrease = canIncrease;
}

void AVisRideComponent::EjectVisitorsFromUnit(AUnit* unit, float distance, bool)
{
	DetachVisitorsFromRide();
	const auto eject = [&](Units& units)
	{
		while (units.GetNumElements() != 0)
		{
			AUnit* visitor = GetUnit(units[units.GetNumElements() - 1]);
			if (visitor == nullptr)
			{
				units.Pop();
				continue;
			}
			GetOwnerBuilding()->UnitExitBuilding(*visitor, RIDE_LEFT);
			const TVector3 center = unit->GetSteer().GetPosition();
			TVector2 position(center.x, center.z);
			Toshi::TRandom& random = jpog::GetGameRandom();
			TVector2 offset = TVector2::VEC_POSX;
			offset.Rotate(random.GetFloat() * (TMath::PI * 2.0f));
			offset.Multiply(random.GetFloat2() * EJECT_RANGE + distance);
			position.Add(offset);
			static_cast<AVisitorInterface*>(visitor)->MoveVisitorToTerrain(position, false);
			units.Pop();
			AddStrandedVisitor(*visitor);
		}
	};
	eject(m_oVisitors);
	eject(m_oRescued);
}

void AVisRideComponent::DeleteAllContainedVisitors()
{
	ExitPark(m_oVisitors);
}

void AVisRideComponent::RemoveContainedVisitors()
{
	m_oVisitors.Clear();
}

void AVisRideComponent::AddVisitor(AUnit& unit)
{
	m_oVisitors.Push(jpog::GetUnitProxy(unit));
}

void AVisRideComponent::RemoveVisitor(AUnit& unit)
{
	const int index = FindUserInList(unit);
	if (index == -1)
		return;
	m_oVisitors.RemoveAt(index);
	ChargeFee(static_cast<AVisitorInterface&>(unit));
}

int AVisRideComponent::FindUserInList(const AUnit& unit)
{
	for (int i = 0; i < m_oVisitors.GetNumElements(); ++i)
	{
		if (GetUnit(m_oVisitors[i]) == &unit)
			return i;
	}
	return -1;
}

void AVisRideComponent::AddStrandedVisitor(AUnit& unit)
{
	m_oStranded.Push(jpog::GetUnitProxy(unit));
}

void AVisRideComponent::RemoveStrandedVisitor(const int& index)
{
	m_oStranded.RemoveAt(index);
}

AUnit* AVisRideComponent::GetStrandedVisitorsForIndex(const int&)
{
	return nullptr;
}

void AVisRideComponent::RemoveRescuedUnits()
{
	ExitPark(m_oRescued);
}

void AVisRideComponent::CloseRideStrandVisitors()
{
	while (m_oVisitors.GetNumElements() != 0)
	{
		// The original doesn't expect a visitor who is gone.
		if (AUnit* visitor = GetUnit(m_oVisitors[m_oVisitors.GetNumElements() - 1]))
		{
			GetOwnerBuilding()->UnitExitBuilding(*visitor, RIDE_LEFT);
			AddStrandedVisitor(*visitor);
		}
		m_oVisitors.Pop();
	}
	m_eRideState = RIDE_CLOSED;
}

void AVisRideComponent::JumpTo(AUnit* unit)
{
	ARootState* state = jpog::GetRootStateController().FindExistingState(ADefaultState::m_sClass);
	AParkManager::GetUnitSelection()->SetSelectedUnit(unit);
	state->TransferControl(new ASelectState(jpog::GetUnitProxy(*unit)));
}

void AVisRideComponent::ConfirmUnitPurchase(const TLString& question)
{
	auto* state = new AMessagePopupState(GetText(TEXT_PURCHASE), question, false, AGUICommands::COMMAND_YES,
	                                     AGUICommands::COMMAND_NO, AGUICommands::COMMAND_NONE,
	                                     AGUICommands::COMMAND_NONE, false, 60.0f);
	m_oPurchaseListener.Disconnect();
	m_oPurchaseListener.Connect(&state->GetResponseEmitter(), this, OnPurchaseMessage, 0);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(state);
}

bool AVisRideComponent::OnPurchaseMessage(AVisRideComponent* component, AMessagePopupState*,
                                          AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == AGUICommands::COMMAND_YES)
		component->PurchaseNewUnit();
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	return true;
}

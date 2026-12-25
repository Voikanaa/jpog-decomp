#include "game/AParkEntranceComponent.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/AParkInfo.h"
#include "game/AParkTime.h"
#include "game/ARoadPoint.h"
#include "game/ASaveData.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUpgradeAccessor.h"
#include "game/AVisitorTemptation.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

namespace
{

enum ArrivalText // our names; numbers of texts
{
	TEXT_NONE = 0x1031,
	TEXT_ARRIVING,
	TEXT_ARRIVING_ELSEWHERE,
	TEXT_BLOCKED,
	TEXT_FIRST_TIME // four texts, from soon to later
};

constexpr AConstantTypes::eFloatConstants TEXT_TIMES[] = {
    AConstantTypes::ParkNextArrivalTimeForDesc0, AConstantTypes::ParkNextArrivalTimeForDesc1,
    AConstantTypes::ParkNextArrivalTimeForDesc2, AConstantTypes::ParkNextArrivalTimeForDesc3};

} // namespace

JPOG_DEFINE_CLASS_COMMON(AParkEntranceComponent, AVisComponent)

AAccessorTable AParkEntranceComponent::sm_oAccessorTable;

void AParkEntranceComponent::InitialiseStatic()
{
	sm_oAccessorTable.AddAccessor(new AUpgradeAccessor(
	    "ParkEntranceUmbrellas", static_cast<AAccessor::SetMethod>(&AParkEntranceComponent::SetUpgradeUmbrellas)));
	sm_oAccessorTable.AddAccessor(new AUpgradeAccessor(
	    "ParkEntranceATM", static_cast<AAccessor::SetMethod>(&AParkEntranceComponent::SetUpgradeATM)));
	sm_oAccessorTable.AddAccessor("ParkNextArrival",
	                              static_cast<AAccessor::GetMethod>(&AParkEntranceComponent::GetParkNextArrival),
	                              nullptr, nullptr, nullptr);
}

void AParkEntranceComponent::DeinitialiseStatic()
{
}

TObject* AParkEntranceComponent::CreateObject()
{
	return nullptr;
}

TObject* AParkEntranceComponent::CreateObjectInPlace(void*)
{
	return nullptr;
}

// The original doesn't initialise m_bHasATM.
AParkEntranceComponent::AParkEntranceComponent()
    : m_fFirstDelay(1.0f), m_fNextDelay(1.0f), m_fArrivalTime(Toshi::TMath::MAXFLOAT), m_bHasUmbrellas(false),
      m_bHasATM(false), m_iNumArriving(0), m_uiEntryFee(0)
{
}

AParkEntranceComponent::~AParkEntranceComponent()
{
	AParkManager::GetParkInfo()->RemoveParkEntrance(this);
}

AAccessorTable* AParkEntranceComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AParkEntranceComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AParkEntranceComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AVisComponent::Initialise(owner, properties);
	m_iNumArriving = -1;
	m_uiEntryFee = 0;
	AUnitFactoryUnitType::GetUnitAttribute(m_fFirstDelay, "SpawnInitialDelay", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fNextDelay, "SpawnRepeatedDelay", properties);
	AParkManager::GetParkInfo()->AddParkEntrance(this);
}

bool AParkEntranceComponent::Serialise(ASaveData& data)
{
	AVisComponent::Serialise(data);
	data.PutValue("ArrivalTime", m_fArrivalTime);
	data.PutValue("CurrentNumVis", m_iNumArriving);
	data.PutValue("CurrentEFEE", m_uiEntryFee);
	return true;
}

bool AParkEntranceComponent::Deserialise(ASaveData& data)
{
	AVisComponent::Deserialise(data);
	data.GetValue("ArrivalTime", m_fArrivalTime);
	data.GetValue("CurrentNumVis", m_iNumArriving);
	data.GetValue("CurrentEFEE", m_uiEntryFee);
	return true;
}

int AParkEntranceComponent::GetBaseExpectedFee() const
{
	return 0;
}

AVisitorInterface::VisitorDrive AParkEntranceComponent::GetPrimaryVisitorDrive() const
{
	return AVisitorInterface::DRIVE_SECURITY;
}

void AParkEntranceComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	temptation.SetValueIfHigher(AVisitorTemptation::TYPE_EXIT, 1.0f);
	temptation.SetValueIfHigher(AVisitorTemptation::TYPE_SAFE, 1.0f);
}

void AParkEntranceComponent::UpdateParkState(AParkManager::ParkState)
{
}

void AParkEntranceComponent::InitiateArrival(unsigned int visitors, unsigned int entryFee)
{
	m_iNumArriving = static_cast<int>(visitors);
	m_uiEntryFee = entryFee;
	StartArrival();
}

void AParkEntranceComponent::HaveArrival()
{
	SetTimerToArrival(m_fFirstDelay);
}

void AParkEntranceComponent::HaveDeparted()
{
	m_iNumArriving = -1;
}

void AParkEntranceComponent::CancelArrival()
{
	m_fArrivalTime = Toshi::TMath::MAXFLOAT;
	m_iNumArriving = -1;
}

bool AParkEntranceComponent::IsArrivalInProgress() const
{
	return m_iNumArriving != -1;
}

bool AParkEntranceComponent::IsArrivalBlocked() const
{
	const AUnitBuilding& building = *GetOwnerBuilding();
	if (building.IsBuildingFull() || !building.IsConnectedToRoad())
		return true;
	const ARoadPoint* road = building.GetFirstRoadPoint();
	if (!road)
		return true;
	const ARoadSegment* segment = road->GetRandomNonFullSegment(nullptr, false);
	return !segment || segment->IsFull();
}

bool AParkEntranceComponent::FreeForArrival() const
{
	return !IsArrivalInProgress() && !IsArrivalBlocked();
}

void AParkEntranceComponent::SetTimerToArrival(float delay)
{
	m_fArrivalTime = AParkManager::GetParkTime()->GetTotalParkTime() + delay;
}

void AParkEntranceComponent::Imp_UpdateControl(float)
{
	if (m_fArrivalTime <= AParkManager::GetParkTime()->GetTotalParkTime())
		ArrivalEvent();
}

void AParkEntranceComponent::ArrivalEvent()
{
	if (m_uiEntryFee != 0)
		GetCommonBuildingComponent()->HaveIncome(static_cast<int>(m_uiEntryFee), APlayerInfo::MONEY_PARK_GATE);
	AVisitorInterface* visitor = AVisitorInterface::SpawnNewVisitor(m_uiEntryFee, -1);
	if (m_bHasUmbrellas)
		visitor->SetHasUmbrella(true);
	if (m_bHasATM)
		visitor->ApplyATMEffect();
	SetVisitorInPark(visitor);

	--m_iNumArriving;
	if (m_iNumArriving > 0)
	{
		SetTimerToArrival(m_fNextDelay);
		return;
	}
	m_fArrivalTime = Toshi::TMath::MAXFLOAT;
	StartDeparture();
}

void AParkEntranceComponent::SetVisitorInPark(AVisitorInterface* visitor)
{
	GetOwnerBuilding()->UnitEnterBuildingNetwork(*visitor, AInteriorNetworkNames::NETWORK_SPECIAL, 0);
}

void AParkEntranceComponent::SetUpgradeATM(const PPropertyValue& value)
{
	m_bHasATM = value.GetBoolean();
}

void AParkEntranceComponent::SetUpgradeUmbrellas(const PPropertyValue& value)
{
	m_bHasUmbrellas = value.GetBoolean();
}

void AParkEntranceComponent::GetParkNextArrival(PPropertyValue& value)
{
	const AParkInfo& park = *AParkManager::GetParkInfo();
	int text = TEXT_NONE;
	if (IsArrivalInProgress())
		text = TEXT_ARRIVING;
	else if (IsArrivalBlocked())
		text = TEXT_BLOCKED;
	else if (park.IsAnyArrivalOccurring())
		text = TEXT_ARRIVING_ELSEWHERE;
	else if (AParkManager::GetParkManager()->GetParkState() == AParkManager::PARK_OPEN)
	{
		const float timeLeft = park.GetNextArrivalTime() - AParkManager::GetParkTime()->GetOpenParkTime();
		for (int i = 0; i < 4 && text == TEXT_NONE; ++i)
		{
			if (timeLeft < AConstants::GetFloatConstant(TEXT_TIMES[i]))
				text = TEXT_FIRST_TIME + i;
		}
	}
	value = Toshi::TSystem::GetLocale()->Get(text);
}

#include "game/AUnitComponent.h"

#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitStaticData.h"
#include "game/UnitLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AUnitComponent, TObject)

AUnitComponent::AUnitComponent(bool doUpdate) : m_bDoUpdate(doUpdate), m_iStaticDataIndex(-1)
{
}

AUnitComponent::~AUnitComponent() = default;

void AUnitComponent::InitialiseAllToshiStatics()
{
	const auto initialise = [](TClass* componentClass, void*) -> bool
	{
		componentClass->InitialiseStatic();
		return true;
	};
	m_sClass.RecurseTree(nullptr, nullptr, initialise, nullptr);
}

void AUnitComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	SetOwner(owner);
	const TClass* dataClass = GetStaticDataClass();
	if (dataClass == nullptr)
		return;
	AUnitFactoryUnitType* type = jpog::GetUnitType(*GetOwner());
	m_iStaticDataIndex = type->FindUnitStaticDataIndex(dataClass);
	if (m_iStaticDataIndex != -1)
		return;
	auto* data = static_cast<AUnitStaticData*>(dataClass->CreateObject());
	data->Initialise(properties);
	m_iStaticDataIndex = type->AddUnitStaticData(data);
}

void AUnitComponent::OnPostCreate()
{
}

bool AUnitComponent::Serialise(ASaveData&)
{
	return true;
}

bool AUnitComponent::Deserialise(ASaveData&)
{
	return true;
}

void AUnitComponent::PostDeserialiseLink()
{
}

int AUnitComponent::GetPathCodeForName(const Toshi::TPCString&)
{
	return 0;
}

bool AUnitComponent::IsPathAllowed(const AUnit&, int)
{
	return true;
}

bool AUnitComponent::IsPathEntryUnlocked(const AUnit&, int)
{
	return true;
}

bool AUnitComponent::IsPathExitUnlocked(const AUnit&, int)
{
	return true;
}

float AUnitComponent::GetPathExitDelay(const AUnit&, int)
{
	return 0.0f;
}

void AUnitComponent::UnitEnteredPath(AUnit&, int)
{
}

void AUnitComponent::UnitExitedPath(AUnit&, int)
{
}

void AUnitComponent::UnitEnqueuedPath(AUnit&, int)
{
}

void AUnitComponent::UnitDequeuedPath(AUnit&, int)
{
}

void AUnitComponent::UnitPathAnimationStart(AUnit&, int)
{
}

void AUnitComponent::UnitPathAnimationEnd(AUnit&, int)
{
}

AUnitComponent::AUserAestheticState AUnitComponent::GetUserAestheticState(AUnit&, int)
{
	return AESTHETIC_NORMAL;
}

int AUnitComponent::GetPopulation() const
{
	return 0;
}

int AUnitComponent::GetCapacity() const
{
	return 0;
}

float AUnitComponent::GetPopulationRatio() const
{
	const int capacity = GetCapacity();
	const int population = GetPopulation();
	return capacity == 0 ? 0.0f : static_cast<float>(population) / static_cast<float>(capacity);
}

bool AUnitComponent::IsFull() const
{
	const int capacity = GetCapacity();
	const int population = GetPopulation();
	return capacity != 0 && population >= capacity;
}

void AUnitComponent::AffectTemptation(AVisitorTemptation&)
{
}

void AUnitComponent::VisitorAtBuildingEffect(AVisitorInterface*)
{
}

AAccessorTable* AUnitComponent::GetAccessorTable()
{
	return nullptr;
}

bool AUnitComponent::HasPostCreatedGameState()
{
	return false;
}

void AUnitComponent::RunPostCreatedGameState()
{
}

void AUnitComponent::DebugCreateAllSlaveUnits()
{
}

AUnit* AUnitComponent::GetOwner()
{
	return m_pOwner->GetUnit();
}

const AUnit* AUnitComponent::GetOwner() const
{
	return m_pOwner->GetUnit();
}

void AUnitComponent::SetDoUpdate(bool doUpdate)
{
	m_bDoUpdate = doUpdate;
}

void AUnitComponent::UpdateControl(float time)
{
	if (m_bDoUpdate)
		Imp_UpdateControl(time);
}

const TClass* AUnitComponent::GetStaticDataClass()
{
	return nullptr;
}

void AUnitComponent::Imp_UpdateControl(float)
{
}

AUnitStaticData* AUnitComponent::GetUnitStaticData()
{
	return jpog::GetUnitType(*GetOwner())->GetUnitStaticData(m_iStaticDataIndex);
}

const AUnitStaticData* AUnitComponent::GetUnitStaticData() const
{
	return jpog::GetUnitType(*GetOwner())->GetUnitStaticData(m_iStaticDataIndex);
}

void AUnitComponent::SetOwner(AUnit& owner)
{
	m_pOwner = jpog::GetUnitProxy(owner);
}

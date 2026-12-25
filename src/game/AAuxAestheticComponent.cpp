#include "game/AAuxAestheticComponent.h"

#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AAuxAestheticComponent, AUnitComponent, 0x10000)

AAuxAestheticComponent::AAuxAestheticComponent()
    : AUnitComponent(true), m_aItems(10, 0), m_fPlayCheckPeriod(Toshi::TMath::MAXFLOAT), m_fPlayCheckChance(-1.0f),
      m_fLastPlayTime(0.0f)
{
}

AAuxAestheticComponent::~AAuxAestheticComponent() = default;

void AAuxAestheticComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	int count = 0;
	AUnitFactoryUnitType::GetUnitAttribute(count, "NumPlayItems", properties);
	for (int i = 0; i < count; ++i)
	{
		APlayItem item;
		if (const PProperties* section = AUnitFactoryUnitType::GetSubSection("PlayItem", i, properties))
		{
			AUnitFactoryUnitType::GetUnitAttribute(item.m_sUnitType, "UnitType", section);
			AUnitFactoryUnitType::GetUnitAttribute(item.m_iPath, "PathNum", section);
		}
		m_aItems.Push(item);
	}
	AUnitFactoryUnitType::GetUnitAttribute(m_fPlayCheckPeriod, "PlayCheckPeriod", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fPlayCheckChance, "PlayCheckChance", properties);
	m_fLastPlayTime = AParkManager::GetParkTime()->GetTotalParkTime();
}

void AAuxAestheticComponent::Imp_UpdateControl(float)
{
	if (m_fPlayCheckChance > 0.0f &&
	    AParkManager::GetParkTime()->GetTotalParkTime() >= m_fLastPlayTime + m_fPlayCheckPeriod)
		PlayRandomItem();
}

void AAuxAestheticComponent::PlayRandomItem()
{
	PlayItem(&m_aItems[jpog::GetGameRandom().GetInt(0, m_aItems.GetNumElements())]);
}

void AAuxAestheticComponent::PlayItem(int index)
{
	PlayItem(&m_aItems[index]);
}

void AAuxAestheticComponent::PlayItem(APlayItem* item)
{
	m_fLastPlayTime = AParkManager::GetParkTime()->GetTotalParkTime();
	if (item->m_sUnitType.GetCString().IsEmpty())
		return;
	AUnitManager* units = AUnitManager::GetUnitManager();
	AUnit* unit = units->CreateUnit(item->m_sUnitType, TVector3::VEC_ZERO, TVector3::VEC_POSX);
	if (!static_cast<AUnitBuilding*>(GetOwner())
	         ->UnitEnterBuildingNetworkPath(*unit, AInteriorNetworkNames::NETWORK_AUXILIARY, item->m_iPath))
		units->DestroyUnit(unit);
}

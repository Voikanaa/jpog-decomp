#include "game/AResearchManager.h"

#include "game/AConstants.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/AResearchEffect.h"
#include "game/AResearchItem.h"
#include "game/AResearchRequirement.h"
#include "game/ASaveData.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/ParkState.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>
#include <memory>

using Toshi::TClass;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(AResearchManager, TTask, 0x20001)

namespace
{

constexpr int TEXT_CATEGORY_HELP = 0x101F;

// The numbers of the messages.
constexpr int EVENT_RESEARCH_COMPLETE = 0x72;
constexpr int EVENT_ALL_RESEARCH_COMPLETE = 0x73;

const char* const CATEGORY_NAMES[AResearchManager::CATEGORY_COUNT] = {"Undefined", "Visitors", "Vehicles", "Genetics",
                                                                      "Vaccines",  "Serums",   "Weapons"};

float GetTime()
{
	return AParkManager::GetParkTime()->GetTotalParkTime();
}

float GetRate(int teamSize)
{
	return static_cast<float>(teamSize) * AConstants::GetFloatConstant(AConstantTypes::ResearchWorkPerScientist);
}

} // namespace

AResearchManager::AResearchManager()
    : m_oCompletionEmitter(this), m_oAvailableEmitter(this), m_oRequirementCreators(10), m_oEffectCreators(10),
      m_pCurrentItem(nullptr), m_fCurrentStart(0.0f), m_fCurrentCompletion(0.0f), m_fRate(0.0f), m_iMinTeamSize(1),
      m_iMaxTeamSize(8), m_iTeamSize(0)
{
	for (int i = 0; i < CATEGORY_COUNT; ++i)
	{
		m_aCategoryNames[i] = TSystem::GetCStringPool()->Get(CATEGORY_NAMES[i]);
		m_aCategoryHelp[i] = TSystem::GetLocale()->Get(TEXT_CATEGORY_HELP + i);
	}
	SetTeamSize(1);
}

AResearchManager::~AResearchManager() = default;

bool AResearchManager::OnCreate()
{
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	RegisterRequirement(pool.Get("Research"), AResearchItemRequirement::Create);
	RegisterRequirement(pool.Get("UnitInPark"), AResearchUnitInParkRequirement::Create);
	RegisterRequirement(pool.Get("ParkRating"), AResearchParkRatingRequirement::Create);
	RegisterRequirement(pool.Get("ParkHasOpened"), AResearchParkHasOpenedRequirement::Create);
	RegisterRequirement(pool.Get("DiseaseFound"), AResearchDiseaseFoundRequirement::Create);
	RegisterEffect(pool.Get("BuildUnit"), AResearchBuildUnitEffect::Create);
	RegisterEffect(pool.Get("UpgradeUnit"), AResearchUpgradeUnitEffect::Create);
	RegisterEffect(pool.Get("Feature"), AResearchFeatureEffect::Create);
	RegisterEffect(pool.Get("VaccineFound"), AResearchVaccineFoundEffect::Create);
	RegisterEffect(pool.Get("SerumFound"), AResearchSerumFoundEffect::Create);
	m_oUnitCreationListener.Connect(&AUnitManager::GetUnitManager()->GetCreationEmitter(), this, OnUnitCreation, 0);
	m_oFeatureChangeListener.Connect(&jpog::GetFeatureInfo().GetChangeEmitter(), this, OnFeatureChange, 0);

	Load("Data/Research.ini");
	for (AResearchItem* item = m_oNotAvailableItems.Begin(); item != m_oNotAvailableItems.End(); item = item->Next())
		item->OnRetract(false);
	UpdateItems();
	return true;
}

bool AResearchManager::OnUpdate(float deltaTime)
{
	TTask::OnUpdate(deltaTime);
	if (!m_pCurrentItem || m_fRate <= 0.0f || GetTime() < m_fCurrentCompletion)
		return true;

	const Toshi::TLString name = m_pCurrentItem->GetScreenName();
	GiveItem(m_pCurrentItem, true);
	m_pCurrentItem = nullptr;
	m_fCurrentCompletion = 0.0f;
	m_fCurrentStart = 0.0f;
	UpdateItems();
	const int event = m_oAvailableItems.Count() == 0 ? EVENT_ALL_RESEARCH_COMPLETE : EVENT_RESEARCH_COMPLETE;
	AParkManager::GetParkEventSystem()->AddEvent(event, PPropertyValue(name), false, 0, 0.0f);
	ResearchCompletionEvent completion{m_pCurrentItem};
	m_oCompletionEmitter.Throw(&completion);
	return true;
}

bool AResearchManager::Load(const char* file)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(file, properties))
		return false;
	m_oAvailableItems.DeleteAll();
	m_oNotAvailableItems.DeleteAll();
	m_oCompletedItems.DeleteAll();
	int id = 1;
	for (auto property = properties.Begin(); property != properties.End(); ++property)
	{
		if (!property->GetValue()->IsType(PPropertyValue::TYPE_PROPS))
			continue;
		auto item = std::make_unique<AResearchItem>();
		item->Load(property->GetName().GetName(), id++, property->GetValue()->GetProperties(), this);
		m_oNotAvailableItems.InsertTail(item.release());
	}
	return true;
}

bool AResearchManager::Serialise(ASaveData& data)
{
	data.StartSubSection("Research");
	if (m_pCurrentItem)
	{
		data.PutValue("CurrentItem", m_pCurrentItem->GetUID());
		data.PutValue("CurrentStart", m_fCurrentStart);
		data.PutValue("CurrentCompletion", m_fCurrentCompletion);
	}
	else
	{
		data.PutValue("CurrentItem", 0);
		data.PutValue("CurrentStart", 0);
		data.PutValue("CurrentCompletion", 0);
	}
	data.PutValue("TeamSize", m_iTeamSize);
	SerialiseResearchList(data, "AvailableList", m_oAvailableItems);
	SerialiseResearchList(data, "CompletedList", m_oCompletedItems);
	data.EndSubSection("Research");
	return true;
}

bool AResearchManager::SerialiseResearchList(ASaveData& data, const char* name, TNodeList<AResearchItem>& items)
{
	const int count = items.Count();
	data.PutValue("ArraySize", count);
	if (count <= 0)
		return true;
	const auto names = std::make_unique<TPCString[]>(count);
	const auto ids = std::make_unique<int[]>(count);
	const auto progress = std::make_unique<float[]>(count);
	const auto isPaidFor = std::make_unique<bool[]>(count);
	int index = 0;
	for (const AResearchItem* item = items.Begin(); item != items.End(); item = item->Next(), ++index)
	{
		names[index] = item->GetName();
		ids[index] = item->GetUID();
		progress[index] = item->GetProgress();
		isPaidFor[index] = item->IsPaidFor();
	}
	if (data.IsASCII())
		data.PutValue(name, names.get(), count);
	else
		data.PutValue(name, ids.get(), count);
	data.PutValue(name, progress.get(), count);
	data.PutValue(name, isPaidFor.get(), count);
	return true;
}

bool AResearchManager::Deserialise(ASaveData& data)
{
	m_oNotAvailableItems.TakeAll(m_oAvailableItems);
	m_oNotAvailableItems.TakeAll(m_oCompletedItems);
	data.StartSubSection("Research");
	int currentItem = 0;
	data.GetValue("CurrentItem", currentItem);
	data.GetValue("CurrentStart", m_fCurrentStart);
	data.GetValue("CurrentCompletion", m_fCurrentCompletion);
	data.GetValue("TeamSize", m_iTeamSize);
	m_pCurrentItem = currentItem != 0 ? FindItemByUID(currentItem) : nullptr;
	m_fRate = GetRate(m_iTeamSize);
	DeserialiseResearchList(data, "AvailableList", m_oAvailableItems);
	DeserialiseResearchList(data, "CompletedList", m_oCompletedItems);
	for (AResearchItem* item = m_oNotAvailableItems.Begin(); item != m_oNotAvailableItems.End(); item = item->Next())
		item->OnRetract(false);
	for (AResearchItem* item = m_oAvailableItems.Begin(); item != m_oAvailableItems.End(); item = item->Next())
		item->OnAvailable(false);
	for (AResearchItem* item = m_oCompletedItems.Begin(); item != m_oCompletedItems.End(); item = item->Next())
		item->OnReceive(false);
	data.EndSubSection("Research");
	return true;
}

bool AResearchManager::DeserialiseResearchList(ASaveData& data, const char* name, TNodeList<AResearchItem>& items)
{
	const unsigned int version = data.GetClassVersion(m_sClass);
	const bool hasProgress = !data.IsASCII() || version >= 0x20000;
	const bool hasPaidFor = !data.IsASCII() || version >= 0x20001;
	int count = 0;
	data.GetValue("ArraySize", count);
	if (count <= 0)
		return true;
	const auto names = std::make_unique<TPCString[]>(count);
	const auto ids = std::make_unique<int[]>(count);
	const auto progress = std::make_unique<float[]>(count);
	const auto isPaidFor = std::make_unique<bool[]>(count);
	if (data.IsASCII())
		data.GetValue(name, names.get(), count);
	else
		data.GetValue(name, ids.get(), count);
	if (hasProgress)
		data.GetValue(name, progress.get(), count);
	if (hasPaidFor)
		data.GetValue(name, isPaidFor.get(), count);
	for (int i = 0; i < count; ++i)
	{
		AResearchItem* item = data.IsASCII() ? FindItemByName(names[i]) : FindItemByUID(ids[i]);
		if (!item)
			continue;
		if (hasProgress)
			item->SetProgress(progress[i]);
		item->SetPaidFor(hasPaidFor ? isPaidFor[i] : progress[i] > 0.0f);
		item->List()->Remove(item);
		items.InsertTail(item);
	}
	return true;
}

TNodeList<AResearchItem>& AResearchManager::GetNotAvailableItems()
{
	return m_oNotAvailableItems;
}

TNodeList<AResearchItem>& AResearchManager::GetAvailableItems()
{
	return m_oAvailableItems;
}

TNodeList<AResearchItem>& AResearchManager::GetCompletedItems()
{
	return m_oCompletedItems;
}

AResearchItem* AResearchManager::FindItemByName(const TPCString& name) const
{
	for (const auto* items : {&m_oNotAvailableItems, &m_oAvailableItems, &m_oCompletedItems})
		if (AResearchItem* item = FindItemByName(name, *items))
			return item;
	return nullptr;
}

AResearchItem* AResearchManager::FindItemByName(const TPCString& name, const TNodeList<AResearchItem>& items) const
{
	for (AResearchItem* item = items.Begin(); item != items.End(); item = item->Next())
		if (item->GetName() == name)
			return item;
	return nullptr;
}

AResearchItem* AResearchManager::FindItemByUID(int id) const
{
	for (const auto* items : {&m_oNotAvailableItems, &m_oAvailableItems, &m_oCompletedItems})
		if (AResearchItem* item = FindItemByUID(id, *items))
			return item;
	return nullptr;
}

AResearchItem* AResearchManager::FindItemByUID(int id, const TNodeList<AResearchItem>& items) const
{
	for (AResearchItem* item = items.Begin(); item != items.End(); item = item->Next())
		if (item->GetUID() == id)
			return item;
	return nullptr;
}

AResearchManager::ResearchStatus AResearchManager::GetItemStatus(const AResearchItem* item) const
{
	if (item->List() == &m_oNotAvailableItems)
		return RESEARCH_NOT_AVAILABLE;
	return item->List() == &m_oAvailableItems ? RESEARCH_AVAILABLE : RESEARCH_DONE;
}

void AResearchManager::UpdateItems()
{
	bool isAnyNew = false;
	for (AResearchItem* item = m_oNotAvailableItems.Begin(); item != m_oNotAvailableItems.End();)
	{
		AResearchItem* next = item->Next();
		if (item->AreRequirementsSatisfied())
		{
			if (item->GetTimeCost() == 0)
				GiveItem(item, true);
			else
			{
				MakeAvailableItem(item);
				isAnyNew = true;
			}
		}
		item = next;
	}
	if (isAnyNew)
	{
		NewResearchAvailableEvent event;
		m_oAvailableEmitter.Throw(&event);
	}
}

void AResearchManager::MakeAvailableItem(AResearchItem* item)
{
	if (!jpog::GetFeatureInfo().IsFeatureAllowed(item->GetName()) || item->List() != &m_oNotAvailableItems)
		return;
	m_oNotAvailableItems.Remove(item);
	m_oAvailableItems.InsertTail(item);
	item->OnAvailable(true);
}

void AResearchManager::GiveItem(AResearchItem* item, bool isResearched)
{
	TNodeList<AResearchItem>* items = item->List();
	if (items != &m_oAvailableItems && items != &m_oNotAvailableItems)
		return;
	items->Remove(item);
	m_oCompletedItems.InsertTail(item);
	item->OnReceive(isResearched);
}

void AResearchManager::CheatGiveAllResearch()
{
	if (m_pCurrentItem)
	{
		GiveItem(m_pCurrentItem, true);
		m_pCurrentItem = nullptr;
	}
	for (TNodeList<AResearchItem>* items : {&m_oNotAvailableItems, &m_oAvailableItems})
		for (AResearchItem* item = items->Begin(); item != items->End();)
		{
			AResearchItem* next = item->Next();
			GiveItem(item, false);
			item = next;
		}
}

void AResearchManager::StartResearch(AResearchItem* item)
{
	if (m_pCurrentItem)
		m_pCurrentItem->SetProgress(GetCurrentProgress());
	m_pCurrentItem = item;
	if (m_fRate > 0.0f)
	{
		const float duration = static_cast<float>(item->GetTimeCost()) / m_fRate;
		m_fCurrentStart = -(duration * item->GetProgress()) + GetTime();
		m_fCurrentCompletion = duration + m_fCurrentStart;
	}
	else
	{
		m_fCurrentStart = 0.0f;
		m_fCurrentCompletion = 0.0f;
	}
	if (!item->IsPaidFor())
	{
		AParkManager::GetPlayerInfo()->HaveCost(item->GetPriceCost(), APlayerInfo::MONEY_RESEARCH);
		m_pCurrentItem->SetPaidFor(true);
	}
}

AResearchItem* AResearchManager::GetCurrentResearch()
{
	return m_pCurrentItem;
}

float AResearchManager::GetCurrentProgress() const
{
	if (!m_pCurrentItem)
		return 0.0f;
	return (GetTime() - m_fCurrentStart) / (m_fCurrentCompletion - m_fCurrentStart);
}

void AResearchManager::SetTeamSize(int size)
{
	if (size == m_iTeamSize || size < m_iMinTeamSize || size > m_iMaxTeamSize)
		return;
	m_iTeamSize = size;
	SetResearchRate(GetRate(size));
}

int AResearchManager::GetTeamSize() const
{
	return m_iTeamSize;
}

int AResearchManager::GetMinTeamSize() const
{
	return m_iMinTeamSize;
}

int AResearchManager::GetMaxTeamSize() const
{
	return m_iMaxTeamSize;
}

float AResearchManager::GetResearchRate() const
{
	return m_fRate;
}

void AResearchManager::SetResearchRate(float rate)
{
	if (m_pCurrentItem && m_fRate != rate)
	{
		// What is done stays done.
		const auto work = static_cast<float>(m_pCurrentItem->GetTimeCost());
		const float oldDuration = work / m_fRate;
		const float duration = work / rate;
		m_fCurrentStart = ((GetTime() - m_fCurrentStart) * (oldDuration - duration)) / oldDuration + m_fCurrentStart;
		m_fCurrentCompletion = duration + m_fCurrentStart;
	}
	m_fRate = rate;
}

AResearchManager::Category AResearchManager::FindItemCategory(const TPCString& name) const
{
	const auto* category = std::find(std::begin(m_aCategoryNames), std::end(m_aCategoryNames), name);
	return category != std::end(m_aCategoryNames)
	           ? static_cast<Category>(std::distance(std::begin(m_aCategoryNames), category))
	           : CATEGORY_UNDEFINED;
}

const TPCString& AResearchManager::GetCategoryName(Category category) const
{
	return m_aCategoryNames[category];
}

const Toshi::TLString& AResearchManager::GetCategoryHelp(Category category) const
{
	return m_aCategoryHelp[category];
}

void AResearchManager::RegisterRequirement(const TPCString& name, RequirementCreator creator)
{
	m_oRequirementCreators.Insert(name, creator);
}

AResearchRequirement* AResearchManager::CreateRequirement(const TPCString& name, const PPropertyValue* value,
                                                          AResearchItem* item)
{
	const int index = m_oRequirementCreators.FindFirst(name);
	return index != -1 ? m_oRequirementCreators[index].second(value, item, this) : nullptr;
}

void AResearchManager::RegisterEffect(const TPCString& name, EffectCreator creator)
{
	m_oEffectCreators.Insert(name, creator);
}

AResearchEffect* AResearchManager::CreateEffect(const TPCString& name, const PPropertyValue* value, AResearchItem* item)
{
	const int index = m_oEffectCreators.FindFirst(name);
	return index != -1 ? m_oEffectCreators[index].second(value, item, this) : nullptr;
}

bool AResearchManager::OnUnitCreation(AResearchManager* manager, AUnitManager*, AUnitManager::AUnitCreationEvent* event)
{
	AUnit* unit = event->m_pUnit;
	if (unit->GetTypeInfo()->GetNumUnits() == 1)
		manager->UpdateItems();
	for (AResearchItem* item = manager->m_oCompletedItems.Begin(); item != manager->m_oCompletedItems.End();
	     item = item->Next())
		item->OnApplyToUnit(unit);
	return true;
}

bool AResearchManager::OnFeatureChange(AResearchManager* manager, AFeatureInfo*,
                                       AFeatureInfo::FeatureChangeEvent* event)
{
	// Other items may need what the mission doesn't allow.
	AResearchItem* item = manager->FindItemByName(event->m_sName);
	if (item && (event->m_uiFlags & AFeatureInfo::FEATURE_NOT_ALLOWED) != 0)
	{
		manager->GiveItem(item, false);
		manager->UpdateItems();
	}
	return true;
}

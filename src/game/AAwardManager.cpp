#include "game/AAwardManager.h"

#include "game/AAwardItem.h"
#include "game/AResearchEffect.h"
#include "game/AResearchRequirement.h"
#include "game/ASaveData.h"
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

JPOG_DEFINE_CLASS_WITH_VERSION(AAwardManager, TTask, 0x10000)

namespace
{

const char* const CATEGORY_NAMES[AAwardManager::CATEGORY_COUNT] = {"Undefined", "Visitors", "Dinosaurs", "Environment"};

} // namespace

AAwardManager::AAwardManager() : m_oEmitter(this), m_oRequirementCreators(10), m_oEffectCreators(10)
{
	for (int i = 0; i < CATEGORY_COUNT; ++i)
		m_aCategoryNames[i] = TSystem::GetCStringPool()->Get(CATEGORY_NAMES[i]);
}

AAwardManager::~AAwardManager() = default;

bool AAwardManager::OnCreate()
{
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	RegisterRequirement(pool.Get("DinoInPark"), AAwardDinoInParkRequirement::Create);
	RegisterRequirement(pool.Get("VisitorSafety"), AAwardVisitorSafetyRequirement::Create);
	RegisterRequirement(pool.Get("VisitorEntry"), AAwardVisitorEntryRequirement::Create);
	RegisterEffect(pool.Get("Trophy"), AAwardTrophyEffect::Create);
	Load("Data/Awards.ini");
	if (jpog::IsCheatMode())
		CheatGiveAllAward();
	UpdateItems();
	return true;
}

bool AAwardManager::OnUpdate(float deltaTime)
{
	TTask::OnUpdate(deltaTime);
	return true;
}

bool AAwardManager::Load(const char* file)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(file, properties))
		return false;
	m_oAvailableItems.DeleteAll();
	m_oCompletedItems.DeleteAll();
	int id = 1;
	for (auto property = properties.Begin(); property != properties.End(); ++property)
	{
		if (!property->GetValue()->IsType(PPropertyValue::TYPE_PROPS))
			continue;
		auto item = std::make_unique<AAwardItem>();
		item->Load(property->GetName().GetName(), id++, property->GetValue()->GetProperties(), this);
		m_oAvailableItems.InsertTail(item.release());
	}
	return true;
}

bool AAwardManager::Serialise(ASaveData& data)
{
	data.StartSubSection("Award");
	const auto ids = std::make_unique<int[]>(std::max(m_oAvailableItems.Count(), m_oCompletedItems.Count()));
	SerialiseAwardList(data, "CompletedList", m_oCompletedItems, ids.get());
	data.EndSubSection("Award");
	return true;
}

bool AAwardManager::SerialiseAwardList(ASaveData& data, const char* name, TNodeList<AAwardItem>& items, int* ids)
{
	int* id = ids;
	for (const AAwardItem* item = items.Begin(); item != items.End(); item = item->Next())
		*id++ = item->GetUID();
	data.PutValue("ArraySize", items.Count());
	if (items.Count() > 0)
		data.PutValue(name, ids, items.Count());
	return true;
}

bool AAwardManager::Deserialise(ASaveData& data)
{
	m_oAvailableItems.TakeAll(m_oCompletedItems);
	data.StartSubSection("Award");
	DeserialiseAwardList(data, "CompletedList", m_oCompletedItems);
	data.EndSubSection("Award");
	return true;
}

bool AAwardManager::DeserialiseAwardList(ASaveData& data, const char* name, TNodeList<AAwardItem>& items)
{
	int count = 0;
	data.GetValue("ArraySize", count);
	if (count <= 0)
		return true;
	const auto ids = std::make_unique<int[]>(count);
	data.GetValue(name, ids.get(), count);
	for (int i = 0; i < count; ++i)
		// The original doesn't expect that there is no such award.
		if (AAwardItem* item = FindItemByUID(ids[i]))
		{
			item->List()->Remove(item);
			items.InsertTail(item);
		}
	return true;
}

TNodeList<AAwardItem>& AAwardManager::GetAvailableItems()
{
	return m_oAvailableItems;
}

TNodeList<AAwardItem>& AAwardManager::GetCompletedItems()
{
	return m_oCompletedItems;
}

AAwardItem* AAwardManager::FindItemByName(const TPCString& name) const
{
	AAwardItem* item = FindItemByName(name, m_oAvailableItems);
	return item ? item : FindItemByName(name, m_oCompletedItems);
}

AAwardItem* AAwardManager::FindItemByName(const TPCString& name, const TNodeList<AAwardItem>& items) const
{
	for (AAwardItem* item = items.Begin(); item != items.End(); item = item->Next())
		if (item->GetName() == name)
			return item;
	return nullptr;
}

AAwardItem* AAwardManager::FindItemByUID(int id) const
{
	AAwardItem* item = FindItemByUID(id, m_oAvailableItems);
	return item ? item : FindItemByUID(id, m_oCompletedItems);
}

AAwardItem* AAwardManager::FindItemByUID(int id, const TNodeList<AAwardItem>& items) const
{
	for (AAwardItem* item = items.Begin(); item != items.End(); item = item->Next())
		if (item->GetUID() == id)
			return item;
	return nullptr;
}

AAwardManager::AwardStatus AAwardManager::GetItemStatus(const AAwardItem* item) const
{
	return item->List() == &m_oAvailableItems ? AWARD_AVAILABLE : AWARD_RECEIVED;
}

void AAwardManager::UpdateItems()
{
	for (AAwardItem* item = m_oAvailableItems.Begin(); item != m_oAvailableItems.End();)
	{
		AAwardItem* next = item->Next();
		if (item->AreRequirementsSatisfied())
			GiveItem(item);
		item = next;
	}
}

void AAwardManager::GiveItem(AAwardItem* item)
{
	if (item->List() == &m_oAvailableItems)
	{
		m_oAvailableItems.Remove(item);
		m_oCompletedItems.InsertTail(item);
	}
	else if (item->List() != &m_oCompletedItems)
		return;
	item->OnReceive();
}

void AAwardManager::CheatGiveAllAward()
{
	for (AAwardItem* item = m_oAvailableItems.Begin(); item != m_oAvailableItems.End();)
	{
		AAwardItem* next = item->Next();
		GiveItem(item);
		item = next;
	}
}

AAwardManager::Category AAwardManager::FindItemCategory(const TPCString& name) const
{
	const auto* category = std::find(std::begin(m_aCategoryNames), std::end(m_aCategoryNames), name);
	return category != std::end(m_aCategoryNames)
	           ? static_cast<Category>(std::distance(std::begin(m_aCategoryNames), category))
	           : CATEGORY_UNDEFINED;
}

const TPCString& AAwardManager::GetCategoryName(Category category) const
{
	return m_aCategoryNames[category];
}

void AAwardManager::RegisterRequirement(const TPCString& name, RequirementCreator creator)
{
	m_oRequirementCreators.Insert(name, creator);
}

AAwardRequirement* AAwardManager::CreateRequirement(const TPCString& name, const PPropertyValue* value,
                                                    AAwardItem* item)
{
	const int index = m_oRequirementCreators.FindFirst(name);
	return index != -1 ? m_oRequirementCreators[index].second(value, item, this) : nullptr;
}

void AAwardManager::RegisterEffect(const TPCString& name, EffectCreator creator)
{
	m_oEffectCreators.Insert(name, creator);
}

AAwardEffect* AAwardManager::CreateEffect(const TPCString& name, const PPropertyValue* value, AAwardItem* item)
{
	const int index = m_oEffectCreators.FindFirst(name);
	return index != -1 ? m_oEffectCreators[index].second(value, item, this) : nullptr;
}

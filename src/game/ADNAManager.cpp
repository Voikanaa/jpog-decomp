#include "game/ADNAManager.h"

#include "game/AConstants.h"
#include "game/AFossilHuntManager.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/SaveSection.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TEmitter;
using Toshi::TGUITextureSection;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(ADNAManager, TObject, 0x20000)

namespace
{

constexpr int FULL_DNA = 100;
constexpr float SPECIES_COUNT_PERIOD = 15.0f; // seconds

// What the player hears about in the park's messages.
enum : int
{
	EVENT_NEW_MARKET_ITEMS = 0x61,
	EVENT_STORAGE_FULL = 0x65,
	EVENT_DNA_INCREASED = 0x6C,
	EVENT_DNA_COMPLETE_FOSSILS_SOLD = 0x6D,
	EVENT_DNA_ENOUGH = 0x97,
	EVENT_DNA_TOO_LITTLE = 0x98,
	EVENT_DNA_ALREADY_COMPLETE = 0x99,
	EVENT_SEQUENCED = 0x9A
};

// Numbers of texts.
enum : int
{
	TEXT_PRICE_LOW = 0x2028,
	TEXT_PRICE_NORMAL,
	TEXT_PRICE_HIGH
};

float GetConstant(AConstantTypes::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

float GetRandomBetween(AConstantTypes::eFloatConstants min, AConstantTypes::eFloatConstants max)
{
	return jpog::GetGameRandom().GetFloatMinMax(GetConstant(min), GetConstant(max));
}

TGUITextureSection* FindIcon(const char* name)
{
	return jpog::FindTextureSection(TSystem::GetCStringPool()->Get(name));
}

} // namespace

ADNAManager::ADNAManager()
    : m_oAcquisition(this), m_oMarketUpdate(this), m_oSequencingCompleted(this), m_pSequenceItem(nullptr),
      m_fSequenceDuration(0.0f), m_fSequenceEndTime(0.0f), m_iMaxQueued(4),
      m_iWarehouseSize(AConstants::GetIntConstant(AConstantTypes::FossilStorageMaxItems)),
      m_iMarketSize(AConstants::GetIntConstant(AConstantTypes::FossilMarketMaxItems)), m_bSequenceAllStored(false)
{
	m_oDinoList.Create();
	for (float& modifier : m_aSellPriceModifiers)
		modifier =
		    GetRandomBetween(AConstantTypes::SellPriceModifierStartMin, AConstantTypes::SellPriceModifierStartMax);
	m_aFossilIcons[0][0] = FindIcon("Fossil_Herbivore_Low");
	m_aFossilIcons[0][1] = FindIcon("Fossil_Herbivore_Medium");
	m_aFossilIcons[0][2] = FindIcon("Fossil_Herbivore_High");
	m_aFossilIcons[1][0] = FindIcon("Fossil_Carnivore_Low");
	m_aFossilIcons[1][1] = FindIcon("Fossil_Carnivore_Medium");
	m_aFossilIcons[1][2] = FindIcon("Fossil_Carnivore_High");
	m_aAmberIcons[0] = FindIcon("Fossil_Amber_1");
	m_aAmberIcons[1] = FindIcon("Fossil_Amber_2");
	m_aAmberIcons[2] = FindIcon("Fossil_Amber_3");
	m_pGoldIcon = FindIcon("Fossil_Gold");
	m_pOpalsIcon = FindIcon("Fossil_Opals");
	m_pSilverIcon = FindIcon("Fossil_Silver");
}

ADNAManager::~ADNAManager()
{
	delete m_pSequenceItem;
}

void ADNAManager::Create()
{
}

void ADNAManager::TimeUpdate(float parkTime)
{
	if (AParkManager::GetParkTime()->IsNewMonth())
		for (float& modifier : m_aSellPriceModifiers)
		{
			modifier += GetRandomBetween(AConstantTypes::SellPriceModifierTimeChangeMin,
			                             AConstantTypes::SellPriceModifierTimeChangeMax);
			TMath::Clip(modifier, GetConstant(AConstantTypes::SellPriceModifierMin),
			            GetConstant(AConstantTypes::SellPriceModifierMax));
		}

	if (m_pSequenceItem && m_fSequenceEndTime < parkTime)
	{
		ADNAItem* item = m_pSequenceItem;
		const ADinoInfo& dino = *m_oDinoList.GetDinoInfo(item->GetDinoIndex());
		const int oldLevel = dino.GetDNALevel();
		m_oDinoList.ProcessDNAItem(*item);
		const int newLevel = dino.GetDNALevel();
		int soldCount = 0;
		int soldMoney = 0;
		if (newLevel >= FULL_DNA)
		{
			RemoveMarketFossils(&dino);
			SellAllFossils(m_oQueued, &dino, soldCount, soldMoney);
			SellAllFossils(m_oStored, &dino, soldCount, soldMoney);
		}
		m_pSequenceItem = nullptr;
		m_fSequenceDuration = 0.0f;
		StartSequencing(ChooseNextSequencingItem());

		static const int s_iEnoughDNA = AConstants::GetIntConstant(AConstantTypes::DinoMinimumHatchableDNA);
		AParkEventSystem& events = *AParkManager::GetParkEventSystem();
		const PPropertyValue name(dino.GetScreenName());
		events.AddEvent(EVENT_SEQUENCED, name, false, 0, 0.0f);
		if (oldLevel == FULL_DNA)
			events.AddEvent(EVENT_DNA_ALREADY_COMPLETE, name, false, 0, 0.0f);
		else if (newLevel < s_iEnoughDNA)
			events.AddEvent(EVENT_DNA_TOO_LITTLE, name, PPropertyValue(newLevel), PPropertyValue(s_iEnoughDNA), false,
			                0, 0.0f);
		else if (soldCount > 0)
			events.AddEvent(EVENT_DNA_COMPLETE_FOSSILS_SOLD, name, PPropertyValue(soldCount), PPropertyValue(soldMoney),
			                false, 0, 0.0f);
		else
			events.AddEvent(oldLevel < s_iEnoughDNA ? EVENT_DNA_ENOUGH : EVENT_DNA_INCREASED, name,
			                PPropertyValue(newLevel), false, 0, 0.0f);

		SequencingCompletedEvent event = {item};
		m_oSequencingCompleted.Throw(&event);
		delete item;
	}

	static float s_fTimeSinceCount = 0.0f;
	s_fTimeSinceCount += jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	if (s_fTimeSinceCount >= SPECIES_COUNT_PERIOD)
	{
		s_fTimeSinceCount = 0.0f;
		m_oDinoList.RefreshDinoSpeciesCounts();
	}
}

ADinoList* ADNAManager::GetDinoList()
{
	return &m_oDinoList;
}

TNodeList<ADNAItem>& ADNAManager::GetItemsQueued()
{
	return m_oQueued;
}

TNodeList<ADNAItem>& ADNAManager::GetItemsStored()
{
	return m_oStored;
}

TNodeList<ADNAItem>& ADNAManager::GetMarketItems()
{
	return m_oMarket;
}

bool ADNAManager::IsQueueFull() const
{
	return m_iMaxQueued <= m_oQueued.Count();
}

bool ADNAManager::IsStorageFull() const
{
	return m_iWarehouseSize <= m_oStored.Count();
}

bool ADNAManager::AddStoredItem(ADNAItem* item)
{
	if (IsStorageFull())
		return false;
	if (item == m_pSequenceItem)
		StartSequencing(nullptr);
	if (item->List() == &m_oQueued)
		m_oQueued.Remove(item);
	m_oStored.InsertTail(item);
	if (!m_pSequenceItem)
		StartSequencing(ChooseNextSequencingItem());
	AcquisitionEvent event = {1};
	m_oAcquisition.Throw(&event);
	if (IsStorageFull())
		StorageFullChanged(true);
	return true;
}

bool ADNAManager::Purchase(ADNAItem* item)
{
	if (IsStorageFull())
		return false;
	if (!AParkManager::GetPlayerInfo()->HaveCost(item->GetBuyValue(), APlayerInfo::MONEY_FOSSILS_BOUGHT))
		return false;
	m_oMarket.Remove(item);
	AddStoredItem(item);
	return true;
}

void ADNAManager::Sell(ADNAItem* item)
{
	const bool wasFull = IsStorageFull();
	if (item == m_pSequenceItem)
		StartSequencing(nullptr);
	item->List()->Remove(item);
	AParkManager::GetPlayerInfo()->EarnProfit(GetSellValue(item), APlayerInfo::MONEY_FOSSILS_SOLD);
	// The more of a kind is sold, the less it is worth.
	float& modifier = m_aSellPriceModifiers[item->GetType()];
	modifier += GetRandomBetween(AConstantTypes::SellPriceModifierSellChangeMin,
	                             AConstantTypes::SellPriceModifierSellChangeMax);
	TMath::Clip(modifier, GetConstant(AConstantTypes::SellPriceModifierMin),
	            GetConstant(AConstantTypes::SellPriceModifierMax));
	if (!m_pSequenceItem)
		StartSequencing(ChooseNextSequencingItem());
	AcquisitionEvent event = {-1};
	m_oAcquisition.Throw(&event);
	delete item;
	if (wasFull && !IsStorageFull())
		StorageFullChanged(false);
}

int ADNAManager::GetSellValue(ADNAItem* item)
{
	if (item->IsFossilOrAmber())
		return item->GetSellValue();
	return TMath::RoundToInt(static_cast<float>(item->GetSellValue()) * m_aSellPriceModifiers[item->GetType()]);
}

TLString ADNAManager::GetSellPriceDescription(ADNAItem* item)
{
	const float modifier = m_aSellPriceModifiers[item->GetType()];
	int text = TEXT_PRICE_NORMAL;
	if (modifier < GetConstant(AConstantTypes::SellPriceModifierLowMarketLevel))
		text = TEXT_PRICE_LOW;
	else if (modifier > GetConstant(AConstantTypes::SellPriceModifierHighMarketLevel))
		text = TEXT_PRICE_HIGH;
	return TSystem::GetLocale()->Get(text);
}

void ADNAManager::UpdateFossilMarket(int count)
{
	if (m_oDinoList.GetNumIncompleteDinoTypes() == 0)
		return;
	const int maxItems = AConstants::GetIntConstant(AConstantTypes::FossilMarketMaxItems);
	for (int i = 0; i < count; ++i)
	{
		auto* item = new ADNAItem;
		item->Create(m_oDinoList);
		if (!item->IsFossilOrAmber() || m_oDinoList.GetDinoInfo(item->GetDinoIndex())->GetDNALevel() >= FULL_DNA)
		{
			delete item;
			continue;
		}
		while (m_oMarket.Count() >= maxItems)
			RemoveOldestItem(m_oMarket);
		m_oMarket.InsertTail(item);
	}
	AParkManager::GetParkEventSystem()->AddEvent(EVENT_NEW_MARKET_ITEMS, false, 0, 0.0f);
	MarketUpdateEvent event = {count};
	m_oMarketUpdate.Throw(&event);
}

void ADNAManager::Sequence(ADNAItem* item)
{
	const bool wasFull = IsStorageFull();
	m_oStored.Remove(item);
	m_oQueued.InsertTail(item);
	if (!m_pSequenceItem)
		StartSequencing(ChooseNextSequencingItem());
	if (wasFull && !IsStorageFull())
		StorageFullChanged(false);
}

void ADNAManager::MoveUp(ADNAItem* item)
{
	ADNAItem* previous = item->Prev();
	if (previous == m_oQueued.End())
	{
		StartSequencing(item);
		return;
	}
	m_oQueued.Remove(item);
	m_oQueued.InsertBefore(item, previous);
}

void ADNAManager::UpdateSequencingQueue()
{
	if (!m_pSequenceItem)
		StartSequencing(ChooseNextSequencingItem());
}

ADNAItem* ADNAManager::GetSequenceItem() const
{
	return m_pSequenceItem;
}

float ADNAManager::GetSequencingProgress() const
{
	if (!m_pSequenceItem)
		return -1.0f;
	const float timeLeft = -AParkManager::GetParkTime()->GetTotalParkTime() + m_fSequenceEndTime;
	return -(timeLeft / m_fSequenceDuration) + 1.0f;
}

// The item before it, if any, goes back to the start of the queue.
void ADNAManager::StartSequencing(ADNAItem* item)
{
	if (item == m_pSequenceItem)
		return;
	if (!item)
		m_fSequenceDuration = 0.0f;
	else
	{
		const bool wasFull = IsStorageFull();
		if (item->List() == &m_oStored || item->List() == &m_oQueued)
			item->List()->Remove(item);
		m_fSequenceDuration = GetConstant(AConstantTypes::DNASequenceTime);
		const AResearchItem* sequencer =
		    AParkManager::GetResearchManager()->FindItemByName(TSystem::GetCStringPool()->Get("JPISuperSequencer"));
		if (sequencer && sequencer->GetStatus() == AResearchManager::RESEARCH_DONE)
			m_fSequenceDuration *= GetConstant(AConstantTypes::DNASuperSequencerRate);
		m_fSequenceEndTime = m_fSequenceDuration + AParkManager::GetParkTime()->GetTotalParkTime();
		if (wasFull && !IsStorageFull())
			StorageFullChanged(false);
	}
	if (m_pSequenceItem)
		m_oQueued.InsertHead(m_pSequenceItem);
	m_pSequenceItem = item;
}

ADNAItem* ADNAManager::ChooseNextSequencingItem()
{
	const TNodeList<ADNAItem>& items = m_bSequenceAllStored ? m_oStored : m_oQueued;
	return items.IsEmpty() ? nullptr : items.Begin();
}

void ADNAManager::StorageFullChanged(bool isFull)
{
	AParkManager::GetFossilHuntManager()->SetDiggingEnabled(!isFull);
	if (isFull)
		AParkEventSystem::GetParkEventSystem()->AddEvent(EVENT_STORAGE_FULL, false, 0, 0.0f);
}

void ADNAManager::RemoveOldestItem(TNodeList<ADNAItem>& items)
{
	ADNAItem* oldest = items.Begin();
	for (ADNAItem* item = oldest->Next(); item != items.End(); item = item->Next())
		if (item->GetExpiryTime() < oldest->GetExpiryTime())
			oldest = item;
	items.Remove(oldest);
	delete oldest;
}

void ADNAManager::RemoveMarketFossils(const ADinoInfo* dino)
{
	int count = 0;
	for (ADNAItem *item = m_oMarket.Begin(), *next; item != m_oMarket.End(); item = next)
	{
		next = item->Next();
		if (item->GetType() != ADinoConstants::ITEM_TYPE_FOSSIL ||
		    m_oDinoList.GetDinoInfo(item->GetDinoIndex()) != dino)
			continue;
		++count;
		m_oMarket.Remove(item);
		delete item;
	}
	if (count == 0)
		return;
	MarketUpdateEvent event = {-count};
	m_oMarketUpdate.Throw(&event);
}

void ADNAManager::SellAllFossils(TNodeList<ADNAItem>& items, const ADinoInfo* dino, int& count, int& money)
{
	for (ADNAItem *item = items.Begin(), *next; item != items.End(); item = next)
	{
		next = item->Next();
		if (item->GetType() != ADinoConstants::ITEM_TYPE_FOSSIL ||
		    m_oDinoList.GetDinoInfo(item->GetDinoIndex()) != dino)
			continue;
		++count;
		money += GetSellValue(item);
		Sell(item);
	}
}

TGUITextureSection* ADNAManager::GetItemIcon(const ADNAItem* item)
{
	switch (item->GetType())
	{
	case ADinoConstants::ITEM_TYPE_FOSSIL:
		return GetFossilIcon(m_oDinoList.GetDinoInfo(item->GetDinoIndex())->GetFoodGroup(), item->GetQuality());
	case ADinoConstants::ITEM_TYPE_AMBER:
		return GetAmberIcon(jpog::GetGameRandom().GetInt(0, 2));
	case ADinoConstants::ITEM_TYPE_GOLD:
		return m_pGoldIcon;
	case ADinoConstants::ITEM_TYPE_OPALS:
		return m_pOpalsIcon;
	case ADinoConstants::ITEM_TYPE_SILVER:
		return m_pSilverIcon;
	default:
		return m_aFossilIcons[0][0];
	}
}

TGUITextureSection* ADNAManager::GetFossilIcon(ADinoConstants::DinoClassEatGroup group,
                                               ADinoConstants::ItemScore quality)
{
	const int row = group != 0 ? 1 : 0;
	switch (static_cast<int>(quality))
	{
	case 0:
	case 1:
		return m_aFossilIcons[row][0];
	case 2:
		return m_aFossilIcons[row][1];
	case 3:
	case 4:
	case 5:
		return m_aFossilIcons[row][2];
	default:
		return m_aFossilIcons[0][0];
	}
}

TGUITextureSection* ADNAManager::GetAmberIcon(int index)
{
	return m_aAmberIcons[index % 3];
}

TEmitter<ADNAManager, ADNAManager::AcquisitionEvent>* ADNAManager::GetAcquisitionEmitter()
{
	return &m_oAcquisition;
}

TEmitter<ADNAManager, ADNAManager::MarketUpdateEvent>* ADNAManager::GetMarketUpdateEmitter()
{
	return &m_oMarketUpdate;
}

TEmitter<ADNAManager, ADNAManager::SequencingCompletedEvent>* ADNAManager::GetSequencingCompletedEmitter()
{
	return &m_oSequencingCompleted;
}

bool ADNAManager::Serialise(ASaveData& data)
{
	data.PutValue("SequenceDuration", m_fSequenceDuration);
	data.PutValue("SequenceEndTime", m_fSequenceEndTime);
	if (m_fSequenceDuration > 0.0f)
	{
		data.StartSubSection("SequenceItem");
		m_pSequenceItem->Serialise(data);
		data.EndSubSection("SequenceItem");
	}
	data.PutValue("WarehouseSize", m_iWarehouseSize);
	SerialiseItems(data, m_oQueued, const_cast<char*>("QueuedItems"));
	SerialiseItems(data, m_oStored, const_cast<char*>("StoredItems"));
	SerialiseItems(data, m_oMarket, const_cast<char*>("MarketItems"));
	jpog::SerialiseSection(data, m_oDinoList);
	data.PutValue("SellPriceModifiers", m_aSellPriceModifiers, ADinoConstants::ITEM_TYPE_COUNT);
	return true;
}

bool ADNAManager::Deserialise(ASaveData& data)
{
	const unsigned short version = data.GetClassVersionMajor(m_sClass);
	m_oQueued.DeleteAll();
	m_oStored.DeleteAll();
	m_oMarket.DeleteAll();
	delete m_pSequenceItem;
	m_pSequenceItem = nullptr; // the original leaves the old address if the game has no item
	data.GetValue("SequenceDuration", m_fSequenceDuration);
	data.GetValue("SequenceEndTime", m_fSequenceEndTime);
	if (m_fSequenceDuration > 0.0f)
	{
		data.StartSubSection("SequenceItem");
		m_pSequenceItem = new ADNAItem;
		m_pSequenceItem->Deserialise(data);
		data.EndSubSection("SequenceItem");
	}
	data.GetValue("WarehouseSize", m_iWarehouseSize);
	DeserialiseItems(data, m_oQueued, const_cast<char*>("QueuedItems"));
	DeserialiseItems(data, m_oStored, const_cast<char*>("StoredItems"));
	DeserialiseItems(data, m_oMarket, const_cast<char*>("MarketItems"));
	jpog::DeserialiseSection(data, m_oDinoList);
	if (version > 1)
		data.GetValue("SellPriceModifiers", m_aSellPriceModifiers, ADinoConstants::ITEM_TYPE_COUNT);
	return true;
}

void ADNAManager::SerialiseItems(ASaveData& data, TNodeList<ADNAItem>& items, char* name)
{
	data.StartSubSection(name);
	data.PutValue("ListSize", items.Count());
	for (ADNAItem* item = items.Begin(); item != items.End(); item = item->Next())
	{
		data.StartSubSection("DNAItem");
		item->Serialise(data);
		data.EndSubSection("DNAItem");
	}
	data.EndSubSection(name);
}

void ADNAManager::DeserialiseItems(ASaveData& data, TNodeList<ADNAItem>& items, char* name)
{
	data.StartSubSection(name);
	int count = 0;
	data.GetValue("ListSize", count);
	for (int i = 0; i < count; ++i)
	{
		data.StartSubSection("DNAItem");
		auto* item = new ADNAItem;
		item->Deserialise(data);
		items.InsertTail(item);
		data.EndSubSection("DNAItem");
	}
	data.EndSubSection(name);
}

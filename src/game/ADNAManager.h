#pragma once

#include "common/layout.h"
#include "game/ADNAItem.h"
#include "game/ADinoList.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

class ASaveData;

// The species of dinosaurs, and the fossils and amber that the player finds, trades and gets DNA from (SimJP.exe).
class ADNAManager : public Toshi::TObject
{
public:
	// Something was found or sold.
	struct AcquisitionEvent
	{
		int count; // negative if sold
	};
	// The market has more or, if negative, fewer things.
	struct MarketUpdateEvent
	{
		int count;
	};
	struct SequencingCompletedEvent
	{
		ADNAItem* item; // deleted afterwards
	};

	ADNAManager();
	ADNAManager(const ADNAManager&) = delete;
	ADNAManager& operator=(const ADNAManager&) = delete;
	~ADNAManager() override;

	Toshi::TClass& GetClass() const override;

	void Create(); // nothing
	void TimeUpdate(float parkTime);

	ADinoList* GetDinoList();
	Toshi::TNodeList<ADNAItem>& GetItemsQueued(); // to be sequenced
	Toshi::TNodeList<ADNAItem>& GetItemsStored();
	Toshi::TNodeList<ADNAItem>& GetMarketItems();
	bool IsQueueFull() const;
	bool IsStorageFull() const;

	bool AddStoredItem(ADNAItem* item); // false if there is no room
	bool Purchase(ADNAItem* item);      // from the market
	void Sell(ADNAItem* item);
	int GetSellValue(ADNAItem* item); // at today's price
	Toshi::TLString GetSellPriceDescription(ADNAItem* item);
	void UpdateFossilMarket(int count); // brings new things

	void Sequence(ADNAItem* item); // puts a stored one at the end of the queue
	void MoveUp(ADNAItem* item);   // in the queue
	void UpdateSequencingQueue();
	ADNAItem* GetSequenceItem() const;   // or null
	float GetSequencingProgress() const; // from 0 to 1; -1 without an item

	Toshi::TGUITextureSection* GetItemIcon(const ADNAItem* item);
	Toshi::TGUITextureSection* GetFossilIcon(ADinoConstants::DinoClassEatGroup group,
	                                         ADinoConstants::ItemScore quality);
	Toshi::TGUITextureSection* GetAmberIcon(int index);

	Toshi::TEmitter<ADNAManager, AcquisitionEvent>* GetAcquisitionEmitter();
	Toshi::TEmitter<ADNAManager, MarketUpdateEvent>* GetMarketUpdateEmitter();
	Toshi::TEmitter<ADNAManager, SequencingCompletedEvent>* GetSequencingCompletedEmitter();

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

private:
	void StartSequencing(ADNAItem* item);
	ADNAItem* ChooseNextSequencingItem();
	void StorageFullChanged(bool isFull);
	void RemoveOldestItem(Toshi::TNodeList<ADNAItem>& items);
	void RemoveMarketFossils(const ADinoInfo* dino);
	// Adds to the number of fossils sold and to the money for them.
	void SellAllFossils(Toshi::TNodeList<ADNAItem>& items, const ADinoInfo* dino, int& count, int& money);
	void SerialiseItems(ASaveData& data, Toshi::TNodeList<ADNAItem>& items, char* name);
	void DeserialiseItems(ASaveData& data, Toshi::TNodeList<ADNAItem>& items, char* name);
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TEmitter<ADNAManager, AcquisitionEvent> m_oAcquisition;
	Toshi::TEmitter<ADNAManager, MarketUpdateEvent> m_oMarketUpdate;
	Toshi::TEmitter<ADNAManager, SequencingCompletedEvent> m_oSequencingCompleted;
	ADinoList m_oDinoList;
	Toshi::TNodeList<ADNAItem> m_oQueued;
	Toshi::TNodeList<ADNAItem> m_oStored;
	Toshi::TNodeList<ADNAItem> m_oMarket;
	ADNAItem* m_pSequenceItem;
	float m_fSequenceDuration; // seconds
	float m_fSequenceEndTime;  // of park time
	int m_iMaxQueued;
	int m_iWarehouseSize;
	int m_iMarketSize;                                            // never used
	bool m_bSequenceAllStored;                                    // never set
	float m_aSellPriceModifiers[ADinoConstants::ITEM_TYPE_COUNT]; // not for fossils and amber
	Toshi::TGUITextureSection* m_aFossilIcons[ADinoConstants::DINO_CLASS_EAT_GROUP_COUNT][3]; // by quality
	Toshi::TGUITextureSection* m_aAmberIcons[3];
	Toshi::TGUITextureSection* m_pGoldIcon;
	Toshi::TGUITextureSection* m_pOpalsIcon;
	Toshi::TGUITextureSection* m_pSilverIcon;
};

JPOG_ASSERT_SIZE(ADNAManager, 0xAD4);

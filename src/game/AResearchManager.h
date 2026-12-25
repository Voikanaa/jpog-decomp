#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AFeatureInfo.h"
#include "game/AUnitManager.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TMap.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AResearchEffect;
class AResearchItem;
class AResearchRequirement;
class ASaveData;
class PPropertyValue;

// What the player can research, and the scientists who do it (SimJP.exe). An item becomes available when what it
// requires is there; items that take no time are finished then.
class AResearchManager : public Toshi::TTask
{
public:
	enum Category : int // our names, after those in the game's data
	{
		CATEGORY_UNDEFINED,
		CATEGORY_VISITORS,
		CATEGORY_VEHICLES,
		CATEGORY_GENETICS,
		CATEGORY_VACCINES,
		CATEGORY_SERUMS,
		CATEGORY_WEAPONS,
		CATEGORY_COUNT
	};
	enum ResearchStatus : int // our names
	{
		RESEARCH_NOT_AVAILABLE,
		RESEARCH_AVAILABLE,
		RESEARCH_DONE
	};
	struct NewResearchAvailableEvent
	{
	};
	struct ResearchCompletionEvent
	{
		AResearchItem* m_pCurrentItem; // always null: the item is finished already
	};
	using RequirementCreator = AResearchRequirement*(TSTDCALL*)(const PPropertyValue* value, AResearchItem* item,
	                                                            AResearchManager* manager);
	using EffectCreator = AResearchEffect*(TSTDCALL*)(const PPropertyValue* value, AResearchItem* item,
	                                                  AResearchManager* manager);

	AResearchManager();
	~AResearchManager() override;

	Toshi::TClass& GetClass() const override;

	bool Load(const char* file);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	Toshi::TNodeList<AResearchItem>& GetNotAvailableItems();
	Toshi::TNodeList<AResearchItem>& GetAvailableItems();
	Toshi::TNodeList<AResearchItem>& GetCompletedItems();
	AResearchItem* FindItemByName(const Toshi::TPCString& name) const; // null if there is none
	AResearchItem* FindItemByUID(int id) const;
	ResearchStatus GetItemStatus(const AResearchItem* item) const;

	void UpdateItems(); // looks for items that are available now
	void MakeAvailableItem(AResearchItem* item);
	void GiveItem(AResearchItem* item, bool isResearched);
	void CheatGiveAllResearch();

	void StartResearch(AResearchItem* item); // pays for it the first time
	AResearchItem* GetCurrentResearch();
	float GetCurrentProgress() const; // 0 to 1

	void SetTeamSize(int size);
	int GetTeamSize() const;
	int GetMinTeamSize() const;
	int GetMaxTeamSize() const;
	float GetResearchRate() const; // work per second

	Category FindItemCategory(const Toshi::TPCString& name) const;
	const Toshi::TPCString& GetCategoryName(Category category) const;
	const Toshi::TLString& GetCategoryHelp(Category category) const;

	// The kinds of requirements and effects, by their names in the game's data.
	void RegisterRequirement(const Toshi::TPCString& name, RequirementCreator creator);
	AResearchRequirement* CreateRequirement(const Toshi::TPCString& name, const PPropertyValue* value,
	                                        AResearchItem* item);
	void RegisterEffect(const Toshi::TPCString& name, EffectCreator creator);
	AResearchEffect* CreateEffect(const Toshi::TPCString& name, const PPropertyValue* value, AResearchItem* item);

	static bool TSTDCALL OnUnitCreation(AResearchManager* manager, AUnitManager* units,
	                                    AUnitManager::AUnitCreationEvent* event);
	static bool TSTDCALL OnFeatureChange(AResearchManager* manager, AFeatureInfo* features,
	                                     AFeatureInfo::FeatureChangeEvent* event);

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void SetResearchRate(float rate);
	AResearchItem* FindItemByName(const Toshi::TPCString& name, const Toshi::TNodeList<AResearchItem>& items) const;
	AResearchItem* FindItemByUID(int id, const Toshi::TNodeList<AResearchItem>& items) const;

public:
	bool SerialiseResearchList(ASaveData& data, const char* name, Toshi::TNodeList<AResearchItem>& items);
	bool DeserialiseResearchList(ASaveData& data, const char* name, Toshi::TNodeList<AResearchItem>& items);

private:
	friend class AResearchDialog; // listens to the emitters

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TEmitter<AResearchManager, ResearchCompletionEvent> m_oCompletionEmitter;
	Toshi::TEmitter<AResearchManager, NewResearchAvailableEvent> m_oAvailableEmitter;
	Toshi::TMap<Toshi::TPCString, RequirementCreator, Toshi::TPCString::Comparator> m_oRequirementCreators;
	Toshi::TMap<Toshi::TPCString, EffectCreator, Toshi::TPCString::Comparator> m_oEffectCreators;
	AResearchItem* m_pCurrentItem;
	float m_fCurrentStart; // park time
	float m_fCurrentCompletion;
	float m_fRate;
	int m_iMinTeamSize;
	int m_iMaxTeamSize;
	int m_iTeamSize;
	Toshi::TNodeList<AResearchItem> m_oNotAvailableItems;
	Toshi::TNodeList<AResearchItem> m_oAvailableItems;
	Toshi::TNodeList<AResearchItem> m_oCompletedItems;
	Toshi::TPCString m_aCategoryNames[CATEGORY_COUNT];
	Toshi::TLString m_aCategoryHelp[CATEGORY_COUNT];
	Toshi::TListener<AResearchManager, AUnitManager, AUnitManager::AUnitCreationEvent> m_oUnitCreationListener;
	Toshi::TListener<AResearchManager, AFeatureInfo, AFeatureInfo::FeatureChangeEvent> m_oFeatureChangeListener;
};

JPOG_ASSERT_SIZE(AResearchManager, 0x108);

#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TMap.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AAwardEffect;
class AAwardItem;
class AAwardRequirement;
class ASaveData;
class PPropertyValue;

// The awards for the player (SimJP.exe). Works like AResearchManager, but no award can be reached in the finished game:
// the lists of species in its data are empty, and the other requirements are never satisfied.
class AAwardManager : public Toshi::TTask
{
public:
	enum Category : int // our names, after those in the original
	{
		CATEGORY_UNDEFINED,
		CATEGORY_VISITORS,
		CATEGORY_DINOSAURS,
		CATEGORY_ENVIRONMENT,
		CATEGORY_COUNT
	};
	enum AwardStatus : int // our names
	{
		AWARD_AVAILABLE,
		AWARD_RECEIVED
	};
	using RequirementCreator = AAwardRequirement*(TSTDCALL*)(const PPropertyValue* value, AAwardItem* item,
	                                                         AAwardManager* manager);
	using EffectCreator = AAwardEffect*(TSTDCALL*)(const PPropertyValue* value, AAwardItem* item,
	                                               AAwardManager* manager);

	AAwardManager();
	~AAwardManager() override;

	Toshi::TClass& GetClass() const override;

	bool Load(const char* file);
	bool Serialise(ASaveData& data);
	bool SerialiseAwardList(ASaveData& data, const char* name, Toshi::TNodeList<AAwardItem>& items, int* ids);
	bool Deserialise(ASaveData& data);
	bool DeserialiseAwardList(ASaveData& data, const char* name, Toshi::TNodeList<AAwardItem>& items);

	Toshi::TNodeList<AAwardItem>& GetAvailableItems();
	Toshi::TNodeList<AAwardItem>& GetCompletedItems();
	AAwardItem* FindItemByName(const Toshi::TPCString& name) const; // null if there is none
	AAwardItem* FindItemByUID(int id) const;
	AwardStatus GetItemStatus(const AAwardItem* item) const;

	void UpdateItems(); // gives the player the awards that they have earned
	void GiveItem(AAwardItem* item);
	void CheatGiveAllAward();

	Category FindItemCategory(const Toshi::TPCString& name) const;
	const Toshi::TPCString& GetCategoryName(Category category) const;

	// The kinds of requirements and effects, by their names in the game's data.
	void RegisterRequirement(const Toshi::TPCString& name, RequirementCreator creator);
	AAwardRequirement* CreateRequirement(const Toshi::TPCString& name, const PPropertyValue* value, AAwardItem* item);
	void RegisterEffect(const Toshi::TPCString& name, EffectCreator creator);
	AAwardEffect* CreateEffect(const Toshi::TPCString& name, const PPropertyValue* value, AAwardItem* item);

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	AAwardItem* FindItemByName(const Toshi::TPCString& name, const Toshi::TNodeList<AAwardItem>& items) const;
	AAwardItem* FindItemByUID(int id, const Toshi::TNodeList<AAwardItem>& items) const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TEmitter<AAwardManager, void> m_oEmitter; // never used
	Toshi::TMap<Toshi::TPCString, RequirementCreator, Toshi::TPCString::Comparator> m_oRequirementCreators;
	Toshi::TMap<Toshi::TPCString, EffectCreator, Toshi::TPCString::Comparator> m_oEffectCreators;
	Toshi::TNodeList<AAwardItem> m_oAvailableItems;
	Toshi::TNodeList<AAwardItem> m_oCompletedItems;
	Toshi::TPCString m_aCategoryNames[CATEGORY_COUNT];
	Toshi::TListener<AAwardManager, void, void> m_oListener; // never used
};

JPOG_ASSERT_SIZE(AAwardManager, 0x94);

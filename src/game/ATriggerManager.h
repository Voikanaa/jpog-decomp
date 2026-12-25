#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/ATrigger.h"

// The triggers of the park (SimJP.exe). An index is the place in the list; the id of a trigger is the index that it got
// at first.
class ATriggerManager : public Toshi::TObject
{
public:
	ATriggerManager();
	ATriggerManager(const ATriggerManager&) = delete;
	ATriggerManager& operator=(const ATriggerManager&) = delete;
	~ATriggerManager() override; // deletes the triggers

	Toshi::TClass& GetClass() const override;

	bool OnUpdate(float time); // tells the listeners of the triggers that happen
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	int AddTrigger(ATrigger* trigger); // owns it; gives its id
	void DeleteTrigger(const int& index);
	void DeleteTrigger(const Toshi::TCString& name);
	int GetTriggerCount();
	ATrigger* GetTriggerFromIndex(const int& index); // null if there is none
	ATrigger* GetTriggerFromName(const Toshi::TCString& name);
	Toshi::TEmitter<ATrigger, ATriggerEvent>& GetTriggerEventEmitter(const int& index);
	Toshi::TEmitter<ATrigger, ATriggerEvent>& GetTriggerEventEmitter(const Toshi::TCString& name);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ATrigger* GetTriggerNodeFromIndex(const int& index);

	Toshi::TNodeList<ATrigger> m_oTriggers;
	int m_iUnused = 0;
};
JPOG_ASSERT_SIZE(ATriggerManager, 0x18);

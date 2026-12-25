#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AParkEvent.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TRandom.h"

#include <memory>
#include <vector>

// Tells the player what happens in the park (SimJP.exe): messages of the staff in folders, one for each sender. A
// number of an event is that of its description in Data/GUI/Events.ini.
class AParkEventSystem : public Toshi::TTask
{
public:
	// The messages of a sender: those of the highest priority first, and the newest of these first.
	class Folder : public Toshi::TNodeList<Folder>::TNode
	{
	public:
		Folder(int priority, int sender) : m_iPriority(priority), m_iSender(sender) {}

		int m_iPriority; // the highest of its messages
		int m_iSender;
		Toshi::TNodeList<AParkEvent> m_oEvents;
	};

	AParkEventSystem();
	~AParkEventSystem() override;

	Toshi::TClass& GetClass() const override;
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;
	void OnActivate() override;
	void OnDeactivate() override;

	bool Serialise(ASaveData& data);
	bool SerialiseFolders(ASaveData& data);
	bool SerialiseMessages(ASaveData& data, Folder* folder);
	bool Deserialise(ASaveData& data);
	bool DeserialiseFolders(ASaveData& data);
	bool DeserialiseMessages(ASaveData& data, Folder* folder);

	// Nothing uses the last three parameters.
	void AddEvent(int event, bool, unsigned int, float);
	void AddEvent(int event, const PPropertyValue& value, bool, unsigned int, float);
	void AddEvent(int event, const PPropertyValue& value, const PPropertyValue& value2, bool, unsigned int, float);
	void AddEvent(int event, const PPropertyValue& value, const PPropertyValue& value2, const PPropertyValue& value3,
	              bool, unsigned int, float);
	void AddEvent(int event, const PPropertyValue* values, int numValues, bool, unsigned int, float);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit, const PPropertyValue& value);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit, const PPropertyValue& value,
	                  const PPropertyValue& value2);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit, const PPropertyValue& value,
	                  const PPropertyValue& value2, const PPropertyValue& value3);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit, const PPropertyValue* values, int numValues);
	void AddLocationEvent(int event, const Toshi::TVector3& position);
	void AddLocationEvent(int event, const Toshi::TVector3& position, const PPropertyValue& value);
	void AddLocationEvent(int event, const Toshi::TVector3& position, const PPropertyValue& value,
	                      const PPropertyValue& value2);
	void AddLocationEvent(int event, const Toshi::TVector3& position, const PPropertyValue& value,
	                      const PPropertyValue& value2, const PPropertyValue& value3);
	void AddLocationEvent(int event, const Toshi::TVector3& position, const PPropertyValue* values, int numValues);
	void RemoveEvent(AParkEvent* event);
	void RemoveAllEvents();
	int EventNameToId(const Toshi::TPCString& name); // 0 if there is none

	// The number of the message in its folder, from 1, and how many there are.
	void FindEventIndex(AParkEvent* event, int& index, int& count);
	int CountUnreadMessages();
	int CountTotalMessages();
	static AParkEventSystem* TSTDCALL GetParkEventSystem();
	AParkEventInfo* GetParkEventInfo(int event);
	bool IsFolderSetEmpty() const; // no messages
	int GetFolderCount() const;
	Toshi::TNodeList<Folder>& GetFolders();
	void AddFolder(Folder* folder);
	void RemoveFolder(Folder* folder);

	// The removed ones get null if all messages are gone.
	Toshi::TEmitter<AParkEventSystem, AParkEvent>& GetEventAddedEmitter() { return m_oEventAdded; }
	Toshi::TEmitter<AParkEventSystem, AParkEvent>& GetEventRemovedEmitter() { return m_oEventRemoved; }
	Toshi::TEmitter<AParkEventSystem, Folder>& GetFolderAddedEmitter() { return m_oFolderAdded; }
	Toshi::TEmitter<AParkEventSystem, Folder>& GetFolderRemovedEmitter() { return m_oFolderRemoved; }

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// An event that happens later. Nothing makes one.
	class DelayedEvent : public Toshi::TObject, public Toshi::TNodeList<DelayedEvent>::TNode
	{
	public:
		~DelayedEvent() override = default;

		int m_iUnknown10;
		float m_fDelay;
		AParkEvent* m_pEvent;
		float m_fTime;
	};

	Toshi::TLString ComputeEventMessage(AParkEventInfo& info); // null if this time there is none
	void AddEvent(AParkEvent* event);
	void AddEventToFolder(AParkEvent* event, Folder* folder);
	Folder* FindMatchingFolder(AParkEvent* event);
	Folder* FindParentFolder(AParkEvent* event);
	void RemoveExpiredEvents();
	bool LoadEventInfo();
	int FindStringIndex(const Toshi::TPCString& string, Toshi::TPCString* strings, int count); // 0 if there is none
	void PlayEventSound(AParkEvent* event);
	// Remove what a new event makes out of date; the variants with a unit only messages about it.
	void ApplyFilter(AParkEventInfo* info, const PPropertyValue* values);
	void ApplyFilter(AParkEventInfo* info, const PPropertyValue* values, AParkEventFilter* filter);
	void ApplyFilter(AParkEventInfo* info, const PPropertyValue* values, Toshi::TManagedPtr<AUnitProxy> unit);
	void ApplyFilter(AParkEventInfo* info, const PPropertyValue* values, Toshi::TManagedPtr<AUnitProxy> unit,
	                 AParkEventFilter* filter);

	static float ms_fMessageLifeTime[AParkEventInfo::PRIORITY_COUNT];

	Toshi::TEmitter<AParkEventSystem, AParkEvent> m_oEventAdded;
	Toshi::TEmitter<AParkEventSystem, AParkEvent> m_oEventRemoved;
	Toshi::TEmitter<AParkEventSystem, Folder> m_oFolderAdded;
	Toshi::TEmitter<AParkEventSystem, Folder> m_oFolderRemoved;
	Toshi::TNodeList<Folder> m_oFolders;
	Toshi::TRandom m_oRandom; // not used
	float m_fExpiryCheckTime; // until the next look for old messages
	std::unique_ptr<std::vector<AParkEventInfo>> m_pEventInfo;
	Toshi::TNodeList<DelayedEvent> m_oDelayedEvents;
};

JPOG_ASSERT_SIZE(AParkEventSystem, 0x110);

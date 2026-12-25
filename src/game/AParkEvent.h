#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AGameController.h"
#include "game/AUnitProxy.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCStringPool.h"

class ASaveData;

// Which messages a new event removes: those of another event (SimJP.exe, not exported; our names).
class AParkEventFilter : public Toshi::TNodeList<AParkEventFilter>::TNode
{
public:
	explicit AParkEventFilter(int event) : m_iEvent(event), m_aMatchingValues(10, 0) {}

	int m_iEvent;
	Toshi::TArray<int> m_aMatchingValues; // those that both events must share, from 0
};

JPOG_ASSERT_SIZE(AParkEventFilter, 0x20);

// Describes one kind of event, from Data/GUI/Events.ini (SimJP.exe, not exported; the names of the members are ours).
class AParkEventInfo
{
public:
	enum Priority : int
	{
		PRIORITY_LOW,
		PRIORITY_MEDIUM,
		PRIORITY_HIGH,
		PRIORITY_COUNT
	};
	enum Sender : int
	{
		SENDER_GRANT,
		SENDER_SATTLER,
		SENDER_WU,
		SENDER_ARNOLD,
		SENDER_LUDLOW,
		SENDER_MULDOON,
		SENDER_POWERS,
		SENDER_HAMMOND,
		SENDER_8, // nothing uses these two
		SENDER_9,
		SENDER_VIRTUAL, // no message: only removes others
		SENDER_COUNT
	};
	struct Message
	{
		int count; // how often the event has to happen
		Toshi::TLString text;
	};

	Toshi::TPCString m_sName;
	int m_iId = 0;
	int m_iPriority = 0;
	int m_iSender = 0;
	Toshi::TArray<Message> m_aMessages{0, 0};
	Toshi::TArray<PPropertyValue> m_aValues{0, 0}; // in its text
	float m_fResetPeriod = 0.0f;
	const Toshi::TClass* m_pDialog = nullptr; // that the player can go to
	float m_fLifeTime = 0.0f;                 // in seconds; for ever if it isn't positive
	Toshi::TNodeList<AParkEventFilter> m_oFilters;
	int m_iCount = 0;          // how often it happened
	float m_fResetTime = 0.0f; // nothing uses it
};

JPOG_ASSERT_SIZE(AParkEventInfo, 0x54);

// A message about something that happened in the park (SimJP.exe; not exported, but the names of its functions are
// those of the subclasses).
class AParkEvent : public Toshi::TObject, public Toshi::TNodeList<AParkEvent>::TNode
{
public:
	enum ActionType : int // our names
	{
		ACTION_NONE,
		ACTION_GO_TO, // the unit, the place or the dialog
		ACTION_MOVIE
	};

	AParkEvent();
	AParkEvent(AParkEventInfo* info, const Toshi::TLString& message, float time, const PPropertyValue* values,
	           int numValues);
	~AParkEvent() override;

	Toshi::TClass& GetClass() const override;
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	virtual bool CanDoAction(ActionType& type);
	virtual void DoAction();
	virtual bool Unknown1C(); // false; nothing calls these two
	virtual void Unknown20();
	virtual bool IsInSameFolder(const AParkEvent* other) const;

	AParkEventInfo& GetInfo() const { return *m_pInfo; }
	const Toshi::TLString& GetMessageText() const { return m_sMessage; }
	Toshi::TLString GetText() const;          // with its values; our name
	float GetTime() const { return m_fTime; } // of the park
	const PPropertyValue& GetValue(int index) const { return m_pValues[index]; }
	const PPropertyValue* GetValues() const { return m_pValues; }
	int GetNumValues() const { return m_iNumValues; }
	bool IsRead() const { return m_bIsRead; }
	void SetRead(bool isRead) { m_bIsRead = isRead; }

	static Toshi::TClass m_sClass;

protected:
	AParkEventInfo* m_pInfo;
	Toshi::TLString m_sMessage;
	float m_fTime;
	PPropertyValue* m_pValues;
	int m_iNumValues;
	bool m_bIsRead;
	ActionType m_eAction;
	AGameController::MOVIE m_eMovie;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AParkEvent, 0x30);

// About a unit, which the player can go to (SimJP.exe).
class AParkEventUnit : public AParkEvent
{
public:
	AParkEventUnit();
	AParkEventUnit(AParkEventInfo* info, const Toshi::TLString& message, float time, const PPropertyValue* values,
	               int numValues, Toshi::TManagedPtr<AUnitProxy> unit);
	~AParkEventUnit() override;

	Toshi::TClass& GetClass() const override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	bool CanDoAction(ActionType& type) override;
	void DoAction() override;

	const Toshi::TManagedPtr<AUnitProxy>& GetUnit() const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
};

JPOG_ASSERT_SIZE(AParkEventUnit, 0x34);

// About a place in the park, which the camera can show (SimJP.exe).
class AParkEventLocation : public AParkEvent
{
public:
	AParkEventLocation();
	AParkEventLocation(AParkEventInfo* info, const Toshi::TLString& message, float time, const PPropertyValue* values,
	                   int numValues, Toshi::TVector3 position);
	~AParkEventLocation() override;

	Toshi::TClass& GetClass() const override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	bool CanDoAction(ActionType& type) override;
	void DoAction() override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TVector3 m_oPosition;
};

JPOG_ASSERT_SIZE(AParkEventLocation, 0x3C);

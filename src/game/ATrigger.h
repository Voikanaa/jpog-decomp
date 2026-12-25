#pragma once

#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"

class ASaveData;
class ATriggerManager;

// What the listeners of a trigger get (SimJP.exe): nothing, as the trigger itself is the emitter's owner.
class ATriggerEvent
{
public:
	ATriggerEvent() = default;
	ATriggerEvent(const ATriggerEvent&) = default;
	ATriggerEvent& operator=(const ATriggerEvent& other);
};

// Something in the park that happens when a condition is met (SimJP.exe), such as a unit that enters an area. It
// happens once, or again after a delay.
class ATrigger : public Toshi::TObject, public Toshi::TNodeList<ATrigger>::TNode
{
	friend class ATriggerManager;

public:
	ATrigger();
	explicit ATrigger(const Toshi::TCString& name);
	ATrigger(const ATrigger& other); // without the listeners and not in a list, unlike in the original
	ATrigger& operator=(const ATrigger&) = delete;
	~ATrigger() override;

	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	bool IsTriggered(); // now, rather than at some time in the past; checks the condition
	void ResetTrigger();
	void SetNeverReset(bool isNever);
	void SetResetDelay(const float& delay);

protected:
	virtual bool IsConditionMet(float time) = 0;

	int m_iId = -1;
	unsigned char m_uiFlags = 0;
	float m_fResetDelay = 5.0f;
	float m_fTimeUntilReset = 0.0f;
	bool m_bHasTriggered = false;
	bool m_bTriggerOnce = true;
	Toshi::TEmitter<ATrigger, ATriggerEvent> m_oEmitter;
	Toshi::TCString m_sName;
};
JPOG_ASSERT_SIZE(ATrigger, 0x38);

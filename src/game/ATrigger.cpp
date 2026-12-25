#include "game/ATrigger.h"

#include "game/ASaveData.h"
#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"

using Toshi::TCString;

ATriggerEvent& ATriggerEvent::operator=(const ATriggerEvent&) = default;

ATrigger::ATrigger() : m_oEmitter(this)
{
}

ATrigger::ATrigger(const TCString& name) : m_oEmitter(this), m_sName(name)
{
}

ATrigger::ATrigger(const ATrigger& other)
    : TObject(other), TNode(), m_iId(other.m_iId), m_uiFlags(other.m_uiFlags), m_fResetDelay(other.m_fResetDelay),
      m_fTimeUntilReset(other.m_fTimeUntilReset), m_bHasTriggered(other.m_bHasTriggered),
      m_bTriggerOnce(other.m_bTriggerOnce), m_oEmitter(this), m_sName(other.m_sName)
{
}

ATrigger::~ATrigger() = default;

bool ATrigger::Serialise(ASaveData& data)
{
	data.PutValue("m_iTriggerID", m_iId);
	data.PutValue("m_uiFlags", m_uiFlags);
	data.PutValue("m_fResetDelay", m_fResetDelay);
	data.PutValue("m_fTimeUntilReset", m_fTimeUntilReset);
	data.PutValue("m_bHasTriggered", m_bHasTriggered);
	data.PutValue("m_bTriggerOnce", m_bTriggerOnce);
	data.PutValue("m_sTriggerName", m_sName);
	return true;
}

bool ATrigger::Deserialise(ASaveData& data)
{
	data.GetValue("m_iTriggerID", m_iId);
	data.GetValue("m_uiFlags", m_uiFlags);
	data.GetValue("m_fResetDelay", m_fResetDelay);
	data.GetValue("m_fTimeUntilReset", m_fTimeUntilReset);
	data.GetValue("m_bHasTriggered", m_bHasTriggered);
	data.GetValue("m_bTriggerOnce", m_bTriggerOnce);
	data.GetValue("m_sTriggerName", m_sName);
	return true;
}

bool ATrigger::IsTriggered()
{
	const float time = jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	if (m_bHasTriggered && !m_bTriggerOnce)
	{
		m_fTimeUntilReset -= time;
		if (m_fTimeUntilReset <= 0.0f)
			m_bHasTriggered = false;
	}
	if (m_bHasTriggered || !IsConditionMet(time))
		return false;
	m_bHasTriggered = true;
	m_fTimeUntilReset = m_fResetDelay;
	return true;
}

void ATrigger::ResetTrigger()
{
	m_bHasTriggered = false;
}

void ATrigger::SetNeverReset(bool isNever)
{
	m_bTriggerOnce = isNever;
}

void ATrigger::SetResetDelay(const float& delay)
{
	m_fResetDelay = delay;
}

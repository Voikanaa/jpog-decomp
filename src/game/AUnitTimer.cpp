#include "game/AUnitTimer.h"

#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/time/THPTimer.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitTimer, TObject)
JPOG_DEFINE_CLASS(AUnitTimers, TObject)

namespace
{

float Now()
{
	return jpog::GetGameKernel()->GetSystemTimer()->GetCurrent();
}

} // namespace

// The original leaves the start unset.
AUnitTimer::AUnitTimer() : m_fLife(0.0f), m_fStart(0.0f)
{
}

AUnitTimer::AUnitTimer(const AUnitTimer& other) = default;
AUnitTimer::~AUnitTimer() = default;

AUnitTimer& AUnitTimer::operator=(const AUnitTimer& other)
{
	m_fLife = other.m_fLife;
	m_fStart = other.m_fStart;
	return *this;
}

void AUnitTimer::SetTimer(const float& life)
{
	m_fLife = life;
	m_fStart = Now();
}

bool AUnitTimer::IsTimerUp()
{
	return Now() - m_fStart > m_fLife;
}

float AUnitTimer::GetTimerLife()
{
	return m_fLife;
}

float AUnitTimer::GetTimerStart()
{
	return m_fStart;
}

AUnitTimers::AUnitTimers() = default;

AUnitTimers::AUnitTimers(const AUnitTimer&)
{
}

AUnitTimers::AUnitTimers(const AUnitTimers& other) = default;
AUnitTimers::~AUnitTimers() = default;

void AUnitTimers::CreateTimer(const int& index, const float& life)
{
	SetTimer(index, life);
}

void AUnitTimers::SetTimer(const int& index, const float& life)
{
	if (index < TIMER_COUNT)
		m_aTimers[index].SetTimer(life);
}

bool AUnitTimers::IsTimerUp(const int& index)
{
	return index < TIMER_COUNT ? m_aTimers[index].IsTimerUp() : true;
}

float AUnitTimers::GetTimerLife(const int& index)
{
	return index < TIMER_COUNT ? m_aTimers[index].GetTimerLife() : 0.0f;
}

float AUnitTimers::GetTimerStart(const int& index)
{
	return index < TIMER_COUNT ? m_aTimers[index].GetTimerStart() : 0.0f;
}

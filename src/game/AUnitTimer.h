#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"

// Runs out some seconds after it was set (SimJP.exe).
class AUnitTimer : public Toshi::TObject
{
public:
	AUnitTimer();
	AUnitTimer(const AUnitTimer& other);
	AUnitTimer& operator=(const AUnitTimer& other);
	~AUnitTimer() override;

	Toshi::TClass& GetClass() const override;

	void SetTimer(const float& life);
	bool IsTimerUp();
	float GetTimerLife();
	float GetTimerStart(); // in the system timer's seconds

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fLife;
	float m_fStart;
};

// Ten timers. Timers with other numbers don't exist: they are always up.
class AUnitTimers : public Toshi::TObject
{
public:
	AUnitTimers();
	// Doesn't use the timer, as in the original.
	explicit AUnitTimers(const AUnitTimer& timer);
	AUnitTimers(const AUnitTimers& other);
	~AUnitTimers() override;

	Toshi::TClass& GetClass() const override;

	void CreateTimer(const int& index, const float& life); // the same as SetTimer
	void SetTimer(const int& index, const float& life);
	bool IsTimerUp(const int& index);
	float GetTimerLife(const int& index);
	float GetTimerStart(const int& index);

	static Toshi::TClass m_sClass;

private:
	static constexpr int TIMER_COUNT = 10; // our name

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AUnitTimer m_aTimers[TIMER_COUNT];
};

JPOG_ASSERT_SIZE(AUnitTimer, 0xC);
JPOG_ASSERT_SIZE(AUnitTimers, 0x7C);

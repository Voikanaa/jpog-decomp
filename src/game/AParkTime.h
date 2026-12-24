#pragma once

#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"

class ASaveData;

// The park's clock and calendar (SimJP.exe). A game month takes five minutes. All times are in real seconds.
class AParkTime : public Toshi::TObject
{
public:
	// Thrown at every new month, and at the start.
	class CalendarEvent
	{
	public:
		CalendarEvent(int month, int year);
		CalendarEvent& operator=(const CalendarEvent& other);

		int GetMonth(); // from 0
		int GetYear();

	private:
		int m_iMonth;
		int m_iYear;
	};

	AParkTime();
	~AParkTime() override;

	Toshi::TClass& GetClass() const override;

	Toshi::TEmitter<AParkTime, CalendarEvent>& GetCalendarEmitter();
	bool IsNewQuarterSecond();
	bool IsNewSecond();
	bool IsNewMonth();
	unsigned int GetCalanderMonth() const;
	unsigned int GetCalanderYear() const;
	float GetTotalParkTime() const;
	float GetOpenParkTime() const;
	void Create();
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	void IncrementTime(float time, bool isOpen);
	void ConvertTimeToDate(float time, int& month, unsigned int& year);
	float GetTotalGameYears() const;
	float GetTotalGameMonths() const;
	float GetTotalGameWeeks() const;
	float GetTotalGameDays() const;

	static Toshi::TClass m_sClass;

private:
	void UpdateCalander();
	static const unsigned int m_cuiStartYear;
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fOpenParkTime;
	float m_fTotalParkTime;
	unsigned int m_uiCurrentGameYear;
	unsigned int m_uiCurrentGameMonth;
	float m_fNextMonthTime; // total time at which the month ends
	bool m_bNewMonth;       // whether the last update began a month
	float m_fSecondTime;
	float m_fQuarterSecondTime; // not correct, see IncrementTime
	Toshi::TEmitter<AParkTime, CalendarEvent> m_oCalendarEvent;
};

JPOG_ASSERT_SIZE(AParkTime, 0x30);

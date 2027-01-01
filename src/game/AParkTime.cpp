#include "game/AParkTime.h"

#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TEmitter;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AParkTime, TObject)

const unsigned int AParkTime::m_cuiStartYear = 2000;

AParkTime::CalendarEvent::CalendarEvent(int month, int year) : m_iMonth(month), m_iYear(year)
{
}

AParkTime::CalendarEvent& AParkTime::CalendarEvent::operator=(const CalendarEvent& other)
{
	m_iMonth = other.m_iMonth;
	m_iYear = other.m_iYear;
	return *this;
}

int AParkTime::CalendarEvent::GetYear()
{
	return m_iYear;
}

int AParkTime::CalendarEvent::GetMonth()
{
	return m_iMonth;
}

AParkTime::AParkTime()
    : m_fOpenParkTime(0.0f), m_fTotalParkTime(0.0f), m_uiCurrentGameYear(m_cuiStartYear), m_uiCurrentGameMonth(0),
      m_fNextMonthTime(AParkManager::GAMEMONTHS_TO_ACTUALSECONDS), m_bNewMonth(false), m_fSecondTime(0.0f),
      m_fQuarterSecondTime(0.0f), m_oCalendarEvent(this)
{
}

AParkTime::~AParkTime() = default;

TEmitter<AParkTime, AParkTime::CalendarEvent>& AParkTime::GetCalendarEmitter()
{
	return m_oCalendarEvent;
}

bool AParkTime::IsNewQuarterSecond()
{
	return m_fQuarterSecondTime >= 0.25f;
}

bool AParkTime::IsNewSecond()
{
	return m_fSecondTime >= 1.0f;
}

bool AParkTime::IsNewMonth()
{
	return m_bNewMonth;
}

unsigned int AParkTime::GetCalanderMonth() const
{
	return m_uiCurrentGameMonth;
}

unsigned int AParkTime::GetCalanderYear() const
{
	return m_uiCurrentGameYear;
}

float AParkTime::GetTotalParkTime() const
{
	return m_fTotalParkTime;
}

float AParkTime::GetOpenParkTime() const
{
	return m_fOpenParkTime;
}

void AParkTime::Create()
{
	CalendarEvent event(static_cast<int>(m_uiCurrentGameMonth), static_cast<int>(m_uiCurrentGameYear));
	m_oCalendarEvent.Throw(&event);
}

bool AParkTime::Serialise(ASaveData& data)
{
	// A mission begins at the start of the calendar.
	const bool isMission = AParkManager::GetParkManager()->SaveAsMission();
	data.PutValue("OpenParkTime", m_fOpenParkTime);
	data.PutValue("TotalParkTime", m_fTotalParkTime);
	data.PutValue("CurrentGameYear", isMission ? m_cuiStartYear : m_uiCurrentGameYear);
	data.PutValue("CurrentGameMonth", isMission ? 0U : m_uiCurrentGameMonth);
	data.PutValue("CalMonthChange",
	              isMission ? m_fTotalParkTime + AParkManager::GAMEMONTHS_TO_ACTUALSECONDS : m_fNextMonthTime);
	data.PutValue("NewMonth", isMission ? false : m_bNewMonth);
	data.PutValue("SecondTime", m_fSecondTime);
	return true;
}

bool AParkTime::Deserialise(ASaveData& data)
{
	data.GetValue("OpenParkTime", m_fOpenParkTime);
	data.GetValue("TotalParkTime", m_fTotalParkTime);
	data.GetValue("CurrentGameYear", m_uiCurrentGameYear);
	data.GetValue("CurrentGameMonth", m_uiCurrentGameMonth);
	data.GetValue("CalMonthChange", m_fNextMonthTime);
	data.GetValue("NewMonth", m_bNewMonth);
	data.GetValue("SecondTime", m_fSecondTime);

	m_fQuarterSecondTime = m_fSecondTime;
	while (m_fQuarterSecondTime > 0.25f)
		m_fQuarterSecondTime -= 0.25f;
	Create();
	return true;
}

void AParkTime::IncrementTime(float time, bool isOpen)
{
	m_fTotalParkTime += time;
	if (isOpen)
		m_fOpenParkTime += time;

	if (m_fSecondTime >= 1.0f)
		m_fSecondTime -= 1.0f;
	m_fSecondTime += time;

	// Quirk `time-quarter-second`: the original adds a quarter of a second, not the time: IsNewQuarterSecond is true
	// after every update.
	if (m_fQuarterSecondTime >= 0.25f)
		m_fQuarterSecondTime -= 0.25f;
	m_fQuarterSecondTime += 0.25f;

	m_bNewMonth = m_fNextMonthTime < m_fTotalParkTime;
	if (m_bNewMonth)
		UpdateCalander();
}

void AParkTime::ConvertTimeToDate(float time, int& month, unsigned int& year)
{
	year = static_cast<unsigned int>(time / AParkManager::GAMEYEARS_TO_ACTUALSECONDS);
	const auto yearTime =
	    static_cast<float>(time - static_cast<double>(year) * AParkManager::GAMEYEARS_TO_ACTUALSECONDS);
	month = static_cast<int>(yearTime / AParkManager::GAMEMONTHS_TO_ACTUALSECONDS);
	year += m_cuiStartYear;
}

void AParkTime::UpdateCalander()
{
	if (++m_uiCurrentGameMonth == 12)
	{
		m_uiCurrentGameMonth = 0;
		++m_uiCurrentGameYear;
	}
	m_fNextMonthTime = m_fTotalParkTime + AParkManager::GAMEMONTHS_TO_ACTUALSECONDS;
	Create();
}

float AParkTime::GetTotalGameYears() const
{
	return m_fTotalParkTime * AParkManager::OO_GAMEYEARS_TO_ACTUALSECONDS;
}

float AParkTime::GetTotalGameMonths() const
{
	return m_fTotalParkTime * AParkManager::OO_GAMEMONTHS_TO_ACTUALSECONDS;
}

float AParkTime::GetTotalGameWeeks() const
{
	return m_fTotalParkTime * AParkManager::OO_GAMEWEEKS_TO_ACTUALSECONDS;
}

float AParkTime::GetTotalGameDays() const
{
	return m_fTotalParkTime * AParkManager::OO_GAMEDAYS_TO_ACTUALSECONDS;
}

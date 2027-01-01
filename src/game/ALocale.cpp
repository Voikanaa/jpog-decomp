#include "game/ALocale.h"

#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

using Toshi::TCString;
using Toshi::TLString;
using Toshi::TPCString;
using Toshi::TWString;

namespace ALocale
{

namespace
{

// Numbers of texts (Data/GUI/Locales).
enum TextID : int
{
	TEXT_DAYS = 0x1C06,
	TEXT_MONTHS,
	TEXT_ONE_DAY,
	TEXT_ONE_MONTH,
	TEXT_ONE_WEEK,
	TEXT_ONE_YEAR,
	TEXT_WEEKS,
	TEXT_YEARS,
	TEXT_NEGATIVE_MONEY,
	TEXT_POSITIVE_MONEY,
	TEXT_THOUSANDS_SEPARATOR,
	TEXT_TEMPERATURE, // one per system of measurement
	TEXT_MONTHS_LONG = 0x1C13,
	TEXT_MONTHS_SHORT = 0x1C1F,
	// Three units per system of measurement, from the smallest. Each has an abbreviation, the names of several and of
	// one, and its length in metres.
	TEXT_UNITS = 0x1C3C,
};

constexpr int NUM_UNITS = 3;
constexpr int TEXTS_PER_UNIT = 4;

// How many real seconds these take in the game (AParkManager).
constexpr float SECONDS_PER_DAY = 10.0f;
constexpr float SECONDS_PER_WEEK = 75.0f;
constexpr float SECONDS_PER_MONTH = 300.0f;
constexpr float SECONDS_PER_YEAR = 3600.0f;

const char* const SYSTEM_NAMES[] = {"metric", "imperial"};

MeasurementSystem s_eMeasurementSystem = MeasurementSystem_Metric;

TLString GetText(int id)
{
	return Toshi::TSystem::GetLocale()->Get(id);
}

const unsigned short* GetCharacters(const TLString& text)
{
	return text.GetLocalisedString().GetString(0);
}

template <class... Arguments> void Format(TWString& text, const char* format, Arguments... arguments)
{
	text.Format(TWString(format).GetString(0), arguments...);
}

// Makes a temporary string with what a function writes.
template <class Function> TLString MakeText(Function write)
{
	TWString text;
	write(text);
	return Toshi::TSystem::GetLocale()->GetTemporary(text);
}

struct Distance
{
	TLString abbreviation;
	TLString several;
	TLString one;
	float value;
};

// The original reads the units once when the GUI starts, and only knows metres before that.
Distance ConvertDistance(float metres)
{
	int text = TEXT_UNITS + (s_eMeasurementSystem * NUM_UNITS + NUM_UNITS - 1) * TEXTS_PER_UNIT;
	float value = 0.0f;
	for (int i = 0; i < NUM_UNITS; ++i)
	{
		if (i > 0)
			text -= TEXTS_PER_UNIT;
		const TCString length(GetCharacters(GetText(text + 3)));
		float metresPerUnit = std::strtof(length.GetString(0), nullptr);
		if (metresPerUnit == 0.0f) // not a number
			metresPerUnit = 1.0f;
		const float unitsPerMetre = 1.0f / metresPerUnit;
		value = unitsPerMetre * metres;
		if (value >= 2.0f)
			break;
	}
	return {GetText(text), GetText(text + 1), GetText(text + 2), value};
}

// "%$" or "%#" in a format, replaced by a value.
void Replace(TWString& result, const TWString& format, int position, const TLString& value)
{
	result = format.Mid(0, position).GetString(0);
	result.Concat(value.GetLocalisedString(), -1);
	result.Concat(format.Mid(position + 2, format.Length() - position - 2), -1);
}

template <class Value> TLString FormatMagic(const TWString& format, Value value)
{
	return MakeText(
	    [&](TWString& text)
	    {
		    const int money = format.Find(TWString("%$").GetString(0), 0);
		    const int time = format.Find(TWString("%#").GetString(0), 0);
		    if (money >= 0)
			    Replace(text, format, money, FormatMoney(static_cast<int>(value)));
		    else if (time >= 0)
			    Replace(text, format, time, FormatTime(static_cast<float>(value)));
		    else
			    text.Format(format.GetString(0), value);
	    });
}

bool IsDigit(int character)
{
	return character >= '0' && character <= '9';
}

// The value a digit stands for, or null: "1" is the first one. The original doesn't check whether it exists.
const PPropertyValue* FindValue(int digit, int count, const PPropertyValue* values)
{
	const int index = digit - '1';
	return index >= 0 && index < count ? &values[index] : nullptr;
}

void AppendValue(TWString& result, const PPropertyValue* value, const TCString& format)
{
	if (value == nullptr)
		return;
	TWString text;
	FormatValue(*value, format, text);
	result.Concat(text, -1);
}

// What is between the brackets of "%{...}".
void AppendTag(TWString& result, const TWString& tag, int count, const PPropertyValue* values)
{
	constexpr int MAX_PARTS = 4; // the original doesn't check it
	TWString parts[MAX_PARTS];
	int numParts = 0;
	for (int start = 0; start <= tag.Length() && numParts < MAX_PARTS; ++numParts)
	{
		int end = start < tag.Length() ? tag.Find(':', start) : -1;
		if (end < 0)
			end = tag.Length();
		if (end > start)
			parts[numParts].Copy(tag.GetString(start), end - start);
		start = end + 1;
	}

	const TCString name(parts[0]);
	if (name == "command")
	{
		result.Concat(TWString("("), -1);
		const TPCString command = Toshi::TSystem::GetCStringPool()->Get(TCString(parts[1]));
		result.Concat(jpog::GetCommandKeyName(command).GetLocalisedString(), -1);
		result.Concat(TWString(")"), -1);
		return;
	}
	if (name.Length() != 1 || !IsDigit(name[0]))
		return;
	const PPropertyValue* value = FindValue(name[0], count, values);
	if (numParts == 2)
		AppendValue(result, value, TCString(parts[1]));
	else if (numParts == 3 && value != nullptr)
		result.Concat(parts[value->GetInteger() == 1 ? 1 : 2], -1);
}

} // namespace

MeasurementSystem TSTDCALL GetMeasurementSystem()
{
	return s_eMeasurementSystem;
}

void TSTDCALL SetMeasurementSystem(MeasurementSystem system)
{
	s_eMeasurementSystem = system;
}

TPCString TSTDCALL GetMeasurementSystemName(MeasurementSystem system)
{
	return Toshi::TSystem::GetCStringPool()->Get(SYSTEM_NAMES[system]);
}

MeasurementSystem TSTDCALL FindMeasurementSystem(const TPCString& name)
{
	for (const MeasurementSystem system : {MeasurementSystem_Metric, MeasurementSystem_Imperial})
	{
		if (name == GetMeasurementSystemName(system))
			return system;
	}
	return MeasurementSystem_Unknown;
}

void TSTDCALL FormatDistance(float metres, TWString& text)
{
	const Distance distance = ConvertDistance(metres);
	Format(text, "%.2f %s", static_cast<double>(distance.value), GetCharacters(distance.abbreviation));
}

TLString TSTDCALL FormatDistance(float metres)
{
	return MakeText([metres](TWString& text) { FormatDistance(metres, text); });
}

void TSTDCALL FormatDistanceLong(float metres, TWString& text)
{
	const Distance distance = ConvertDistance(metres);
	const int value = static_cast<int>(std::lrint(static_cast<double>(distance.value)));
	if (value == 0 || value == 1) // quirk `locale-zero`: 0 becomes 1
		Format(text, "1 %s", GetCharacters(distance.one));
	else
		Format(text, "%d %s", value, GetCharacters(distance.several));
}

TLString TSTDCALL FormatDistanceLong(float metres)
{
	return MakeText([metres](TWString& text) { FormatDistanceLong(metres, text); });
}

void TSTDCALL FormatTemperature(float celsius, TWString& text)
{
	const float value = s_eMeasurementSystem == MeasurementSystem_Imperial ? celsius * 1.8f + 32.0f : celsius;
	const TLString format = GetText(TEXT_TEMPERATURE + int{s_eMeasurementSystem});
	text.Format(GetCharacters(format), static_cast<double>(value));
}

TLString TSTDCALL FormatTemperature(float celsius)
{
	return MakeText([celsius](TWString& text) { FormatTemperature(celsius, text); });
}

void TSTDCALL FormatMoney(int money, TWString& text)
{
	const TLString signText = GetText(money < 0 ? TEXT_NEGATIVE_MONEY : TEXT_POSITIVE_MONEY);
	const TLString separatorText = GetText(TEXT_THOUSANDS_SEPARATOR);
	const unsigned short* sign = GetCharacters(signText);
	const unsigned short* separator = GetCharacters(separatorText);
	const unsigned int amount = money < 0 ? 0u - static_cast<unsigned int>(money) : static_cast<unsigned int>(money);
	const unsigned int ones = amount % 1000;
	const unsigned int thousands = amount / 1000 % 1000;
	const unsigned int millions = amount / 1000000 % 1000;
	const unsigned int billions = amount / 1000000000;
	if (billions > 0)
		Format(text, "%s%d%s%03d%s%03d%s%03d", sign, billions, separator, millions, separator, thousands, separator,
		       ones);
	else if (millions > 0)
		Format(text, "%s%d%s%03d%s%03d", sign, millions, separator, thousands, separator, ones);
	else if (thousands > 0)
		Format(text, "%s%d%s%03d", sign, thousands, separator, ones);
	else
		Format(text, "%s%d", sign, ones);
}

TLString TSTDCALL FormatMoney(int money)
{
	return MakeText([money](TWString& text) { FormatMoney(money, text); });
}

void TSTDCALL FormatDate(Toshi::TDateTime& date, TWString& text)
{
	const TLString month = GetMonthNameShort(std::min<int>(date.m_ucMonth, 11));
	Format(text, "%d %s %d %d:%02d:%02d", int{date.m_ucDay}, GetCharacters(month), int{date.m_usYear},
	       int{date.m_ucHour}, int{date.m_ucMinute}, int{date.m_ucSecond});
}

TLString TSTDCALL FormatDate(Toshi::TDateTime& date)
{
	return MakeText([&date](TWString& text) { FormatDate(date, text); });
}

void TSTDCALL FormatTime(float seconds, TWString& text)
{
	struct Unit
	{
		float seconds;
		int one;
		int several;
	};
	static constexpr Unit UNITS[] = {
	    {SECONDS_PER_YEAR, TEXT_ONE_YEAR, TEXT_YEARS},
	    {SECONDS_PER_MONTH, TEXT_ONE_MONTH, TEXT_MONTHS},
	    {SECONDS_PER_WEEK, TEXT_ONE_WEEK, TEXT_WEEKS},
	    {SECONDS_PER_DAY, TEXT_ONE_DAY, TEXT_DAYS},
	};
	if (seconds < 0.0f)
		seconds = -seconds;
	const Unit* unit = std::begin(UNITS);
	while (unit != std::end(UNITS) - 1 && seconds < unit->seconds)
		++unit;
	int count = static_cast<int>(seconds / unit->seconds);
	if (count == 0 && !(seconds < Toshi::TMath::FLOATEPSILON))
		count = 1; // less than a day
	if (count == 1)
		text = GetCharacters(GetText(unit->one));
	else
		text.Format(GetCharacters(GetText(unit->several)), count);
}

TLString TSTDCALL FormatTime(float seconds)
{
	return MakeText([seconds](TWString& text) { FormatTime(seconds, text); });
}

TLString TSTDCALL GetMonthNameLong(int month)
{
	return GetText(TEXT_MONTHS_LONG + month);
}

TLString TSTDCALL GetMonthNameShort(int month)
{
	return GetText(TEXT_MONTHS_SHORT + month);
}

TLString TSTDCALL MagicFormat(TWString& format, int value)
{
	return FormatMagic(format, value);
}

TLString TSTDCALL MagicFormat(TWString& format, float value)
{
	return FormatMagic(format, static_cast<double>(value));
}

TLString TSTDCALL FormatTags(const TLString& text)
{
	return FormatTags(text, 0, nullptr);
}

TLString TSTDCALL FormatTags(const TLString& text, const PPropertyValue& value)
{
	PPropertyValue values[] = {value};
	return FormatTags(text, 1, values);
}

TLString TSTDCALL FormatTags(const TLString& text, const PPropertyValue& value1, const PPropertyValue& value2)
{
	PPropertyValue values[] = {value1, value2};
	return FormatTags(text, 2, values);
}

TLString TSTDCALL FormatTags(const TLString& text, const PPropertyValue& value1, const PPropertyValue& value2,
                             const PPropertyValue& value3)
{
	PPropertyValue values[] = {value1, value2, value3};
	return FormatTags(text, 3, values);
}

TLString TSTDCALL FormatTags(int textID)
{
	return FormatTags(GetText(textID));
}

TLString TSTDCALL FormatTags(int textID, const PPropertyValue& value)
{
	return FormatTags(GetText(textID), value);
}

TLString TSTDCALL FormatTags(int textID, const PPropertyValue& value1, const PPropertyValue& value2)
{
	return FormatTags(GetText(textID), value1, value2);
}

TLString TSTDCALL FormatTags(int textID, const PPropertyValue& value1, const PPropertyValue& value2,
                             const PPropertyValue& value3)
{
	return FormatTags(GetText(textID), value1, value2, value3);
}

TLString TSTDCALL FormatTags(const TLString& text, int count, PPropertyValue* values)
{
	const TWString& source = text.GetLocalisedString();
	const int length = source.Length();
	return MakeText(
	    [&](TWString& result)
	    {
		    int position = 0;
		    while (position < length)
		    {
			    const int percent = source.Find('%', position);
			    const int end = percent < 0 ? length : percent;
			    if (end > position)
				    result.Concat(source.GetString(position), end - position);
			    if (percent < 0)
				    break;
			    position = percent + 1;
			    const int kind = position < length ? source[position] : 0;
			    const int bracket = kind == '{' ? source.Find('}', position) : -1;
			    if (bracket >= 0)
			    {
				    AppendTag(result, source.Mid(position + 1, bracket - position - 1), count, values);
				    position = bracket + 1;
			    }
			    else if (IsDigit(kind))
			    {
				    AppendValue(result, FindValue(kind, count, values), TCString());
				    ++position;
			    }
			    else
			    {
				    result.Concat(TWString("%"), -1);
				    if (kind == '%')
					    ++position;
			    }
		    }
	    });
}

void TSTDCALL FormatValue(const PPropertyValue& value, const TCString& format, TWString& text)
{
	const Toshi::TClass* type = value.GetType();
	const bool isMoney = format == "$";
	const bool isTime = format == "#";
	if (type == PPropertyValue::TYPE_INT || type == PPropertyValue::TYPE_UINT32)
	{
		if (isMoney)
			FormatMoney(value.GetInteger(), text);
		else if (isTime)
			text = "*ERROR*";
		else
			Format(text, "%d", value.GetInteger());
	}
	else if (type == PPropertyValue::TYPE_FLOAT)
	{
		if (isTime)
			FormatTime(value.GetFloat(), text);
		else if (isMoney)
			FormatMoney(static_cast<int>(value.GetFloat()), text);
		else
			Format(text, "%f", static_cast<double>(value.GetFloat()));
	}
	else if (type == PPropertyValue::TYPE_TLSTRING)
	{
		text.Copy(GetCharacters(value.GetTLString()), -1);
	}
	else if (type == PPropertyValue::TYPE_TPWSTRING)
	{
		text.Copy(value.GetTPWString()->GetString(0), -1);
	}
	else
	{
		text = "*ERROR*";
	}
}

} // namespace ALocale

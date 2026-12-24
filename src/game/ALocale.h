#pragma once

#include "common/abi.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCStringPool.h"

class PPropertyValue;

namespace Toshi
{
struct TDateTime;
class TWString;
} // namespace Toshi

// Numbers, dates and texts in the player's language and system of measurement (SimJP.exe). The functions that return a
// TLString make a temporary one.
namespace ALocale
{

enum MeasurementSystem : int
{
	MeasurementSystem_Metric,
	MeasurementSystem_Imperial,
	MeasurementSystem_Unknown = -1 // our name
};

MeasurementSystem TSTDCALL GetMeasurementSystem();
void TSTDCALL SetMeasurementSystem(MeasurementSystem system);
Toshi::TPCString TSTDCALL GetMeasurementSystemName(MeasurementSystem system); // "metric" or "imperial"
MeasurementSystem TSTDCALL FindMeasurementSystem(const Toshi::TPCString& name);

// Metres, in the largest unit that there are at least two of: "2.50 km", or in whole numbers "3 kilometers".
void TSTDCALL FormatDistance(float metres, Toshi::TWString& text);
Toshi::TLString TSTDCALL FormatDistance(float metres);
void TSTDCALL FormatDistanceLong(float metres, Toshi::TWString& text);
Toshi::TLString TSTDCALL FormatDistanceLong(float metres);

void TSTDCALL FormatTemperature(float celsius, Toshi::TWString& text);
Toshi::TLString TSTDCALL FormatTemperature(float celsius);

void TSTDCALL FormatMoney(int money, Toshi::TWString& text); // "-$1,234"
Toshi::TLString TSTDCALL FormatMoney(int money);

void TSTDCALL FormatDate(Toshi::TDateTime& date, Toshi::TWString& text); // "24 Dec 2003 18:05:09"
Toshi::TLString TSTDCALL FormatDate(Toshi::TDateTime& date);

// Real seconds as days, weeks, months or years of the game, whatever fits best, rounded down. The sign is left out.
void TSTDCALL FormatTime(float seconds, Toshi::TWString& text);
Toshi::TLString TSTDCALL FormatTime(float seconds);

Toshi::TLString TSTDCALL GetMonthNameLong(int month); // from 0
Toshi::TLString TSTDCALL GetMonthNameShort(int month);

// The first "%$" in the format becomes the value as money, or else the first "%#" the value as a time. Without either,
// the format is like that of printf.
Toshi::TLString TSTDCALL MagicFormat(Toshi::TWString& format, int value);
Toshi::TLString TSTDCALL MagicFormat(Toshi::TWString& format, float value);

// Replaces the tags in a text, which can be given by its number:
//   %1            the first value
//   %{1:$}        the first value as money, or with # as a time (only floating point numbers)
//   %{1:day:days} the first text if the first value is 1, else the second
//   %{command:X}  the key for a command, in brackets
//   %%            a percent sign
Toshi::TLString TSTDCALL FormatTags(const Toshi::TLString& text);
Toshi::TLString TSTDCALL FormatTags(const Toshi::TLString& text, const PPropertyValue& value);
Toshi::TLString TSTDCALL FormatTags(const Toshi::TLString& text, const PPropertyValue& value1,
                                    const PPropertyValue& value2);
Toshi::TLString TSTDCALL FormatTags(const Toshi::TLString& text, const PPropertyValue& value1,
                                    const PPropertyValue& value2, const PPropertyValue& value3);
Toshi::TLString TSTDCALL FormatTags(const Toshi::TLString& text, int count, PPropertyValue* values);
Toshi::TLString TSTDCALL FormatTags(int textID);
Toshi::TLString TSTDCALL FormatTags(int textID, const PPropertyValue& value);
Toshi::TLString TSTDCALL FormatTags(int textID, const PPropertyValue& value1, const PPropertyValue& value2);
Toshi::TLString TSTDCALL FormatTags(int textID, const PPropertyValue& value1, const PPropertyValue& value2,
                                    const PPropertyValue& value3);
// One value: `format` is "$", "#" or anything else for a plain number. "*ERROR*" if the value has no such format.
void TSTDCALL FormatValue(const PPropertyValue& value, const Toshi::TCString& format, Toshi::TWString& text);

} // namespace ALocale

#pragma once

#include "common/abi.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

// Values in strings of the unit files, all from SimJP.exe.

// Ends the first word of the text, and gives what comes after it. False if there are no words.
bool TSTDCALL BreakWhitespacedString(char* const text, char*& rest);
// The text between the first two quotation marks. False if there aren't two.
bool TSTDCALL GetQuotedString(const char* const text, char* quoted);
// "x y z". It changes the text. The vector stays the same if it returns false.
bool TSTDCALL ConvertWhitespacedStringToVector3(char* text, Toshi::TVector3& vector);

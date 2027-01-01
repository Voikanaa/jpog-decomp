#include "game/StringParsing.h"

#include "toshi/kernel/math/TVector3.h"

#include <cstdlib>
#include <cstring>

namespace
{

constexpr const char* WHITESPACE = " \r\n"; // not tabs

} // namespace

bool TSTDCALL BreakWhitespacedString(char* const text, char*& rest)
{
	if (text == nullptr || *text == '\0')
		return false;
	char* word = text + std::strspn(text, WHITESPACE);
	char* end = word + std::strcspn(word, WHITESPACE);
	rest = end;
	if (*end != '\0')
	{
		*end = '\0';
		++rest;
	}
	return end != word;
}

bool TSTDCALL GetQuotedString(const char* const text, char* quoted)
{
	const char* start = std::strchr(text, '"');
	const char* end = start != nullptr ? std::strchr(start + 1, '"') : nullptr;
	if (end == nullptr)
		return false;
	const auto length = static_cast<std::size_t>(end - start - 1);
	std::memcpy(quoted, start + 1, length);
	quoted[length] = '\0';
	return true;
}

bool TSTDCALL ConvertWhitespacedStringToVector3(char* text, Toshi::TVector3& vector)
{
	float values[3];
	for (float& value : values)
	{
		char* rest = nullptr;
		if (!BreakWhitespacedString(text, rest))
			return false;
		value = static_cast<float>(std::atof(text));
		text = rest;
	}
	vector.Set(values);
	return true;
}

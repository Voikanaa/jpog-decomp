#include "game/StringParsing.h"
#include "toshi/kernel/math/TVector3.h"

#include <doctest/doctest.h>
#include <string>

TEST_CASE("BreakWhitespacedString")
{
	std::string text = "one \r\ntwo ";
	char* rest = nullptr;
	REQUIRE(BreakWhitespacedString(text.data(), rest));
	CHECK(std::string(text.c_str()) == "one");
	CHECK(std::string(rest) == "\r\ntwo ");
	char* second = rest;
	REQUIRE(BreakWhitespacedString(second, rest));
	CHECK(std::string(second) == "\r\ntwo"); // the space before a word stays
	CHECK(*rest == '\0');
	CHECK_FALSE(BreakWhitespacedString(rest, rest));
	CHECK_FALSE(BreakWhitespacedString(nullptr, rest));
	std::string spaces = "  ";
	CHECK_FALSE(BreakWhitespacedString(spaces.data(), rest));
	CHECK(rest == spaces.data() + 2);
}

TEST_CASE("GetQuotedString")
{
	char quoted[16] = "old";
	CHECK_FALSE(GetQuotedString("", quoted));
	CHECK_FALSE(GetQuotedString("a \"b", quoted));
	CHECK(std::string(quoted) == "old");
	CHECK(GetQuotedString("a \"b c\" \"d\"", quoted));
	CHECK(std::string(quoted) == "b c");
	CHECK(GetQuotedString("\"\"", quoted));
	CHECK(quoted[0] == '\0');
}

TEST_CASE("ConvertWhitespacedStringToVector3")
{
	Toshi::TVector3 vector(7.0f, 8.0f, 9.0f);
	std::string tooShort = "1 2";
	CHECK_FALSE(ConvertWhitespacedStringToVector3(tooShort.data(), vector));
	CHECK(vector == Toshi::TVector3(7.0f, 8.0f, 9.0f));
	std::string text = " 1 -2.5  3 4";
	CHECK(ConvertWhitespacedStringToVector3(text.data(), vector));
	CHECK(vector == Toshi::TVector3(1.0f, -2.5f, 3.0f));
}

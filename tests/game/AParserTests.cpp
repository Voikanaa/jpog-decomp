#include "game/AParser.h"
#include "render/GameFiles.h"
#include "toshi/kernel/strings/TCString.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using namespace jpog::test;

namespace
{

class TestParser : public AParser
{
public:
	using AParser::GetToken;
	using AParser::GetTokenNumber;
	using AParser::GetTokenString;
	using AParser::GetTokenVarName;
	using AParser::m_iLine;
	using AParser::PeekToken;

	std::string Token() const { return m_szToken; }
};

// Opens a file with this text.
class ParserTest
{
public:
	explicit ParserTest(const std::string& text) : m_oFolder("jpog_parser_tests"), m_oFiles(m_oFolder.Get())
	{
		m_oFolder.Write("text.txt", std::vector<unsigned char>(text.begin(), text.end()));
		REQUIRE(m_oParser.OpenFile("local:text.txt"));
	}

	TestParser* operator->() { return &m_oParser; }

private:
	TemporaryFolder m_oFolder;
	LocalFiles m_oFiles;
	TestParser m_oParser;
};

} // namespace

TEST_SUITE("AParser")
{
	TEST_CASE("tokens, names and strings")
	{
		ParserTest parser("; a comment\n"
		                  "  fsm /* another\n * one **/ Wander_2 = \"Go there; now\"\t\"\" 5 end");
		CHECK(parser->PeekToken("fsm"));
		CHECK(parser->Token().empty());
		CHECK(!parser->GetToken("state", true));
		CHECK(parser->GetToken("fsm", false));
		CHECK(parser->Token() == "fsm");
		CHECK(!parser->GetToken("state", false));
		CHECK(parser->Token().empty());
		CHECK(parser->GetTokenVarName());
		CHECK(parser->Token() == "Wander_2");
		CHECK(!parser->GetTokenString());
		CHECK(parser->GetTokenVarName()); // empty
		CHECK(parser->Token().empty());
		CHECK(parser->GetToken("=", false));
		CHECK(parser->GetTokenString());
		CHECK(parser->Token() == "Go there; now");
		CHECK(parser->GetTokenString());
		CHECK(parser->Token().empty());
		CHECK(parser->GetTokenVarName());
		CHECK(parser->Token() == "5");
		CHECK(!parser->GetToken("endstate", false)); // longer than the rest of the file
		CHECK(parser->GetTokenVarName());
		CHECK(parser->Token() == "end");
		CHECK(!parser->GetTokenVarName());
		CHECK(parser->m_iLine == 3); // the first line's end counts twice
		parser->CloseFile();
		CHECK(!parser->GetToken("fsm", false));
		CHECK(!parser->OpenFile("local:missing.txt"));
	}

	TEST_CASE("numbers")
	{
		ParserTest parser("42 -7 1.25 -0.5 .5 - 1.2.3 x");
		bool isFloat = true;
		int integer = 1;
		float number = 1.0f;
		CHECK(parser->GetTokenNumber(isFloat, integer, number));
		CHECK(!isFloat);
		CHECK(integer == 42);
		CHECK(number == 0.0f);
		CHECK(parser->GetTokenNumber(isFloat, integer, number));
		CHECK(integer == -7);
		CHECK(parser->GetTokenNumber(isFloat, integer, number));
		CHECK(isFloat);
		CHECK(integer == 1);
		CHECK(number == 1.25f);
		CHECK(parser->GetTokenNumber(isFloat, integer, number));
		CHECK(number == -0.5f);
		CHECK(parser->GetTokenNumber(isFloat, integer, number));
		CHECK(number == 0.5f);
		CHECK(!parser->GetTokenNumber(isFloat, integer, number)); // a sign alone
		CHECK(parser->GetToken("-", false));
		CHECK(!parser->GetTokenNumber(isFloat, integer, number)); // two points
		CHECK(parser->GetToken("1.2.3", false));
		CHECK(!parser->GetTokenNumber(isFloat, integer, number));
	}

	TEST_CASE("files larger than the buffer")
	{
		std::string text;
		for (int i = 0; i < 4000; ++i)
			text += "name" + std::to_string(i) + (i % 100 == 0 ? " ; comment\n" : " ");
		ParserTest parser(text);
		bool areRight = true;
		for (int i = 0; i < 4000; ++i)
			areRight = areRight && parser->GetTokenVarName() && parser->Token() == "name" + std::to_string(i);
		CHECK(areRight);
		CHECK(!parser->GetTokenVarName());
	}

	TEST_CASE("broken files")
	{
		CHECK(!ParserTest("\"no end")->GetTokenString());
		CHECK(!ParserTest("\"" + std::string(300, 'a') + "\"")->GetTokenString());
		CHECK(!ParserTest(std::string(300, 'a'))->GetTokenVarName());
		CHECK(!ParserTest("/* no end")->GetTokenVarName());
		CHECK(!ParserTest("")->GetTokenVarName());
	}
}

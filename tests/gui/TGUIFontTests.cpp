#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "toshi/gui/TGUIFont.h"
#include "toshi/gui/TGUIFormattedText.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"

#include <doctest/doctest.h>
#include <optional>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

void SetUpFontClass()
{
	if (!TGUIFont::m_sClass.IsStaticInitialised())
		TGUIFont::m_sClass.InitialiseStatic();
}

void AddGlyph(TGUIFont& font, unsigned short character, int width, short texture = 1, short left = 0, short right = 0)
{
	font.AddGlyph(new TGUIFontGlyph(texture, TPCString(), 0, 0, width, 10, character, 0, left, right));
}

TWString Text(const char16_t* string)
{
	std::vector<unsigned short> characters;
	for (; *string != 0; ++string)
		characters.push_back(static_cast<unsigned short>(*string));
	characters.push_back(0);
	return TWString(characters.data());
}

// A line for each segment: its text's character codes and its size.
std::string Describe(TGUIFormattedText& text)
{
	std::string lines;
	const TNodeList<TGUIFormattedText::Segment>& segments = text.GetSegments();
	for (const auto* segment = segments.Begin(); segment != segments.End(); segment = segment->Next())
	{
		const TWString& string = segment->m_oText.GetWString();
		for (int i = 0; i < string.Length(); ++i)
			lines += std::to_string(string[i]) + ",";
		lines += " " + std::to_string(segment->m_uiWidth) + "x" + std::to_string(segment->m_uiHeight) + " " +
		         std::to_string(segment->m_eAlignment) + " " + std::to_string(segment->m_oColour.GetARGB()) + "\n";
	}
	return lines;
}

} // namespace

TEST_SUITE("TGUIFont")
{
	TEST_CASE("glyphs and textures")
	{
		TGUIFont font;
		font.Create(TPCString(), 20, 2);
		AddGlyph(font, u'B', 10, 5);
		AddGlyph(font, u'A', 12, 6);
		AddGlyph(font, 0x2400, 7, 5, 1, -2);
		CHECK(font.GetLowestCharacter() == u'A');
		CHECK(font.GetHighestCharacter() == 0x2400);
		CHECK(font.GetGlyphList().Count() == 3);
		CHECK(font.GetTextureList().GetNumElements() == 2);
		CHECK(font.GetGlyph(u'B')->GetWidth() == 10);
		CHECK(font.GetGlyph(u'Z') == nullptr);

		int width = 0;
		int height = 0;
		font.GetStringDimensions(Text(u"ABZ"), width, height);
		CHECK(width == 12 + 10 + 6 + 3 * 2); // Z looks like the missing character
		CHECK(height == 20);

		TGUIFont* clone = font.Clone();
		CHECK(clone->GetFontHeight() == 20); // the original forgets it
		CHECK(clone->GetGlyphList().Count() == 3);
		CHECK(clone->GetGlyph(u'A') != font.GetGlyph(u'A'));
		clone->RemoveTexture(99); // the original removes the first texture then
		CHECK(clone->GetTextureList().GetNumElements() == 2);
		clone->RemoveTexture(5);
		CHECK(clone->GetTextureList().GetNumElements() == 1);
		CHECK(clone->GetGlyphList().Count() == 1);
		CHECK(clone->GetGlyph(u'B') == nullptr);
		delete clone;
	}

	TEST_CASE("European lines")
	{
		TGUIFont font;
		font.Create(TPCString(), 20, 0);
		AddGlyph(font, u'a', 10);
		int width = 0;
		int height = 0;
		// The original crashes without a picture for the space.
		font.BreakStringEuropean(Text(u"aa aa"), nullptr, ALIGN_CENTRE, TGUIColour(), width, height, 100, 0);
		CHECK(width == 40);

		AddGlyph(font, u' ', 5);
		TGUIFormattedText text;
		font.BreakStringEuropean(Text(u"aa aa aaa"), &text, ALIGN_CENTRE, TGUIColour(), width, height, 45, 0);
		CHECK(Describe(text) == "97,97,32,97,97, 45x20 " + std::to_string(ALIGN_CENTRE) + " 4294967295\n" +
		                            "97,97,97, 30x20 " + std::to_string(ALIGN_CENTRE) + " 4294967295\n");
		CHECK(width == 45);
		CHECK(height == 40);
	}

	TEST_CASE("Japanese lines")
	{
		SetUpFontClass();
		TGUIFont font;
		font.Create(TPCString(), 20, 0);
		AddGlyph(font, u'\u3042', 10);
		AddGlyph(font, u'\u3002', 10);
		int width = 0;
		int height = 0;
		TGUIFormattedText text;
		// The full stop may not start a line, so it takes a character with it.
		font.BreakStringJapanese(Text(u"\u3042\u3042\u3042\u3002"), &text, ALIGN_START, TGUIColour(), width, height, 35,
		                         0);
		CHECK(text.GetSegments().Count() == 2);
		CHECK(text.GetSegments().Begin()->m_uiWidth == 20);
		CHECK(width == 20);
		CHECK(height == 40);
	}

	TEST_CASE("character names")
	{
		TCString name;
		TGUIFont::CharToString(u'A', name);
		CHECK(std::string(name.GetString(0)) == "A");
		TGUIFont::CharToString(0x3042, name);
		CHECK(std::string(name.GetString(0)) == "U+3042");
		unsigned short character = 0;
		CHECK(TGUIFont::StringToChar(name, character));
		CHECK(character == 0x3042);
		CHECK_FALSE(TGUIFont::StringToChar(TCString(""), character));
		CHECK_FALSE(TGUIFont::StringToChar(TCString("AB"), character));
		CHECK_FALSE(TGUIFont::StringToChar(TCString("U+x"), character));
		CHECK(TGUIFont::StringToChar(TCString("U"), character));
		CHECK(character == u'U');
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

template <typename Fn> Fn OriginalGui(const char* mangledName)
{
	const Fn fn = OriginalModule::TGuiInterface().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

bool GuiInterfaceMissing()
{
	return !OriginalModule::TGuiInterface().IsLoaded();
}

// Built and filled by the original, which takes the texts from its own string pool.
class OriginalText
{
public:
	OriginalText() { OriginalGui<Method<void*, bool>>("??0TGUIFormattedText@Toshi@@QAE@_N@Z")(m_aMemory, false); }
	~OriginalText() { OriginalGui<Method<void>>("??1TGUIFormattedText@Toshi@@QAE@XZ")(m_aMemory); }
	OriginalText(const OriginalText&) = delete;
	OriginalText& operator=(const OriginalText&) = delete;
	TGUIFormattedText* Get() { return reinterpret_cast<TGUIFormattedText*>(m_aMemory); }

private:
	alignas(TGUIFormattedText) unsigned char m_aMemory[sizeof(TGUIFormattedText)] = {};
};

// Few different characters, so that spaces, line breaks and characters with rules are common.
constexpr unsigned short CHARACTERS[] = {u'a',   u'b',   u'c',   u'd',   u' ',   u' ',   u' ',   u'\n',
                                         u'\t',  u'\r',  u'!',   u'.',   u'(',   u')',   u'[',   0x3042,
                                         0x3044, 0x30A2, 0x3000, 0x3001, 0x3002, 0x300C, 0x300D, 0x3041,
                                         0x30F6, 0xFF08, 0xFF09, 0x00A0, 0x2003, 0x200B, 0x2400, u'z'};

TWString RandomText(InputGenerator& random)
{
	std::vector<unsigned short> characters;
	const int length = random.NextInt(0, 30);
	for (int i = 0; i < length; ++i)
		characters.push_back(CHARACTERS[random.NextInt(0, static_cast<int>(std::size(CHARACTERS)) - 1)]);
	characters.push_back(0);
	return TWString(characters.data());
}

void FillFont(TGUIFont& font, InputGenerator& random)
{
	font.Create(TPCString(), random.NextInt(5, 40), random.NextInt(-1, 3));
	for (const unsigned short character : CHARACTERS)
	{
		// The original needs the space's picture.
		if (character == u' ' || random.NextInt(0, 4) != 0)
			AddGlyph(font, character, random.NextInt(1, 30), static_cast<short>(random.NextInt(0, 5)),
			         static_cast<short>(random.NextInt(-2, 2)), static_cast<short>(random.NextInt(-2, 2)));
	}
}

void CompareLines(const char* breakName,
                  void (TGUIFont::*breakString)(const TWString&, TGUIFormattedText*, TGUIAlignment, const TGUIColour&,
                                                int&, int&, int, int) const)
{
	using Break =
	    Method<void, const TWString*, TGUIFormattedText*, TGUIAlignment, const TGUIColour*, int*, int*, int, int>;
	const auto original = OriginalGui<Break>(breakName);
	InputGenerator random;
	for (int i = 0; i < 400; ++i)
	{
		TGUIFont font;
		FillFont(font, random);
		for (int j = 0; j < 25; ++j)
		{
			const TWString string = RandomText(random);
			const auto alignment = static_cast<TGUIAlignment>(random.NextInt(0, 2));
			const TGUIColour colour(random.NextU32(), TGUIColour::FORMAT_ARGB);
			const int maxWidth = random.NextInt(0, 5) == 0 ? -1 : random.NextInt(0, 250);
			OriginalText theirs;
			TGUIFormattedText ours;
			int theirSize[2] = {-1, -1};
			int ourSize[2] = {-1, -1};
			original(&font, &string, theirs.Get(), alignment, &colour, &theirSize[0], &theirSize[1], maxWidth, 100);
			(font.*breakString)(string, &ours, alignment, colour, ourSize[0], ourSize[1], maxWidth, 100);
			REQUIRE(Describe(ours) == Describe(*theirs.Get()));
			REQUIRE(ourSize[0] == theirSize[0]);
			REQUIRE(ourSize[1] == theirSize[1]);
			(font.*breakString)(string, nullptr, alignment, colour, ourSize[0], ourSize[1], maxWidth, 100);
			REQUIRE(ourSize[0] == theirSize[0]);
			REQUIRE(ourSize[1] == theirSize[1]);
		}
	}
}

} // namespace

TEST_SUITE("TGUIFont differential" * doctest::skip(GuiInterfaceMissing()))
{
	TEST_CASE("European lines")
	{
		CompareLines("?BreakStringEuropean@TGUIFont@Toshi@@QBEXABVTWString@2@PAVTGUIFormattedText@2@W4TGUIAlignment@2@"
		             "ABVTGUIColour@2@AAH4HH@Z",
		             &TGUIFont::BreakStringEuropean);
	}

	TEST_CASE("Japanese lines")
	{
		SetUpFontClass();
		void* fontClass = OriginalModule::TGuiInterface().Find("?m_sClass@TGUIFont@Toshi@@2VTClass@2@A");
		REQUIRE(fontClass != nullptr);
		if (!Original<Method<bool>>("?IsStaticInitialised@TClass@Toshi@@QBE_NXZ")(fontClass))
			Original<Method<void>>("?InitialiseStatic@TClass@Toshi@@QAEXXZ")(fontClass);
		CompareLines("?BreakStringJapanese@TGUIFont@Toshi@@QBEXABVTWString@2@PAVTGUIFormattedText@2@W4TGUIAlignment@2@"
		             "ABVTGUIColour@2@AAH4HH@Z",
		             &TGUIFont::BreakStringJapanese);
	}

	TEST_CASE("sizes")
	{
		const auto character = OriginalGui<Method<void, unsigned short, int*, int*>>(
		    "?GetCharacterDimensions@TGUIFont@Toshi@@QBEXGAAH0@Z");
		const auto string = OriginalGui<Method<void, const TWString*, int*, int*>>(
		    "?GetStringDimensions@TGUIFont@Toshi@@QBEXABVTWString@2@AAH1@Z");
		const auto lowest = OriginalGui<Method<unsigned short>>("?GetLowestCharacter@TGUIFont@Toshi@@QBEGXZ");
		const auto highest = OriginalGui<Method<unsigned short>>("?GetHighestCharacter@TGUIFont@Toshi@@QBEGXZ");
		InputGenerator random;
		for (int i = 0; i < 200; ++i)
		{
			TGUIFont font;
			FillFont(font, random);
			REQUIRE(font.GetLowestCharacter() == lowest(&font));
			REQUIRE(font.GetHighestCharacter() == highest(&font));
			for (int j = 0; j < 20; ++j)
			{
				int theirs[2] = {}, ours[2] = {};
				const unsigned short letter =
				    CHARACTERS[random.NextInt(0, static_cast<int>(std::size(CHARACTERS)) - 1)];
				character(&font, letter, &theirs[0], &theirs[1]);
				font.GetCharacterDimensions(letter, ours[0], ours[1]);
				REQUIRE(ours[0] == theirs[0]);
				REQUIRE(ours[1] == theirs[1]);
				const TWString text = RandomText(random);
				string(&font, &text, &theirs[0], &theirs[1]);
				font.GetStringDimensions(text, ours[0], ours[1]);
				REQUIRE(ours[0] == theirs[0]);
				REQUIRE(ours[1] == theirs[1]);
			}
		}
	}

	TEST_CASE("character names")
	{
		const auto toString =
		    OriginalGui<void(__stdcall*)(unsigned short, void*)>("?CharToString@TGUIFont@Toshi@@SGXGAAVTCString@2@@Z");
		const auto toCharacter = OriginalGui<bool(__stdcall*)(const TCString*, unsigned short*)>(
		    "?StringToChar@TGUIFont@Toshi@@SG_NABVTCString@2@AAG@Z");
		// The text is on the original's heap.
		alignas(TCString) unsigned char memory[sizeof(TCString)];
		Original<Method<void*>>("??0TCString@Toshi@@QAE@XZ")(memory);
		const auto* theirName = reinterpret_cast<const TCString*>(memory);
		for (int i = 0; i <= 0xFFFF; ++i)
		{
			const auto character = static_cast<unsigned short>(i);
			toString(character, memory);
			TCString ourName;
			TGUIFont::CharToString(character, ourName);
			REQUIRE(std::string(ourName.GetString(0)) == theirName->GetString(0));
			unsigned short theirs = 0, ours = 0;
			REQUIRE(TGUIFont::StringToChar(ourName, ours) == toCharacter(&ourName, &theirs));
			REQUIRE(ours == theirs);
		}
		for (const char* text : {"", "a", "ab", "U", "u+41", "U+", "U+x", "U+12345", "U+41x", "+", "U+ 41", "U+-1"})
		{
			const TCString name(text);
			unsigned short theirs = 0, ours = 0;
			CAPTURE(text);
			CHECK(TGUIFont::StringToChar(name, ours) == toCharacter(&name, &theirs));
			CHECK(ours == theirs);
		}
		Original<Method<void>>("??1TCString@Toshi@@QAE@XZ")(memory);
	}
}

#endif // JPOG_HAS_ORIGINAL_MODULES

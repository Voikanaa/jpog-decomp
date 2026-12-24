#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIFormattedText.h"
#include "toshi/gui/TGUITextureSection.h"

#include <cstring>
#include <doctest/doctest.h>
#include <string>

using namespace jpog::test;
using namespace Toshi;

TEST_SUITE("TGUIColour")
{
	TEST_CASE("formats")
	{
		const TGUIColour colour(0x12345678, TGUIColour::FORMAT_ARGB);
		CHECK(colour.m_uiAlpha == 0x12);
		CHECK(colour.m_uiRed == 0x34);
		CHECK(colour.m_uiGreen == 0x56);
		CHECK(colour.m_uiBlue == 0x78);
		CHECK(colour.GetARGB() == 0x12345678);
		CHECK(colour.GetABGR() == 0x12785634);
		CHECK(TGUIColour(0x12785634, TGUIColour::FORMAT_ABGR).GetARGB() == 0x12345678);
		CHECK(TGUIColour().GetARGB() == 0xFFFFFFFF);
	}
}

TEST_SUITE("TGUITextureSection")
{
	TEST_CASE("copies")
	{
		TGUITextureSection section(7, TPCString(), 1, 2, 3, 4, 5, true, false, true);
		CHECK(section.GetRotation() == 1);
		TNodeList<TGUITextureSection> list;
		list.InsertTail(&section);
		TGUITextureSection* clone = section.Clone();
		// As a function: C++20 finds `==` ambiguous, as the original's isn't const.
		CHECK(clone->operator==(section));
		CHECK(clone->List() == nullptr);
		clone->SetMirrorX(true);
		CHECK(clone->GetMirrorX());
		CHECK_FALSE(section.GetMirrorX());
		CHECK_FALSE(clone->operator==(section));
		delete clone;
		CHECK(list.Count() == 1);
		list.Remove(&section);
	}

	TEST_CASE("glyphs")
	{
		const TGUIFontGlyph glyph(1, TPCString(), 10, 20, 30, 40, u'A', -3, 1, 2);
		TGUIFontGlyph* clone = glyph.Clone();
		CHECK(clone->GetCharacter() == u'A');
		CHECK(clone->GetBaseline() == -3);
		CHECK(clone->GetKerningLeft() == 1);
		CHECK(clone->GetKerningRight() == 2);
		CHECK(clone->GetHeight() == 40);
		delete clone;
	}
}

TEST_SUITE("TGUIFormattedText")
{
	TEST_CASE("segments")
	{
		TGUIFormattedText text(true);
		CHECK(text.IsTemporaryString());
		text.SetTemporaryString(false);
		CHECK_FALSE(text.IsTemporaryString());
		using Segment = TGUIFormattedText::Segment;
		text.GetSegments().InsertTail(new Segment(100, 20, TGUIColour(), nullptr, TPWString(), ALIGN_END));
		text.GetSegments().InsertTail(new Segment(*text.GetSegments().Begin()));
		CHECK(text.GetSegments().Count() == 2);
		const Segment* copy = text.GetSegments().Begin()->Next();
		CHECK(copy->m_uiWidth == 100);
		CHECK(copy->m_uiHeight == 20);
		CHECK(copy->m_eAlignment == ALIGN_END);
		CHECK(copy->Next() == text.GetSegments().End());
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

} // namespace

TEST_SUITE("TGUIColour differential" * doctest::skip(GuiInterfaceMissing()))
{
	TEST_CASE("conversions")
	{
		const auto fromFloats =
		    OriginalGui<Method<void, float, float, float, float>>("??0TGUIColour@Toshi@@QAE@MMMM@Z");
		const auto get =
		    OriginalGui<Method<void, float*, float*, float*, float*>>("?Get@TGUIColour@Toshi@@QBEXAAM000@Z");
		const auto setAlpha = OriginalGui<Method<void, float>>("?SetAlpha@TGUIColour@Toshi@@QAEXM@Z");
		const auto multiply = OriginalGui<Method<void*, const TGUIColour*>>("??XTGUIColour@Toshi@@QAEAAV01@ABV01@@Z");
		const GamePrecisionScope precision;
		InputGenerator random;
		for (int i = 0; i < 20000; ++i)
		{
			float values[4];
			for (float& value : values)
				value = random.NextFloat(-0.5f, 1.5f);
			TGUIColour theirs;
			fromFloats(&theirs, values[0], values[1], values[2], values[3]);
			TGUIColour ours(values[0], values[1], values[2], values[3]);
			REQUIRE(ours.GetARGB() == theirs.GetARGB());

			float original[4], reimplemented[4];
			get(&theirs, &original[0], &original[1], &original[2], &original[3]);
			ours.Get(reimplemented[0], reimplemented[1], reimplemented[2], reimplemented[3]);
			REQUIRE(std::memcmp(original, reimplemented, sizeof(original)) == 0);

			const TGUIColour other(random.NextU32(), TGUIColour::FORMAT_ARGB);
			multiply(&theirs, &other);
			ours *= other;
			REQUIRE(ours.GetARGB() == theirs.GetARGB());
			const float alpha = random.NextFloat(0.0f, 1.0f);
			setAlpha(&theirs, alpha);
			ours.SetAlpha(alpha);
			REQUIRE(ours.GetARGB() == theirs.GetARGB());
		}
	}
}

TEST_SUITE("TGUITextureSection differential" * doctest::skip(GuiInterfaceMissing()))
{
	TEST_CASE("members")
	{
		using Set = void (TGUITextureSection::*)(unsigned short);
		using SetFlag = void (TGUITextureSection::*)(bool);
		const std::pair<const char*, Set> setters[] = {
		    {"?SetX@TGUITextureSection@Toshi@@QAEXG@Z", &TGUITextureSection::SetX},
		    {"?SetY@TGUITextureSection@Toshi@@QAEXG@Z", &TGUITextureSection::SetY},
		    {"?SetWidth@TGUITextureSection@Toshi@@QAEXG@Z", &TGUITextureSection::SetWidth},
		    {"?SetHeight@TGUITextureSection@Toshi@@QAEXG@Z", &TGUITextureSection::SetHeight},
		    {"?SetRotation@TGUITextureSection@Toshi@@QAEXG@Z", &TGUITextureSection::SetRotation},
		};
		const std::pair<const char*, SetFlag> flags[] = {
		    {"?SetWrap@TGUITextureSection@Toshi@@QAEX_N@Z", &TGUITextureSection::SetWrap},
		    {"?SetMirrorX@TGUITextureSection@Toshi@@QAEX_N@Z", &TGUITextureSection::SetMirrorX},
		    {"?SetMirrorY@TGUITextureSection@Toshi@@QAEX_N@Z", &TGUITextureSection::SetMirrorY},
		};
		using SetAll = Method<void, short, const TPCString*, int, int, int, int, int, bool, bool, bool>;
		const auto setAll = OriginalGui<SetAll>("?Set@TGUITextureSection@Toshi@@QAEXFABVTPCString@2@HHHHH_N11@Z");
		const auto isEqual =
		    OriginalGui<Method<bool, const TGUITextureSection*>>("??8TGUITextureSection@Toshi@@QAE_NABV01@@Z");
		// Everything but the flags' unused bits, which the original doesn't set.
		const auto describe = [](const TGUITextureSection& section)
		{
			std::string text;
			for (const int value : {static_cast<int>(section.GetTexture()), static_cast<int>(section.GetX()),
			                        static_cast<int>(section.GetY()), static_cast<int>(section.GetWidth()),
			                        static_cast<int>(section.GetHeight()), static_cast<int>(section.GetRotation()),
			                        static_cast<int>(section.GetWrap()), static_cast<int>(section.GetMirrorX()),
			                        static_cast<int>(section.GetMirrorY())})
				text += std::to_string(value) + " ";
			return text;
		};
		InputGenerator random;
		TGUITextureSection theirs, ours;
		for (int i = 0; i < 5000; ++i)
		{
			const int kind = random.NextInt(0, 8);
			if (kind == 8)
			{
				const short texture = static_cast<short>(random.NextInt(-1, 100));
				int values[5];
				for (int& value : values)
					value = random.NextInt(0, 70000);
				const bool wrap = random.NextInt(0, 1) != 0;
				const bool mirrorX = random.NextInt(0, 1) != 0;
				const bool mirrorY = random.NextInt(0, 1) != 0;
				const TPCString name;
				setAll(&theirs, texture, &name, values[0], values[1], values[2], values[3], values[4], wrap, mirrorX,
				       mirrorY);
				ours.Set(texture, name, values[0], values[1], values[2], values[3], values[4], wrap, mirrorX, mirrorY);
			}
			else if (kind >= 5)
			{
				const bool value = random.NextInt(0, 1) != 0;
				OriginalGui<Method<void, bool>>(flags[kind - 5].first)(&theirs, value);
				(ours.*flags[kind - 5].second)(value);
			}
			else
			{
				const auto value = static_cast<unsigned short>(random.NextInt(0, 65535));
				OriginalGui<Method<void, unsigned short>>(setters[kind].first)(&theirs, value);
				(ours.*setters[kind].second)(value);
			}
			REQUIRE(describe(ours) == describe(theirs));
			REQUIRE(isEqual(&ours, &theirs));
			REQUIRE(ours.operator==(theirs));
		}
	}
}

#endif

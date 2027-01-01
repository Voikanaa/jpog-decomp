#include "toshi/gui/TGUIFont.h"

#include "ppropertyparser/PProperties.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/gui/TGUIFormattedText.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TWStringPool.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cstdlib>

namespace Toshi
{

JPOG_DEFINE_CLASS_WITH_STATICS(TGUIFont, TGUIDeserialisable)

TArray<TGUIPropertySpec*>* TGUIFont::ms_oPropertySet = nullptr;
TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIFont::ms_oPropertySetOrdered = nullptr;
float TGUIFont::ms_fHorizScale = 1.0f;
float TGUIFont::ms_fVertScale = 1.0f;
TPCString TGUIFont::str_name;
TPCString TGUIFont::str_texture;
TPCString TGUIFont::str_glyph;
TPCString TGUIFont::str_spacing;
TPCString TGUIFont::str_xpos;
TPCString TGUIFont::str_ypos;
TPCString TGUIFont::str_width;
TPCString TGUIFont::str_height;
TPCString TGUIFont::str_kernleft;
TPCString TGUIFont::str_kernright;
THashMap<unsigned short, bool> TGUIFont::ms_oJpnNoPreBreakTable;
THashMap<unsigned short, bool> TGUIFont::ms_oJpnNoPostBreakTable;

namespace
{

// Shown for characters a font doesn't have.
constexpr unsigned short MISSING_CHARACTER = 0x2400;

// Closing brackets, punctuation, small kana and the like.
constexpr char16_t NO_LINE_START[] =
    u"!),.:;?]}\uFF0C\uFF0E\uFF1A\uFF1B\uFF1F\uFF01\uFF09\u3015\uFF3D\uFF5D\u3009\u300B\u300D\u300F\u3011"
    u"\uFF61\uFF63\uFF64\uFF65\uFF66\uFF67\uFF68\uFF69\uFF6A\uFF6B\uFF6C\uFF6D\uFF6E\uFF6F\uFF9E\uFF9F"
    u"\u3000\u3001\u3002\u30FB\u309B\u309C\u30FD\u30FE\u309D\u309E\u3041\u3043\u3045\u3047\u3049\u3063"
    u"\u3083\u3085\u3087\u308E\u3092\u30A1\u30A3\u30A5\u30A7\u30A9\u30C3\u30E3\u30E5\u30E7\u30EE\u30F2"
    u"\u30F5\u30F6";
// Opening brackets.
constexpr char16_t NO_LINE_END[] = u"([{\uFF08\u3014\uFF3B\uFF5B\u3008\u300A\u300C\u300E\u3010";

// As iswspace on Windows, whatever the system and its language.
bool IsSpace(unsigned short character)
{
	return (character >= '\t' && character <= '\r') || character == ' ' || character == 0xA0 || character == 0x1680 ||
	       character == 0x180E || (character >= 0x2000 && character <= 0x200A) || character == 0x2028 ||
	       character == 0x2029 || character == 0x202F || character == 0x205F || character == 0x3000;
}

// The lines of a text while it is broken.
class LineBreaker
{
public:
	LineBreaker(const TGUIFont& font, const TWString& string, TGUIFormattedText* text, TGUIAlignment alignment,
	            const TGUIColour& colour)
	    : m_oFont(font), m_oString(string), m_pText(text), m_eAlignment(alignment), m_oColour(colour)
	{
	}

	void AddLine(int start, int end, int width)
	{
		const int height = m_oFont.GetFontHeight();
		if (m_pText != nullptr)
		{
			const TPWString line = TSystem::GetWStringPool()->Get(m_oString.Mid(start, end - start));
			m_pText->GetSegments().InsertTail(new TGUIFormattedText::Segment(static_cast<unsigned short>(width),
			                                                                 static_cast<unsigned short>(height),
			                                                                 m_oColour, &m_oFont, line, m_eAlignment));
		}
		m_iWidth = std::max(m_iWidth, width);
		m_iHeight += height;
	}

	int GetWidth() const { return m_iWidth; }
	int GetHeight() const { return m_iHeight; }

private:
	const TGUIFont& m_oFont;
	const TWString& m_oString;
	TGUIFormattedText* m_pText;
	TGUIAlignment m_eAlignment;
	const TGUIColour& m_oColour;
	int m_iWidth = 0;
	int m_iHeight = 0;
};

// With the space after it.
int GetAdvance(const TGUIFont& font, unsigned short character)
{
	int width = 0;
	int height = 0;
	font.GetCharacterDimensions(character, width, height);
	return width + font.GetSpacing();
}

} // namespace

void TGUIFont::InitialiseStatic()
{
	ms_oPropertySet = new TArray<TGUIPropertySpec*>(4, 0);
	ms_oPropertySetOrdered = new TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>(4);
	TCStringPool& pool = *TSystem::GetCStringPool();
	str_name = pool.Get("name");
	str_texture = pool.Get("texture");
	str_glyph = pool.Get("glyph");
	str_spacing = pool.Get("spacing");
	str_xpos = pool.Get("xpos");
	str_ypos = pool.Get("ypos");
	str_width = pool.Get("width");
	str_height = pool.Get("height");
	str_kernleft = pool.Get("kernleft");
	str_kernright = pool.Get("kernright");
	for (const char16_t* character = NO_LINE_START; *character != 0; ++character)
		ms_oJpnNoPreBreakTable.Insert(*character, false);
	for (const char16_t* character = NO_LINE_END; *character != 0; ++character)
		ms_oJpnNoPostBreakTable.Insert(*character, false);
}

void TGUIFont::DeinitialiseStatic()
{
	for (int i = 0; i < ms_oPropertySet->GetNumElements(); ++i)
		delete (*ms_oPropertySet)[i];
	delete ms_oPropertySet;
	delete ms_oPropertySetOrdered;
	ms_oPropertySet = nullptr;
	ms_oPropertySetOrdered = nullptr;
}

TGUIFont::TGUIFont()
{
}

// The original forgets the height.
TGUIFont::TGUIFont(const TGUIFont& other)
    : TGUIDeserialisable(other), TNode(), m_pInterface(other.m_pInterface), m_oName(other.m_oName),
      m_oTextures(other.m_oTextures), m_iHeight(other.m_iHeight), m_iSpacing(other.m_iSpacing)
{
	for (const TGUITextureSection* glyph = other.m_oGlyphs.Begin(); glyph != other.m_oGlyphs.End();
	     glyph = glyph->Next())
		AddGlyph(static_cast<const TGUIFontGlyph*>(glyph)->Clone());
}

TGUIFont::~TGUIFont()
{
}

TGUIFont* TGUIFont::Clone() const
{
	return new TGUIFont(*this);
}

bool TGUIFont::Create(const TPCString& name, int height, int spacing)
{
	m_oName = name;
	m_iHeight = height;
	m_iSpacing = spacing;
	return true;
}

bool TGUIFont::Deserialise(const PProperties* properties)
{
	if (!TGUIDeserialisable::Deserialise(properties))
		return false;
	const PPropertyValue* name = GetRequiredProperty(properties, str_name, PPropertyValue::TYPE_TPCSTRING);
	if (name == nullptr)
		return false;
	const PPropertyValue* height = GetRequiredProperty(properties, str_height, PPropertyValue::TYPE_INT);
	if (height == nullptr)
		return false;
	const PPropertyValue* spacing = GetRequiredProperty(properties, str_spacing, PPropertyValue::TYPE_INT);
	if (spacing == nullptr)
		return false;
	Create(name->GetTPCString(), height->GetInteger(), spacing->GetInteger());

	auto position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(str_texture, position))
	{
		if (property->GetValue()->GetType() != PPropertyValue::TYPE_TPCSTRING)
			GetInterface()->Error(TCString("TGUIFont: Incorrect type of 'texture' property"));
		AddTexture(GetInterface()->GetTextureFactory()->GetTextureID(property->GetValue()->GetTPCString()));
	}

	position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(str_glyph, position))
	{
		const TCString& characterName = property->GetName().GetSubName().GetCString();
		unsigned short character = 0;
		if (!StringToChar(characterName, character))
		{
			GetInterface()->Error(TCString("TGUIFont: Unknown format for UNICODE character '") + characterName + "'");
			continue;
		}
		if (property->GetValue()->GetType() != PPropertyValue::TYPE_ARRAY)
		{
			// The original goes on and crashes.
			GetInterface()->Error(TCString("TGUIFont: Incorrect type of 'glyph' property"));
			continue;
		}
		auto* glyph = new TGUIFontGlyph(character);
		// The original leaks a second glyph of a character.
		if (glyph->Deserialise(this, *property->GetValue()->GetArray()) && !IsCharacterDefined(character))
			AddGlyph(glyph);
		else
			delete glyph;
	}
	return true;
}

bool TGUIFont::Serialise(PProperties* properties)
{
	if (!TGUIDeserialisable::Serialise(properties))
		return false;
	TCStringPool& pool = *TSystem::GetCStringPool();
	properties->PutProperty(str_name, PPropertyValue(m_oName));
	properties->PutProperty(str_height, PPropertyValue(m_iHeight));
	properties->PutProperty(str_spacing, PPropertyValue(m_iSpacing));
	const TGUITextureFactory& textures = *GetInterface()->GetTextureFactory();
	for (int i = 0; i < m_oTextures.GetNumElements(); ++i)
		properties->PutProperty(str_texture, pool.Get(i + 1), PPropertyValue(textures.GetTextureName(m_oTextures[i])));
	for (TGUITextureSection* section = m_oGlyphs.Begin(); section != m_oGlyphs.End(); section = section->Next())
	{
		auto* glyph = static_cast<TGUIFontGlyph*>(section);
		auto* values = new PPropertyValueArray();
		if (!glyph->Serialise(this, *values))
		{
			values->Delete();
			continue;
		}
		TCString character;
		CharToString(glyph->GetCharacter(), character);
		properties->PutProperty(str_glyph, pool.Get(character), PPropertyValue(values));
	}
	return true;
}

void TGUIFont::SetInterface(TGUIInterface* interface_)
{
	m_pInterface = interface_;
}

TGUIInterface* TGUIFont::GetInterface() const
{
	return m_pInterface;
}

const TArray<TGUIPropertySpec*>* TGUIFont::GetPropertyInfoSet() const
{
	return ms_oPropertySet;
}

const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIFont::GetPropertyInfoOrderedSet() const
{
	return ms_oPropertySetOrdered;
}

void TGUIFont::AddGlyph(TGUIFontGlyph* glyph)
{
	if (IsCharacterDefined(glyph->GetCharacter()))
		return;
	AddTexture(glyph->GetTexture());
	m_oGlyphsByCharacter.Insert(glyph->GetCharacter(), glyph);
	m_oGlyphs.InsertTail(glyph);
}

void TGUIFont::RemoveGlyph(TGUIFontGlyph* glyph)
{
	m_oGlyphsByCharacter.Remove(glyph->GetCharacter());
	m_oGlyphs.Remove(glyph);
}

TGUIFontGlyph* TGUIFont::GetGlyph(unsigned short character) const
{
	TGUIFontGlyph* const* glyph = m_oGlyphsByCharacter.Find(character);
	return glyph != nullptr ? *glyph : nullptr;
}

TGUIFontGlyph* TGUIFont::GetGlyph(const TPCString& name) const
{
	for (TGUITextureSection* glyph = m_oGlyphs.Begin(); glyph != m_oGlyphs.End(); glyph = glyph->Next())
	{
		if (glyph->GetName() == name)
			return static_cast<TGUIFontGlyph*>(glyph);
	}
	return nullptr;
}

TNodeList<TGUITextureSection>& TGUIFont::GetGlyphList()
{
	return m_oGlyphs;
}

bool TGUIFont::IsCharacterDefined(unsigned short character) const
{
	return m_oGlyphsByCharacter.Contains(character);
}

unsigned short TGUIFont::GetLowestCharacter() const
{
	unsigned short lowest = TMath::MAXWCHAR;
	for (const TGUITextureSection* glyph = m_oGlyphs.Begin(); glyph != m_oGlyphs.End(); glyph = glyph->Next())
		lowest = std::min(lowest, static_cast<const TGUIFontGlyph*>(glyph)->GetCharacter());
	return lowest;
}

unsigned short TGUIFont::GetHighestCharacter() const
{
	unsigned short highest = 0;
	for (const TGUITextureSection* glyph = m_oGlyphs.Begin(); glyph != m_oGlyphs.End(); glyph = glyph->Next())
		highest = std::max(highest, static_cast<const TGUIFontGlyph*>(glyph)->GetCharacter());
	return highest;
}

void TGUIFont::AddTexture(short texture)
{
	if (m_oTextures.Find(texture) == -1)
		m_oTextures.Push(texture);
}

void TGUIFont::RemoveTexture(short texture)
{
	TGUITextureSection* next = nullptr;
	for (TGUITextureSection* glyph = m_oGlyphs.Begin(); glyph != m_oGlyphs.End(); glyph = next)
	{
		next = glyph->Next();
		if (glyph->GetTexture() == texture)
		{
			RemoveGlyph(static_cast<TGUIFontGlyph*>(glyph));
			delete glyph;
		}
	}
	// The original removes the first texture if the font doesn't have this one.
	const int index = m_oTextures.Find(texture);
	if (index != -1)
		m_oTextures.RemoveAt(index);
}

void TGUIFont::CleanupTextures()
{
	m_oTextures.Resize(0);
	for (const TGUITextureSection* glyph = m_oGlyphs.Begin(); glyph != m_oGlyphs.End(); glyph = glyph->Next())
		AddTexture(glyph->GetTexture());
}

TArray<short>& TGUIFont::GetTextureList()
{
	return m_oTextures;
}

void TGUIFont::GetCharacterDimensions(unsigned short character, int& width, int& height) const
{
	const TGUIFontGlyph* glyph = GetGlyph(character);
	if (glyph == nullptr)
		glyph = GetGlyph(MISSING_CHARACTER);
	if (glyph == nullptr)
	{
		width = 0;
		height = 0;
		return;
	}
	width = glyph->GetWidth() + glyph->GetKerningLeft() + glyph->GetKerningRight();
	height = glyph->GetHeight();
}

void TGUIFont::GetStringDimensions(const TWString& string, int& width, int& height) const
{
	width = 0;
	height = m_iHeight;
	for (int i = 0; i < string.Length(); ++i)
		width += GetAdvance(*this, string[i]);
}

void TGUIFont::BreakString(const TWString& string, TGUIFormattedText* text, TGUIAlignment alignment,
                           const TGUIColour& colour, int& width, int& height, int maxWidth, int maxHeight) const
{
	switch (TSystem::GetLocale()->GetCurrentLocaleInfo()->GetWordBreakStyle())
	{
	case TLocaleInfo::WORDBREAK_SPACES:
		BreakStringEuropean(string, text, alignment, colour, width, height, maxWidth, maxHeight);
		break;
	case TLocaleInfo::WORDBREAK_ANYWHERE:
		BreakStringJapanese(string, text, alignment, colour, width, height, maxWidth, maxHeight);
		break;
	}
}

// Breaks between words, and leaves out the spaces there.
void TGUIFont::BreakStringEuropean(const TWString& string, TGUIFormattedText* text, TGUIAlignment alignment,
                                   const TGUIColour& colour, int& width, int& height, int maxWidth, int) const
{
	LineBreaker lines(*this, string, text, alignment, colour);
	const TGUIFontGlyph* space = GetGlyph(' '); // the original crashes without one
	const int spaceWidth = space != nullptr ? space->GetWidth() : 0;
	const int length = string.Length();
	int lineStart = 0;
	int lineWidth = 0;
	int position = 0;
	while (position < length)
	{
		const int spacesStart = position;
		while (position < length && string[position] != '\n' && IsSpace(string[position]))
			++position;
		const int wordStart = position;
		int wordWidth = 0;
		for (; position < length && !IsSpace(string[position]); ++position)
			wordWidth += GetAdvance(*this, string[position]);

		const int widthWithWord = lineWidth + (wordStart - spacesStart) * spaceWidth + wordWidth;
		if (lineWidth > 0 && maxWidth >= 0 && widthWithWord > maxWidth)
		{
			lines.AddLine(lineStart, spacesStart, lineWidth);
			lineStart = wordStart;
			lineWidth = wordWidth;
			continue;
		}
		lineWidth = widthWithWord;
		if (position < length && string[position] == '\n')
		{
			lines.AddLine(lineStart, position, lineWidth);
			lineStart = position; // quirk `gui-line-break`: the next line starts with the line break
			lineWidth = 0;
			++position;
		}
	}
	if (lineStart < position)
		lines.AddLine(lineStart, position, lineWidth);
	width = lines.GetWidth();
	height = lines.GetHeight();
}

// Breaks anywhere, except next to characters that may not start or end a line.
void TGUIFont::BreakStringJapanese(const TWString& string, TGUIFormattedText* text, TGUIAlignment alignment,
                                   const TGUIColour& colour, int& width, int& height, int maxWidth, int) const
{
	LineBreaker lines(*this, string, text, alignment, colour);
	const int length = string.Length();
	int lineStart = 0;
	int lineWidth = 0;
	int position = 0;
	while (position < length)
	{
		int advance = GetAdvance(*this, string[position]);
		lineWidth += advance;
		if (lineWidth < maxWidth || maxWidth < advance)
		{
			if (string[position] == '\n')
			{
				lines.AddLine(lineStart, position, lineWidth);
				lineStart = position + 1;
				lineWidth = 0;
			}
			++position;
			continue;
		}

		// Moves characters to the next line until a line may end before them.
		for (; position > lineStart; --position, advance = GetAdvance(*this, string[position]))
		{
			lineWidth -= advance;
			const bool atStart = position - 1 <= lineStart;
			if (atStart || (!ms_oJpnNoPreBreakTable.Contains(string[position]) &&
			                !ms_oJpnNoPostBreakTable.Contains(string[position - 1])))
			{
				lines.AddLine(lineStart, position, lineWidth);
				lineStart = position;
				lineWidth = advance;
				break;
			}
		}
		++position;
	}
	if (lineStart < position)
		lines.AddLine(lineStart, position, lineWidth);
	width = lines.GetWidth();
	height = lines.GetHeight();
}

const TPCString& TGUIFont::GetName() const
{
	return m_oName;
}

void TGUIFont::SetName(const TPCString& name)
{
	m_oName = name;
}

int TGUIFont::GetFontID() const
{
	return m_iFontID;
}

void TGUIFont::SetFontID(int id)
{
	m_iFontID = id;
}

int TGUIFont::GetFontHeight() const
{
	return m_iHeight;
}

void TGUIFont::SetFontHeight(int height)
{
	m_iHeight = height;
}

int TGUIFont::GetSpacing() const
{
	return m_iSpacing;
}

void TGUIFont::SetSpacing(int spacing)
{
	m_iSpacing = spacing;
}

void TGUIFont::SetScale(float horizontal, float vertical)
{
	ms_fHorizScale = horizontal;
	ms_fVertScale = vertical;
}

void TGUIFont::CharToString(unsigned short character, TCString& string)
{
	const int number = character;
	string.Format(number > ' ' && number < 0x7F ? "%c" : "U+%04x", number);
}

bool TGUIFont::StringToChar(const TCString& string, unsigned short& character)
{
	if (string.IsEmpty())
		return false;
	if ((string[0] == 'U' || string[0] == 'u') && string[1] == '+')
	{
		const char* digits = string.GetString(2);
		char* end = nullptr;
		const unsigned long number = std::strtoul(digits, &end, 16);
		if (end == digits)
			return false;
		character = static_cast<unsigned short>(number);
		return true;
	}
	if (string[1] != '\0')
		return false;
	character = static_cast<unsigned char>(string[0]);
	return true;
}

} // namespace Toshi

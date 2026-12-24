#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIDeserialisable.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/THashMap.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{

class TCString;
class TGUIColour;
class TGUIFormattedText;
class TWString;

// Pictures of characters (TGuiInterface.dll). The virtual order matches the original vtable (symbols/vtables.csv).
class TGUIFont : public TGUIDeserialisable, public TNodeList<TGUIFont>::TNode
{
public:
	TGUIFont();
	~TGUIFont() override;
	TGUIFont& operator=(const TGUIFont&) = delete;

	TClass& GetClass() const override;
	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	void SetInterface(TGUIInterface* interface_) override;
	TGUIInterface* GetInterface() const override;

protected:
	const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const override;
	const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const override;

public:
	virtual TGUIFont* Clone() const;

	bool Create(const TPCString& name, int height, int spacing);

	// Takes over the glyph, unless the font already has the character.
	void AddGlyph(TGUIFontGlyph* glyph);
	void RemoveGlyph(TGUIFontGlyph* glyph); // doesn't delete it
	// Null if the font doesn't have the character.
	TGUIFontGlyph* GetGlyph(unsigned short character) const;
	TGUIFontGlyph* GetGlyph(const TPCString& name) const;
	TNodeList<TGUITextureSection>& GetGlyphList();
	bool IsCharacterDefined(unsigned short character) const;
	unsigned short GetLowestCharacter() const;
	unsigned short GetHighestCharacter() const;

	// The textures the glyphs are in.
	void AddTexture(short texture);
	void RemoveTexture(short texture); // with its glyphs
	void CleanupTextures();            // keeps only the ones the glyphs are in
	TArray<short>& GetTextureList();

	// 0 if the font has neither the character nor the one that stands for missing ones.
	void GetCharacterDimensions(unsigned short character, int& width, int& height) const;
	// Of a single line.
	void GetStringDimensions(const TWString& string, int& width, int& height) const;
	// Breaks the string into lines no wider than `maxWidth` (as wide as they are if it's negative) and works out
	// their size. `text` can be null. The maximum height does nothing.
	void BreakString(const TWString& string, TGUIFormattedText* text, TGUIAlignment alignment, const TGUIColour& colour,
	                 int& width, int& height, int maxWidth, int maxHeight) const;
	void BreakStringEuropean(const TWString& string, TGUIFormattedText* text, TGUIAlignment alignment,
	                         const TGUIColour& colour, int& width, int& height, int maxWidth, int maxHeight) const;
	void BreakStringJapanese(const TWString& string, TGUIFormattedText* text, TGUIAlignment alignment,
	                         const TGUIColour& colour, int& width, int& height, int maxWidth, int maxHeight) const;

	const TPCString& GetName() const;
	void SetName(const TPCString& name);
	int GetFontID() const;
	void SetFontID(int id);
	int GetFontHeight() const;
	void SetFontHeight(int height);
	int GetSpacing() const; // between two characters
	void SetSpacing(int spacing);
	static void TSTDCALL SetScale(float horizontal, float vertical); // does nothing in the original either

	// The character itself, or "U+" and its number.
	static void TSTDCALL CharToString(unsigned short character, TCString& string);
	static bool TSTDCALL StringToChar(const TCString& string, unsigned short& character);

	TGUI_DATA static TClass m_sClass;

protected:
	TGUI_DATA static TArray<TGUIPropertySpec*>* ms_oPropertySet;
	TGUI_DATA static TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* ms_oPropertySetOrdered;
	TGUI_DATA static float ms_fHorizScale;
	TGUI_DATA static float ms_fVertScale;

private:
	TGUIFont(const TGUIFont& other);

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// The names of the properties.
	TGUI_DATA static TPCString str_name;
	TGUI_DATA static TPCString str_texture;
	TGUI_DATA static TPCString str_glyph;
	TGUI_DATA static TPCString str_spacing;
	TGUI_DATA static TPCString str_xpos;
	TGUI_DATA static TPCString str_ypos;
	TGUI_DATA static TPCString str_width;
	TGUI_DATA static TPCString str_height;
	TGUI_DATA static TPCString str_kernleft;
	TGUI_DATA static TPCString str_kernright;
	// Characters that may not start or end a line.
	TGUI_DATA static THashMap<unsigned short, bool> ms_oJpnNoPreBreakTable;
	TGUI_DATA static THashMap<unsigned short, bool> ms_oJpnNoPostBreakTable;

	TGUIInterface* m_pInterface = nullptr;
	TPCString m_oName;
	int m_iFontID = 0; // from the font factory
	TArray<short> m_oTextures = TArray<short>(10, 0);
	TNodeList<TGUITextureSection> m_oGlyphs;
	THashMap<unsigned short, TGUIFontGlyph*> m_oGlyphsByCharacter;
	int m_iHeight = 0;
	int m_iSpacing = 1;
};

JPOG_ASSERT_SIZE(TGUIFont, 0x50);

} // namespace Toshi

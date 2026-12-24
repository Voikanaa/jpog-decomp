#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{

class TGUIFontGlyph;

// A font (TGuiInterface.dll). Declaration only; its virtuals are not declared, so nothing may derive from it.
class TGUIFont : public TObject
{
public:
	// Null if the font doesn't have the character.
	TGUIFontGlyph* GetGlyph(unsigned short character) const;
	bool IsCharacterDefined(unsigned short character) const;
	int GetFontHeight() const;
	int GetSpacing() const; // between two characters

private:
	unsigned char m_aUnknown4[0x4C];
};

JPOG_ASSERT_SIZE(TGUIFont, 0x50);

} // namespace Toshi

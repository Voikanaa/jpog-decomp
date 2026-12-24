#include "toshi/gui/TGUITextureSection.h"

#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_CLASS(TGUITextureSection, TObject)

TGUITextureSection::TGUITextureSection()
{
}

TGUITextureSection::TGUITextureSection(const TGUITextureSection& other) : TObject(), TNode()
{
	Assign(other);
}

TGUITextureSection::TGUITextureSection(short texture, const TPCString& name, int x, int y, int width, int height,
                                       int rotation, bool wrap, bool mirrorX, bool mirrorY)
{
	TGUITextureSection::Set(texture, name, x, y, width, height, rotation, wrap, mirrorX, mirrorY);
}

TGUITextureSection::~TGUITextureSection()
{
}

TGUITextureSection* TGUITextureSection::Clone() const
{
	return new TGUITextureSection(*this);
}

void TGUITextureSection::GetBBox(unsigned short& x, unsigned short& y, unsigned short& width, unsigned short& height,
                                 float) const
{
	x = m_uiX;
	y = m_uiY;
	width = m_uiWidth;
	height = m_uiHeight;
}

void TGUITextureSection::GetBBox(unsigned short& x, unsigned short& y, unsigned short& width, unsigned short& height,
                                 int) const
{
	x = m_uiX;
	y = m_uiY;
	width = m_uiWidth;
	height = m_uiHeight;
}

void TGUITextureSection::SetBBox(unsigned short x, unsigned short y, unsigned short width, unsigned short height, int)
{
	m_uiX = x;
	m_uiY = y;
	m_uiWidth = width;
	m_uiHeight = height;
}

bool TGUITextureSection::operator==(const TGUITextureSection& other)
{
	return m_iTexture == other.m_iTexture && m_oName == other.m_oName && m_uiX == other.m_uiX && m_uiY == other.m_uiY &&
	       m_uiWidth == other.m_uiWidth && m_uiHeight == other.m_uiHeight && m_uiRotation == other.m_uiRotation &&
	       m_bWrap == other.m_bWrap && m_bMirrorX == other.m_bMirrorX && m_bMirrorY == other.m_bMirrorY;
}

TGUITextureSection& TGUITextureSection::operator=(const TGUITextureSection& other)
{
	if (this != &other)
		Assign(other);
	return *this;
}

void TGUITextureSection::Assign(const TGUITextureSection& other)
{
	m_iTexture = other.m_iTexture;
	m_oName = other.m_oName;
	m_uiX = other.m_uiX;
	m_uiY = other.m_uiY;
	m_uiWidth = other.m_uiWidth;
	m_uiHeight = other.m_uiHeight;
	m_uiRotation = other.m_uiRotation;
	m_bWrap = other.m_bWrap;
	m_bMirrorX = other.m_bMirrorX;
	m_bMirrorY = other.m_bMirrorY;
}

void TGUITextureSection::Set(short texture, const TPCString& name, int x, int y, int width, int height, int rotation,
                             bool wrap, bool mirrorX, bool mirrorY)
{
	m_iTexture = texture;
	m_oName = name;
	m_uiX = static_cast<unsigned short>(x);
	m_uiY = static_cast<unsigned short>(y);
	m_uiWidth = static_cast<unsigned short>(width);
	m_uiHeight = static_cast<unsigned short>(height);
	m_uiRotation = static_cast<unsigned int>(rotation) & 3;
	m_bWrap = wrap;
	m_bMirrorX = mirrorX;
	m_bMirrorY = mirrorY;
}

short TGUITextureSection::GetTexture() const
{
	return m_iTexture;
}

const TPCString& TGUITextureSection::GetName() const
{
	return m_oName;
}

unsigned short TGUITextureSection::GetX() const
{
	return m_uiX;
}

unsigned short TGUITextureSection::GetY() const
{
	return m_uiY;
}

unsigned short TGUITextureSection::GetWidth() const
{
	return m_uiWidth;
}

unsigned short TGUITextureSection::GetHeight() const
{
	return m_uiHeight;
}

unsigned short TGUITextureSection::GetRotation() const
{
	return static_cast<unsigned short>(m_uiRotation);
}

bool TGUITextureSection::GetWrap() const
{
	return m_bWrap;
}

bool TGUITextureSection::GetMirrorX() const
{
	return m_bMirrorX;
}

bool TGUITextureSection::GetMirrorY() const
{
	return m_bMirrorY;
}

void TGUITextureSection::SetTexture(short texture)
{
	m_iTexture = texture;
}

void TGUITextureSection::SetName(const TPCString& name)
{
	m_oName = name;
}

void TGUITextureSection::SetX(unsigned short x)
{
	m_uiX = x;
}

void TGUITextureSection::SetY(unsigned short y)
{
	m_uiY = y;
}

void TGUITextureSection::SetWidth(unsigned short width)
{
	m_uiWidth = width;
}

void TGUITextureSection::SetHeight(unsigned short height)
{
	m_uiHeight = height;
}

void TGUITextureSection::SetRotation(unsigned short rotation)
{
	m_uiRotation = rotation & 3U;
}

void TGUITextureSection::SetWrap(bool wrap)
{
	m_bWrap = wrap;
}

void TGUITextureSection::SetMirrorX(bool mirror)
{
	m_bMirrorX = mirror;
}

void TGUITextureSection::SetMirrorY(bool mirror)
{
	m_bMirrorY = mirror;
}

TGUIFontGlyph::TGUIFontGlyph()
{
}

TGUIFontGlyph::TGUIFontGlyph(unsigned short character) : m_uiCharacter(character)
{
}

TGUIFontGlyph::TGUIFontGlyph(short texture, const TPCString& name, int x, int y, int width, int height,
                             unsigned short character, short baseline, short kerningLeft, short kerningRight)
    : TGUITextureSection(texture, name, x, y, width, height, 0, false, false, false), m_uiCharacter(character),
      m_iBaseline(baseline), m_iKerningLeft(kerningLeft), m_iKerningRight(kerningRight)
{
}

TGUIFontGlyph::TGUIFontGlyph(const TGUIFontGlyph& other) = default;

TGUIFontGlyph::~TGUIFontGlyph()
{
}

TGUIFontGlyph* TGUIFontGlyph::Clone() const
{
	return new TGUIFontGlyph(*this);
}

unsigned short TGUIFontGlyph::GetCharacter() const
{
	return m_uiCharacter;
}

short TGUIFontGlyph::GetBaseline() const
{
	return m_iBaseline;
}

short TGUIFontGlyph::GetKerningLeft() const
{
	return m_iKerningLeft;
}

short TGUIFontGlyph::GetKerningRight() const
{
	return m_iKerningRight;
}

void TGUIFontGlyph::SetCharacter(unsigned short character)
{
	m_uiCharacter = character;
}

void TGUIFontGlyph::SetBaseline(short baseline)
{
	m_iBaseline = baseline;
}

void TGUIFontGlyph::SetKerningLeft(short kerning)
{
	m_iKerningLeft = kerning;
}

void TGUIFontGlyph::SetKerningRight(short kerning)
{
	m_iKerningRight = kerning;
}

} // namespace Toshi

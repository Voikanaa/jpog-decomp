#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

class PPropertyValueArray;

namespace Toshi
{

class TGUIFont;

// A part of a texture (TGuiInterface.dll).
class TGUITextureSection : public TObject, public TNodeList<TGUITextureSection>::TNode
{
public:
	TGUITextureSection();
	TGUITextureSection(const TGUITextureSection& other); // not in the list the other one is in
	TGUITextureSection(short texture, const TPCString& name, int x, int y, int width, int height, int rotation,
	                   bool wrap, bool mirrorX, bool mirrorY);
	~TGUITextureSection() override;

	TClass& GetClass() const override;
	virtual TGUITextureSection* Clone() const;
	// The frame or the time could choose a picture of an animation, but here there is only one. MSVC puts overloads
	// in the vtable in reverse order.
	virtual void GetBBox(unsigned short& x, unsigned short& y, unsigned short& width, unsigned short& height,
	                     float time) const;
	virtual void GetBBox(unsigned short& x, unsigned short& y, unsigned short& width, unsigned short& height,
	                     int frame) const;
	virtual void SetBBox(unsigned short x, unsigned short y, unsigned short width, unsigned short height, int frame);

	bool operator==(const TGUITextureSection& other);
	void Set(short texture, const TPCString& name, int x, int y, int width, int height, int rotation, bool wrap,
	         bool mirrorX, bool mirrorY);

	short GetTexture() const;
	const TPCString& GetName() const;
	unsigned short GetX() const;
	unsigned short GetY() const;
	unsigned short GetWidth() const;
	unsigned short GetHeight() const;
	unsigned short GetRotation() const; // quarter turns
	bool GetWrap() const;
	bool GetMirrorX() const;
	bool GetMirrorY() const;
	void SetTexture(short texture);
	void SetName(const TPCString& name);
	void SetX(unsigned short x);
	void SetY(unsigned short y);
	void SetWidth(unsigned short width);
	void SetHeight(unsigned short height);
	void SetRotation(unsigned short rotation);
	void SetWrap(bool wrap);
	void SetMirrorX(bool mirror);
	void SetMirrorY(bool mirror);

	TIMPORT_DATA static TClass m_sClass;

protected:
	TGUITextureSection& operator=(const TGUITextureSection& other);
	void Assign(const TGUITextureSection& other);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	short m_iTexture = -1; // from the texture factory
	TPCString m_oName;
	unsigned short m_uiX = 0;
	unsigned short m_uiY = 0;
	unsigned short m_uiWidth = 0;
	unsigned short m_uiHeight = 0;
	unsigned int m_uiRotation : 2 = 0;
	bool m_bWrap : 1 = false;
	bool m_bMirrorX : 1 = false;
	bool m_bMirrorY : 1 = false;
};

JPOG_ASSERT_SIZE(TGUITextureSection, 0x28);

// The picture of one character.
class TGUIFontGlyph : public TGUITextureSection
{
public:
	TGUIFontGlyph();
	explicit TGUIFontGlyph(unsigned short character);
	TGUIFontGlyph(short texture, const TPCString& name, int x, int y, int width, int height, unsigned short character,
	              short baseline, short kerningLeft, short kerningRight);
	~TGUIFontGlyph() override;

	TGUIFontGlyph* Clone() const override;

	bool Deserialise(TGUIFont* font, const PPropertyValueArray& values); // not written yet, as Serialise
	bool Serialise(TGUIFont* font, PPropertyValueArray& values);

	unsigned short GetCharacter() const;
	short GetBaseline() const;
	short GetKerningLeft() const;
	short GetKerningRight() const;
	void SetCharacter(unsigned short character);
	void SetBaseline(short baseline);
	void SetKerningLeft(short kerning);
	void SetKerningRight(short kerning);

protected:
	TGUIFontGlyph(const TGUIFontGlyph& other);

private:
	unsigned short m_uiCharacter = 0;
	short m_iBaseline = 0; // how far below the line its bottom is
	short m_iKerningLeft = 0;
	short m_iKerningRight = 0;
};

JPOG_ASSERT_SIZE(TGUIFontGlyph, 0x30);

} // namespace Toshi

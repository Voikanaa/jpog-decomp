#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class PPropertyName;

// What the GUI needs from the game and the renderer (TGuiInterface.dll). Declarations only; the
// virtual order matches the original vtables (symbols/vtables.csv).
namespace Toshi
{

class TPCString;

// Texture ids for the GUI.
class TGUITextureFactory : public TObject
{
public:
	enum TextureFlag : int
	{
	};

	TGUITextureFactory();
	~TGUITextureFactory() override;
	TClass& GetClass() const override;
	virtual short GetTextureID(const TPCString& name) = 0;
	virtual short FindTextureID(const TPCString& name) = 0;
	virtual const TPCString& GetTextureName(short id) const = 0;
	virtual short GetTextureWidth(short id) const = 0;
	virtual short GetTextureHeight(short id) const = 0;
	virtual bool GetTextureFlag(short id, TextureFlag flag) const = 0;
	virtual void SetTextureFlag(short id, TextureFlag flag, bool value) = 0;
	virtual short GetFirstTextureID() const = 0;
	virtual short GetNextTextureID(short id) const = 0;
};

// Font ids for the GUI.
class TGUIFontFactory : public TObject
{
public:
	TGUIFontFactory();
	~TGUIFontFactory() override;
	TClass& GetClass() const override;
	virtual int GetFontID(const TPCString& name) = 0;
	virtual int FindFontID(const TPCString& name) = 0;
	virtual const TPCString& GetFontName(int id) const = 0;
	virtual bool IsFontIDValid(int id) const = 0;
};

// Sound numbers for the GUI, by widget class and event.
class TGUISoundFactory : public TObject
{
public:
	TGUISoundFactory();
	~TGUISoundFactory() override;
	TClass& GetClass() const override;
	virtual short GetSoundID(const PPropertyName& name) = 0;
	virtual short FindSoundID(const PPropertyName& name) = 0;
	virtual PPropertyName GetSoundName(short id) const = 0;

	TIMPORT_DATA static TClass m_sClass;
};

JPOG_ASSERT_SIZE(TGUISoundFactory, 4);

// Where a screen's sounds go.
class TGUIAudioContext : public TObject
{
public:
	TGUIAudioContext();
	~TGUIAudioContext() override;
	TClass& GetClass() const override;
	virtual void PlaySound(short sound) = 0;

	TIMPORT_DATA static TClass m_sClass;
};

JPOG_ASSERT_SIZE(TGUIAudioContext, 4);

// What a screen draws on. Its virtuals are not declared yet, so nothing may derive from it.
class TGUIDisplayContext : public TObject
{
public:
	void SetCurrentTime(float time);

private:
	unsigned char m_aUnknown4[0x20C];
};

JPOG_ASSERT_SIZE(TGUIDisplayContext, 0x210);

} // namespace Toshi

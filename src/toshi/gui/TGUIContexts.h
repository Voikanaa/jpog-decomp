#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class PPropertyName;

// What the GUI needs from the game and the renderer (TGuiInterface.dll), besides TGUIDisplayContext. The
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
	TGUITextureFactory(const TGUITextureFactory& other);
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

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGUITextureFactory, 4);

// Font ids for the GUI.
class TGUIFontFactory : public TObject
{
public:
	TGUIFontFactory();
	TGUIFontFactory(const TGUIFontFactory& other);
	~TGUIFontFactory() override;
	TClass& GetClass() const override;
	virtual int GetFontID(const TPCString& name) = 0;
	virtual int FindFontID(const TPCString& name) = 0;
	virtual const TPCString& GetFontName(int id) const = 0;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGUIFontFactory, 4);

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

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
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

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGUIAudioContext, 4);

} // namespace Toshi

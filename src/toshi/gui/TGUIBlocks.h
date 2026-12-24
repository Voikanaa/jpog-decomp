#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "ppropertyparser/PPropertyBlock.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{

class TGUIInterface;

// The parts of a GUI definition file, by the names of their headers (TGuiInterface.dll). Each reads its part into the
// interface, and writes that part of the interface to a file.

// "[textures]": read, but nothing is done with it. Never written.
class TGUITextureBlock : public PPropertyBlock
{
public:
	explicit TGUITextureBlock(TGUIInterface* interface_);
	~TGUITextureBlock() override;

	TClass& GetClass() const override;

	bool Load(PPropertyReader* reader) override;
	bool Save(PPropertyWriter* writer) override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIInterface* m_pInterface;
};

// "[texturesections]": a line for each part of a texture.
class TGUITextureSectionBlock : public PPropertyBlock
{
public:
	explicit TGUITextureSectionBlock(TGUIInterface* interface_);
	~TGUITextureSectionBlock() override;

	TClass& GetClass() const override;

	bool Load(PPropertyReader* reader) override;
	bool Save(PPropertyWriter* writer) override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIInterface* m_pInterface;
};

// "[textureanimations]": a line for each animated part of a texture, with a list of its frames.
class TGUITextureAnimationBlock : public PPropertyBlock
{
public:
	explicit TGUITextureAnimationBlock(TGUIInterface* interface_);
	~TGUITextureAnimationBlock() override;

	TClass& GetClass() const override;

	bool Load(PPropertyReader* reader) override;
	bool Save(PPropertyWriter* writer) override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIInterface* m_pInterface;
};

// "[font]": a font's properties.
class TGUIFontBlock : public PPropertyBlock
{
public:
	explicit TGUIFontBlock(TGUIInterface* interface_);
	~TGUIFontBlock() override;

	TClass& GetClass() const override;

	bool Load(PPropertyReader* reader) override;
	bool Save(PPropertyWriter* writer) override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIInterface* m_pInterface;
};

// "[style]": a style's properties.
class TGUIStyleBlock : public PPropertyBlock
{
public:
	explicit TGUIStyleBlock(TGUIInterface* interface_);
	~TGUIStyleBlock() override;

	TClass& GetClass() const override;

	bool Load(PPropertyReader* reader) override;
	bool Save(PPropertyWriter* writer) override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIInterface* m_pInterface;
};

// "[dialog]": a widget with its children, and the versions of the game it is for.
class TGUIDialogBlock : public PPropertyBlock
{
public:
	explicit TGUIDialogBlock(TGUIInterface* interface_);
	~TGUIDialogBlock() override;

	TClass& GetClass() const override;

	bool Load(PPropertyReader* reader) override;
	bool Save(PPropertyWriter* writer) override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUI_DATA static bool sm_bInitialisedStatics;
	TGUI_DATA static TPCString sm_psSkuFunction;

	TGUIInterface* m_pInterface;
};

// "[strings]": texts for the locale, by name.
class TGUIStringBlock : public PPropertyBlock
{
public:
	explicit TGUIStringBlock(TGUIInterface* interface_);
	~TGUIStringBlock() override;

	TClass& GetClass() const override;

	bool Load(PPropertyReader* reader) override;
	bool Save(PPropertyWriter* writer) override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIInterface* m_pInterface;
};

JPOG_ASSERT_SIZE(TGUITextureBlock, 0x14);

} // namespace Toshi

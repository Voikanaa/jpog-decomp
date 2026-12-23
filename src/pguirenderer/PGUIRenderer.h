#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"

namespace Toshi
{

class TGUIScreen;
class TTextureResource;
class TViewport;

} // namespace Toshi

// The GUI drawn through TRenderInterface (PGUIRenderer.dll). Declarations only; the virtual order
// matches the original vtables (symbols/vtables.csv).

class PGUITRDisplayContext;

// GUI textures: sprite materials of the loaded material libraries, or `.ppm` files.
class PGUITRTextureFactory : public Toshi::TGUITextureFactory
{
public:
	PGUITRTextureFactory();
	~PGUITRTextureFactory() override;
	Toshi::TClass& GetClass() const override;
	short GetTextureID(const Toshi::TPCString& name) override;
	short FindTextureID(const Toshi::TPCString& name) override;
	const Toshi::TPCString& GetTextureName(short id) const override;
	short GetTextureWidth(short id) const override;
	short GetTextureHeight(short id) const override;
	bool GetTextureFlag(short id, TextureFlag flag) const override;
	void SetTextureFlag(short id, TextureFlag flag, bool value) override;
	short GetFirstTextureID() const override;
	short GetNextTextureID(short id) const override;
	virtual short ReserveTextureID(const Toshi::TPCString& name);
	virtual bool IsTextureIDValid(short id) const;
	virtual Toshi::TTextureResource* LoadTTexture(const Toshi::TPCString& name, int& width, int& height);

	void SetTextureRoot(const Toshi::TCString& root);
	// Looks the textures' materials up again after a material library was loaded or unloaded.
	void ResolveMaterials();

	TIMPORT_DATA static Toshi::TClass m_sClass;

protected:
	unsigned char m_aTextures[0x10];
	Toshi::TCString m_oTextureRoot; // +0x14
	PGUITRDisplayContext* m_pDisplayContext;
};

JPOG_ASSERT_SIZE(PGUITRTextureFactory, 0x20);

class PGUITRFontFactory : public Toshi::TGUIFontFactory
{
public:
	PGUITRFontFactory();
	~PGUITRFontFactory() override;
	Toshi::TClass& GetClass() const override;
	int GetFontID(const Toshi::TPCString& name) override;
	int FindFontID(const Toshi::TPCString& name) override;
	const Toshi::TPCString& GetFontName(int id) const override;
	bool IsFontIDValid(int id) const override;

private:
	unsigned char m_aFonts[0x10];
	PGUITRDisplayContext* m_pDisplayContext;
};

JPOG_ASSERT_SIZE(PGUITRFontFactory, 0x18);

// Owns the two factories it is created with.
class PGUITRDisplayContext final : public Toshi::TGUIDisplayContext
{
public:
	PGUITRDisplayContext();
	~PGUITRDisplayContext() override;
	Toshi::TClass& GetClass() const override;

	void Create(Toshi::TManagedPtr<Toshi::TRenderInterface> renderer, PGUITRTextureFactory* textures,
	            PGUITRFontFactory* fonts);

private:
	unsigned char m_aUnknown210[0x8AC];
};

JPOG_ASSERT_SIZE(PGUITRDisplayContext, 0xABC);

// Paints a screen when its viewport renders. Several objects can share one screen: the one with
// the lowest order starts painting, the next ones go on where it stopped. The engine creates it.
class PGUITRRenderObject final : public Toshi::TResource
{
public:
	Toshi::TClass& GetClass() const override;
	void OnDestroy() override;
	virtual bool Create(int order);
	using Toshi::TResource::Create;

	Toshi::TViewport* SetViewport(Toshi::TViewport* viewport); // returns the new one
	Toshi::TGUIScreen* SetScreen(Toshi::TGUIScreen* screen);   // returns the old one

private:
	unsigned char m_aUnknown30[0x64];
};

JPOG_ASSERT_SIZE(PGUITRRenderObject, 0x94);

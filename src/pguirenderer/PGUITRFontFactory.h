#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/strings/TCStringPool.h"

class PGUITRDisplayContext;

// The names of the GUI's fonts by number (PGUIRenderer.dll). The glyphs are in TGUIFont.
class PGUITRFontFactory : public Toshi::TGUIFontFactory
{
public:
	class Font
	{
	public:
		Font();
		explicit Font(const Toshi::TPCString& name);
		~Font();
		Font& operator=(const Font& other);

		const Toshi::TPCString& GetName() const;

	private:
		Toshi::TPCString m_oName;
	};

	PGUITRFontFactory();
	~PGUITRFontFactory() override;
	void Create(PGUITRDisplayContext* context);

	Toshi::TClass& GetClass() const override;
	int GetFontID(const Toshi::TPCString& name) override; // a new number if the name is new
	int FindFontID(const Toshi::TPCString& name) override;
	const Toshi::TPCString& GetFontName(int id) const override;
	virtual bool IsFontIDValid(int id) const;

	Font* GetFont(int id) const;
	int GetFontCount() const;

	PGUIRENDERER_DATA static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TArray<Font*> m_aFonts{10, 0};
	PGUITRDisplayContext* m_pDisplayContext = nullptr;
};

JPOG_ASSERT_SIZE(PGUITRFontFactory, 0x18);

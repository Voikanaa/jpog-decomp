#pragma once

#include "common/abi.h"
#include "pguirenderer/PGUITRTextureFactory.h"

// The game's GUI textures (SimJP.exe).
class AGUITextureFactory : public PGUITRTextureFactory
{
public:
	AGUITextureFactory();
	~AGUITextureFactory() override;

	Toshi::TClass& GetClass() const override;
	Toshi::TTextureResource* LoadTTexture(const Toshi::TPCString& name, int& width, int& height) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AGUITextureFactory, 0x20);

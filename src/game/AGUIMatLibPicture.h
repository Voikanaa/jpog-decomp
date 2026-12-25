#pragma once

#include "game/AGUIPicture.h"

// A picture whose textures are in a material library of its own, `name.tml`, with 32-bit textures, or `name16.tml` with
// 16-bit ones (SimJP.exe). The materials are called `name_1` to `name_6`.
class AGUIMatLibPicture : public AGUIPicture
{
public:
	AGUIMatLibPicture();
	~AGUIMatLibPicture() override;

	Toshi::TClass& GetClass() const override;
	using AGUIPicture::Create;
	void Flush() override;
	void Cache() override;
	virtual void Create(Toshi::TSpriteShader* shader);

	// Only frees the old picture: Cache loads the new one.
	void SetFile(const char* file);

	static Toshi::TClass m_sClass;

protected:
	void LoadMaterialLibrary();
	void UnloadMaterialLibrary();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static constexpr unsigned int NOT_LOADED = 0xFFFFFFFFu;

	unsigned int m_uiLibrary = NOT_LOADED;
	Toshi::TCString m_oName; // the file's, without the folder and the extension
};

JPOG_ASSERT_SIZE(AGUIMatLibPicture, 0x2C);

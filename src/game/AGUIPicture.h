#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/strings/TCString.h"

namespace Toshi
{
class TMaterial;
class TSpriteShader;
} // namespace Toshi

// A picture that fills the screen, behind the GUI (SimJP.exe). As textures were at most 256 wide, it is split into
// tiles.
class AGUIPicture : public Toshi::TObject
{
public:
	AGUIPicture();
	~AGUIPicture() override;

	Toshi::TClass& GetClass() const override;
	void Delete() override;
	virtual void Create(const char* file, Toshi::TSpriteShader* shader);
	virtual void Render();
	virtual void Flush() = 0; // frees the textures
	virtual void Cache() = 0; // loads them

	Toshi::TCString& GetFileName();

	static Toshi::TClass m_sClass;

protected:
	// Where each texture goes. They overlap by a pixel.
	struct SplitRule
	{
		float m_fX0;
		float m_fX1;
		float m_fY0;
		float m_fY1;
		float m_fU0;
		float m_fU1;
		float m_fV0;
		float m_fV1;
		int m_iTexture;
		int m_aiUnused[2];
	};

	struct Texture
	{
		Toshi::TMaterial* m_pMaterial;
		int m_iUnused;
	};

	struct Tile
	{
		float m_fX0;
		float m_fY0;
		float m_fX1;
		float m_fY1;
		float m_fU0;
		float m_fV0;
		float m_fU1;
		float m_fV1;
		Texture* m_pTexture;
	};

	static const SplitRule split_rules[];
	static const int split_tile_count;
	static const int split_texture_count;
	static const int split_texture_size[][2]; // unused

	int m_iUnused = 0;
	short m_sTiles = 0; // 0 while nothing is loaded
	short m_sTextures = 0;
	Tile* m_pTiles = nullptr;
	Texture* m_pTextures = nullptr;
	Toshi::TCString m_oFile;
	Toshi::TSpriteShader* m_pShader = nullptr;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AGUIPicture, 0x20);

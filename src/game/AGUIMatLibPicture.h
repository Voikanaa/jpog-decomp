#pragma once

#include "toshi/kernel/strings/TCString.h"

namespace Toshi
{
class TMaterial;
class TSpriteShader;
} // namespace Toshi

// A picture that fills the screen, behind the GUI (SimJP.exe). It is a material library of its own
// with six textures. The original's base class AGUIPicture is merged into it.
class AGUIMatLibPicture
{
public:
	explicit AGUIMatLibPicture(Toshi::TSpriteShader* shader);
	~AGUIMatLibPicture();
	AGUIMatLibPicture(const AGUIMatLibPicture&) = delete;
	AGUIMatLibPicture& operator=(const AGUIMatLibPicture&) = delete;

	// Switches to another `.tml` file; an empty name shows nothing.
	void SetFile(const Toshi::TCString& file);
	void Render();

private:
	void Load();
	void Unload();

	static constexpr int TILE_COUNT = 6;
	static constexpr unsigned int NOT_LOADED = 0xFFFFFFFFu;

	Toshi::TSpriteShader* m_pShader;
	Toshi::TCString m_oFile;
	unsigned int m_uiLibrary = NOT_LOADED;
	Toshi::TMaterial* m_apMaterials[TILE_COUNT] = {};
};

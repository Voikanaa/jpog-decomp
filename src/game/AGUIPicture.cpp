#include "game/AGUIPicture.h"

#include "game/UnitLink.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSpriteShader.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AGUIPicture, TObject)

const AGUIPicture::SplitRule AGUIPicture::split_rules[] = {
    {0.0f, 256.0f, 0.0f, 256.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0, {}},
    {255.0f, 511.0f, 0.0f, 256.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1, {}},
    {510.0f, 638.0f, 0.0f, 256.0f, 0.0f, 1.0f, 0.0f, 1.0f, 2, {}},
    {0.0f, 256.0f, 255.0f, 447.0f, 0.0f, 1.0f, 0.0f, 0.75f, 3, {}},
    {255.0f, 511.0f, 255.0f, 447.0f, 0.0f, 1.0f, 0.0f, 0.75f, 4, {}},
    {510.0f, 638.0f, 255.0f, 447.0f, 0.0f, 1.0f, 0.0f, 0.75f, 5, {}},
};
const int AGUIPicture::split_tile_count = 6;
const int AGUIPicture::split_texture_count = 6;
const int AGUIPicture::split_texture_size[][2] = {{256, 256}, {256, 256}, {128, 256},
                                                  {256, 256}, {256, 256}, {128, 256}};

AGUIPicture::AGUIPicture()
{
}

AGUIPicture::~AGUIPicture()
{
}

void AGUIPicture::Delete()
{
	Flush();
	delete this;
}

void AGUIPicture::Create(const char* file, Toshi::TSpriteShader* shader)
{
	m_oFile = file;
	m_pShader = shader;
	Cache();
}

void AGUIPicture::Render()
{
	constexpr float WIDTH = 638.0f;
	constexpr float HEIGHT = 447.0f;
	constexpr float DEPTH = -10.0f;
	const Toshi::TGUIScreen* screen = jpog::GetGUIScreen();
	const float scaleX = static_cast<float>(screen->GetWidth()) / WIDTH;
	const float scaleY = static_cast<float>(screen->GetHeight()) / HEIGHT;
	for (int i = 0; i < m_sTiles; ++i)
	{
		const Tile& tile = m_pTiles[i];
		m_pShader->SetColour(Toshi::TGUIColour());
		m_pShader->SetMaterial(static_cast<Toshi::TSpriteMaterial*>(tile.m_pTexture->m_pMaterial));
		m_pShader->RenderTexturedRectangle(tile.m_fX0 * scaleX + -0.5f, tile.m_fY0 * scaleY + -0.5f,
		                                   tile.m_fX1 * scaleX + -0.5f, tile.m_fY1 * scaleY + -0.5f, DEPTH, tile.m_fU0,
		                                   tile.m_fV0, tile.m_fU1, tile.m_fV1);
	}
}

Toshi::TCString& AGUIPicture::GetFileName()
{
	return m_oFile;
}

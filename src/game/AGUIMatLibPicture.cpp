#include "game/AGUIMatLibPicture.h"

#include "game/AApplication.h"
#include "game/AGUISystem.h"
#include "game/AOptionLogic.h"
#include "game/AOptions.h"
#include "game/ARootTask.h"
#include "toshi/render/TMaterialLibraryManager.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSpriteShader.h"

using namespace Toshi;

namespace
{

constexpr float kPictureWidth = 638.0f;
constexpr float kPictureHeight = 447.0f;
constexpr float kDepth = -10.0f;

// Where each texture goes (AGUIPicture::split_rules). The textures overlap by a pixel.
struct Tile
{
	float x0;
	float x1;
	float y0;
	float y1;
	float v1;
};

constexpr Tile kTiles[] = {
    {0.0f, 256.0f, 0.0f, 256.0f, 1.0f},      {255.0f, 511.0f, 0.0f, 256.0f, 1.0f},
    {510.0f, 638.0f, 0.0f, 256.0f, 1.0f},    {0.0f, 256.0f, 255.0f, 447.0f, 0.75f},
    {255.0f, 511.0f, 255.0f, 447.0f, 0.75f}, {510.0f, 638.0f, 255.0f, 447.0f, 0.75f},
};

bool Use16BitTextures()
{
	AOptionLogic logic;
	AOptionLogic::LMH quality;
	logic.GetOption(AOptionLogic::OPTION_TEXTUREQUALITY, quality);
	int screenDepth = 32;
	g_oTheApp.GetRootTask()->GetOptions()->GetOption("ScreenDepth", screenDepth);
	return screenDepth == 16 || !TRenderInterface::GetInterface()->Supports32BitTextures() ||
	       quality != AOptionLogic::LMH_HIGH;
}

} // namespace

AGUIMatLibPicture::AGUIMatLibPicture(TSpriteShader* shader) : m_pShader(shader)
{
}

AGUIMatLibPicture::~AGUIMatLibPicture()
{
	Unload();
}

void AGUIMatLibPicture::SetFile(const TCString& file)
{
	if (m_oFile == file)
		return;
	Unload();
	m_oFile = file;
	if (!m_oFile.IsEmpty())
		Load();
}

// `name.tml` has 32-bit textures and `name16.tml` 16-bit ones; the materials are `name_1` to `name_6`.
void AGUIMatLibPicture::Load()
{
	TMaterialLibraryManager* manager = TRenderInterface::GetInterface()->GetMaterialLibraryManager();
	const int slash = m_oFile.FindReverse('/', -1);
	const int dot = m_oFile.FindReverse('.', -1);
	if (Use16BitTextures())
	{
		const TCString file16 = m_oFile.Mid(0, dot) + "16" + m_oFile.Mid(dot, m_oFile.Length() - dot);
		m_uiLibrary = manager->LoadMaterialLibrary(file16);
	}
	if (m_uiLibrary == NOT_LOADED)
		m_uiLibrary = manager->LoadMaterialLibrary(m_oFile);
	const TCString name = m_oFile.Mid(slash + 1, dot - slash - 1);
	for (int i = 0; i < TILE_COUNT; i++)
	{
		TCString material;
		material.Format("%s_%d", static_cast<const char*>(name), i + 1);
		m_apMaterials[i] = manager->GetMaterial(material);
	}
}

void AGUIMatLibPicture::Unload()
{
	if (m_uiLibrary != NOT_LOADED)
		TRenderInterface::GetInterface()->GetMaterialLibraryManager()->UnloadMaterialLibrary(m_uiLibrary);
	m_uiLibrary = NOT_LOADED;
}

void AGUIMatLibPicture::Render()
{
	if (m_uiLibrary == NOT_LOADED)
		return;
	const TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
	const float scaleX = static_cast<float>(screen->GetWidth()) / kPictureWidth;
	const float scaleY = static_cast<float>(screen->GetHeight()) / kPictureHeight;
	m_pShader->SetColour(TGUIColour{0xFF, 0xFF, 0xFF, 0xFF});
	for (int i = 0; i < TILE_COUNT; i++)
	{
		const Tile& tile = kTiles[i];
		m_pShader->SetMaterial(static_cast<TSpriteMaterial*>(m_apMaterials[i]));
		m_pShader->RenderTexturedRectangle(tile.x0 * scaleX - 0.5f, tile.y0 * scaleY - 0.5f, tile.x1 * scaleX - 0.5f,
		                                   tile.y1 * scaleY - 0.5f, kDepth, 0.0f, 0.0f, 1.0f, tile.v1);
	}
}

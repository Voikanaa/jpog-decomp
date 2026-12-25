#include "game/AGUIMatLibPicture.h"

#include "game/AOptionLogic.h"
#include "game/AOptions.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TMaterialLibraryManager.h"
#include "toshi/render/TRenderInterface.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TRenderInterface;

JPOG_DEFINE_CLASS(AGUIMatLibPicture, AGUIPicture)

AGUIMatLibPicture::AGUIMatLibPicture()
{
}

AGUIMatLibPicture::~AGUIMatLibPicture()
{
}

void AGUIMatLibPicture::Flush()
{
	if (m_sTiles == 0)
		return;
	delete[] m_pTextures;
	m_pTextures = nullptr;
	m_sTextures = 0;
	delete[] m_pTiles;
	m_pTiles = nullptr;
	m_sTiles = 0;
	UnloadMaterialLibrary();
}

void AGUIMatLibPicture::Cache()
{
	if (m_sTiles > 0 || m_oFile.GetString(0) == nullptr)
		return;
	m_sTiles = static_cast<short>(split_tile_count);
	m_pTiles = new Tile[split_tile_count]();
	m_sTextures = static_cast<short>(split_texture_count);
	m_pTextures = new Texture[split_texture_count]();
	LoadMaterialLibrary();
	TCString material;
	for (int i = 0; i < m_sTextures; ++i)
	{
		material.Format("%s_%d", m_oName.GetString(0), i + 1);
		m_pTextures[i].m_pMaterial =
		    TRenderInterface::GetInterface()->GetMaterialLibraryManager()->GetMaterial(material.GetString(0));
		m_pTextures[i].m_iUnused = 0;
	}
	for (int i = 0; i < m_sTiles; ++i)
	{
		const SplitRule& rule = split_rules[i];
		m_pTiles[i] = {rule.m_fX0, rule.m_fY0, rule.m_fX1,
		               rule.m_fY1, rule.m_fU0, rule.m_fV0,
		               rule.m_fU1, rule.m_fV1, &m_pTextures[rule.m_iTexture]};
	}
}

void AGUIMatLibPicture::Create(Toshi::TSpriteShader* shader)
{
	m_pShader = shader;
}

void AGUIMatLibPicture::SetFile(const char* file)
{
	if (m_oFile != file)
		Flush();
	m_oFile = file;
	if (m_oFile.IsEmpty())
		return;
	const int slash = m_oFile.FindReverse('/', -1);
	const int dot = m_oFile.FindReverse('.', -1);
	m_oName = m_oFile.Mid(slash + 1, dot - slash - 1);
}

void AGUIMatLibPicture::LoadMaterialLibrary()
{
	TRenderInterface* renderer = TRenderInterface::GetInterface();
	AOptionLogic logic;
	int depth = 0; // the original doesn't set it
	AOptionLogic::LMH quality = AOptionLogic::LMH_LOW;
	AOptions::GetOptions()->GetOption("ScreenDepth", depth);
	logic.GetOption(AOptionLogic::OPTION_TEXTUREQUALITY, quality);
	const bool is16Bit = depth == 16 || !renderer->Supports32BitTextures() || quality != AOptionLogic::LMH_HIGH;
	if (is16Bit)
	{
		const int dot = m_oFile.FindReverse('.', -1);
		const TCString file = m_oFile.Mid(0, dot) + TCString("16") + m_oFile.Mid(dot, m_oFile.Length());
		m_uiLibrary = renderer->GetMaterialLibraryManager()->LoadMaterialLibrary(file);
	}
	if (m_uiLibrary == NOT_LOADED || !is16Bit)
		m_uiLibrary = renderer->GetMaterialLibraryManager()->LoadMaterialLibrary(m_oFile.GetString(0));
}

void AGUIMatLibPicture::UnloadMaterialLibrary()
{
	TRenderInterface::GetInterface()->GetMaterialLibraryManager()->UnloadMaterialLibrary(m_uiLibrary);
	m_uiLibrary = NOT_LOADED;
}

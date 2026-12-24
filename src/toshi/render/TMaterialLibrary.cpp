#include "toshi/render/TMaterialLibrary.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TMaterialLibraryManager.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSpriteShader.h"

#include <iterator>
#include <memory>

namespace Toshi
{

namespace
{

constexpr unsigned int kMagic = 0x314C4D54; // "TML1"
constexpr int kNameLength = 32;

enum MaterialFlags : unsigned int
{
	MATERIAL_FLAG_1 = 0x0001, // becomes the material's flag 1
	MATERIAL_BLEND_1 = 0x0004,
	MATERIAL_BLEND_4 = 0x0008,
	MATERIAL_BLEND_3 = 0x0010,
	MATERIAL_KIND = 0xF000,
	MATERIAL_KIND_SKIN = 0x0000,
	MATERIAL_KIND_TERRAIN = 0x1000,
	MATERIAL_KIND_TERRAIN_DECAL = 0x2000,
	MATERIAL_KIND_SYSTEM = 0x3000,
	MATERIAL_KIND_SPRITE = 0x4000,
};

template <class T> bool ReadValue(TFile* file, T& value)
{
	return file->Read(&value, sizeof(value)) == static_cast<int>(sizeof(value));
}

// Reads the indices of a material's textures. The original doesn't check them or their number.
template <int Size>
bool ReadTextures(TFile* file, int count, TTextureResource* const* libraryTextures, unsigned int numLibraryTextures,
                  TTextureResource* (&textures)[Size])
{
	if (count > Size)
		return false;
	for (int i = 0; i < count; ++i)
	{
		unsigned int index;
		if (!ReadValue(file, index) || index >= numLibraryTextures)
			return false;
		textures[i] = libraryTextures[index];
	}
	return true;
}

int BlendMode(unsigned int flags)
{
	if ((flags & MATERIAL_BLEND_1) != 0)
		return 1;
	if ((flags & MATERIAL_BLEND_4) != 0)
		return 4;
	return (flags & MATERIAL_BLEND_3) != 0 ? 3 : 0;
}

struct TextureHeader
{
	unsigned int uiIndex;
	unsigned int uiSize;
	unsigned short uiFlags;
	unsigned short uiUnknownA;
	unsigned int uiUnknownC;
	unsigned short uiFormat;
	unsigned short uiWidth;
	unsigned short uiHeight;
	unsigned short uiUnknown16;
	unsigned int uiUnknown18;
};
static_assert(sizeof(TextureHeader) == 0x1C);

} // namespace

const TTEXTURERESOURCEFORMAT TMaterialLibrary::gs_aRemapFormat[11] = {
    TEXTUREFORMAT_A8R8G8B8,
    static_cast<TTEXTURERESOURCEFORMAT>(2),
    TEXTUREFORMAT_A1R5G5B5,
    static_cast<TTEXTURERESOURCEFORMAT>(0),
    static_cast<TTEXTURERESOURCEFORMAT>(0),
    static_cast<TTEXTURERESOURCEFORMAT>(0),
    static_cast<TTEXTURERESOURCEFORMAT>(4), // a whole DDS file
    static_cast<TTEXTURERESOURCEFORMAT>(5),
    static_cast<TTEXTURERESOURCEFORMAT>(0),
    static_cast<TTEXTURERESOURCEFORMAT>(0), // only gui_Japanese.tml has it, so that library doesn't load
    static_cast<TTEXTURERESOURCEFORMAT>(8),
};

TMaterialLibrary::TMaterialLibrary(TMaterialLibraryManager* manager)
    : m_pManager(manager), m_uiNumTextures(0), m_ppTextures(nullptr), m_uiNumMaterials(0), m_ppMaterialNames(nullptr),
      m_ppMaterials(nullptr), m_pNameData(nullptr), m_uiHandle(0)
{
}

TMaterialLibrary::~TMaterialLibrary() = default;

bool TMaterialLibrary::Create(const char* path)
{
	TFile* file = TFile::Create(TCString(path), 1);
	const bool loaded = file != nullptr && ReadHeader(file) && LoadTextures(file) && LoadMaterials(file);
	TFile::Destroy(file);
	if (!loaded)
		Destroy();
	return loaded;
}

// The original crashes here if only a part of the library was loaded.
void TMaterialLibrary::Destroy()
{
	if (m_ppMaterials != nullptr)
	{
		for (unsigned int i = 0; i < m_uiNumMaterials; ++i)
		{
			if (m_ppMaterials[i] != nullptr)
				m_ppMaterials[i]->DestroyResource();
		}
	}
	m_uiNumMaterials = 0;
	delete[] m_ppMaterialNames;
	m_ppMaterialNames = nullptr;
	delete[] m_ppMaterials;
	m_ppMaterials = nullptr;
	delete[] m_pNameData;
	m_pNameData = nullptr;
	if (m_ppTextures != nullptr)
	{
		for (unsigned int i = 0; i < m_uiNumTextures; ++i)
		{
			if (m_ppTextures[i] != nullptr)
				m_ppTextures[i]->DestroyResource();
		}
	}
	m_uiNumTextures = 0;
	delete[] m_ppTextures;
	m_ppTextures = nullptr;
}

TMaterial* TMaterialLibrary::GetMaterial(const char* name)
{
	const int index = GetIndexForName(name, m_ppMaterialNames, static_cast<int>(m_uiNumMaterials));
	return index >= 0 ? m_ppMaterials[index] : nullptr;
}

TTextureResource* TMaterialLibrary::GetTexture(int index)
{
	return m_ppTextures[index];
}

int TMaterialLibrary::GetIndexForName(const char* name, char** names, int count)
{
	int low = 0;
	int high = count;
	while (low < high)
	{
		if (high == low + 1)
			return TSystem::StringCompareNoCase(name, names[low], kNameLength) == 0 ? low : -1;
		const int middle = ((high - low) >> 1) + low;
		const int order = TSystem::StringCompareNoCase(name, names[middle], kNameLength);
		if (order == 0)
			return middle;
		if (order > 0)
			low = middle;
		else
			high = middle;
	}
	return -1;
}

bool TMaterialLibrary::ReadHeader(TFile* file)
{
	unsigned int header[2];
	return ReadValue(file, header) && header[0] == kMagic && header[1] == 0;
}

bool TMaterialLibrary::LoadTextures(TFile* file)
{
	if (!ReadValue(file, m_uiNumTextures))
		return false;
	m_ppTextures = new TTextureResource*[m_uiNumTextures]();
	for (unsigned int i = 0; i < m_uiNumTextures; ++i)
	{
		if (!LoadTexture(static_cast<int>(i), file))
			return false;
	}
	return true;
}

// The original doesn't check the index and the format it reads.
bool TMaterialLibrary::LoadTexture(int, TFile* file)
{
	TextureHeader header;
	if (!ReadValue(file, header) || header.uiIndex >= m_uiNumTextures)
		return false;
	constexpr auto kTextureFactory = static_cast<TRenderInterface::SYSRESOURCES>(18);
	auto* factory = static_cast<TTextureFactory*>(TRenderInterface::s_Interface->GetSystemResource(kTextureFactory));
	const auto data = std::make_unique<unsigned char[]>(header.uiSize);
	if (file->Read(data.get(), static_cast<int>(header.uiSize)) != static_cast<int>(header.uiSize))
		return false;
	if (header.uiFormat >= std::size(gs_aRemapFormat) || gs_aRemapFormat[header.uiFormat] == 0)
		return false;
	TTextureResource* texture = factory->CreateEx(data.get(), header.uiSize, header.uiWidth, header.uiHeight, 0,
	                                              gs_aRemapFormat[header.uiFormat], (header.uiFlags & 2) == 0 ? 1 : 0);
	m_ppTextures[header.uiIndex] = texture;
	return texture != nullptr;
}

bool TMaterialLibrary::LoadMaterials(TFile* file)
{
	if (!ReadValue(file, m_uiNumMaterials))
		return false;
	m_ppMaterialNames = new char*[m_uiNumMaterials];
	m_ppMaterials = new TMaterial*[m_uiNumMaterials]();
	const int size = static_cast<int>(m_uiNumMaterials * kNameLength);
	m_pNameData = new char[m_uiNumMaterials * kNameLength];
	if (file->Read(m_pNameData, size) != size)
		return false;
	for (unsigned int i = 0; i < m_uiNumMaterials; ++i)
		m_ppMaterialNames[i] = m_pNameData + i * kNameLength;
	for (unsigned int i = 0; i < m_uiNumMaterials; ++i)
	{
		if (!LoadMaterial(static_cast<int>(i), file))
			return false;
	}
	return true;
}

bool TMaterialLibrary::LoadMaterial(int index, TFile* file)
{
	TMLDISKMATERIALHEADER header;
	if (!ReadValue(file, header))
		return false;
	switch (header.uiFlags & MATERIAL_KIND)
	{
	case MATERIAL_KIND_SKIN:
		return LoadSkinMaterial(index, file, header);
	case MATERIAL_KIND_TERRAIN:
		return LoadTerrainMaterial(index, file, header);
	case MATERIAL_KIND_TERRAIN_DECAL:
		return LoadTerrainDecalMaterial(index, file, header);
	case MATERIAL_KIND_SYSTEM:
		return LoadSystemMaterial(index, file, header);
	case MATERIAL_KIND_SPRITE:
		return LoadSpriteMaterial(index, file, header);
	default:
		return false;
	}
}

// The loaders keep the material in the library before reading its textures, so that a broken
// library frees it; the original loses it.
bool TMaterialLibrary::LoadSkinMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header)
{
	auto* shader = static_cast<TSkinShader*>(m_pManager->GetShader(TMaterialLibraryManager::SHADER_SKIN));
	TSkinMaterial* material = shader->CreateMaterial(m_ppMaterialNames[index]);
	if (material == nullptr)
		return false;
	m_ppMaterials[index] = material;
	const int blendMode = BlendMode(header.uiFlags);
	material->SetBlendMode(blendMode);
	material->SetNumTextures(header.uiNumTextures);
	if (!ReadTextures(file, header.uiNumTextures, m_ppTextures, m_uiNumTextures, material->m_apTextures))
		return false;
	material->SetFlags((blendMode != 0 ? 2 : 0) | (header.uiFlags & MATERIAL_FLAG_1));
	material->InitAlphaMaterial();
	return true;
}

// No library of the game has terrain, decal or system materials.
bool TMaterialLibrary::LoadTerrainMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header)
{
	auto* shader = static_cast<TTerrainShader*>(m_pManager->GetShader(TMaterialLibraryManager::SHADER_TERRAIN));
	TTerrainMaterial* material = shader->CreateMaterial(nullptr);
	if (material == nullptr)
		return false;
	m_ppMaterials[index] = material;
	material->Create();
	material->SetNumTextures(header.uiNumTextures);
	return ReadTextures(file, header.uiNumTextures, m_ppTextures, m_uiNumTextures, material->m_apTextures);
}

bool TMaterialLibrary::LoadTerrainDecalMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header)
{
	auto* shader = static_cast<TTerrainShader*>(m_pManager->GetShader(TMaterialLibraryManager::SHADER_TERRAIN_DECAL));
	TTerrainMaterial* material = shader->CreateDecalMaterial(nullptr);
	if (material == nullptr)
		return false;
	m_ppMaterials[index] = material;
	material->Create();
	material->SetNumTextures(header.uiNumTextures);
	return ReadTextures(file, header.uiNumTextures, m_ppTextures, m_uiNumTextures, material->m_apTextures);
}

// The original takes the skin shader and calls it as a system shader, which can't work.
bool TMaterialLibrary::LoadSystemMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header)
{
	auto* shader = static_cast<TSysShader*>(m_pManager->GetShader(TMaterialLibraryManager::SHADER_SYSTEM));
	TSysMaterial* material = shader->CreateMaterial(nullptr);
	if (material == nullptr)
		return false;
	m_ppMaterials[index] = material;
	material->Create(BlendMode(header.uiFlags));
	// The original forgets this, and Create() ignores the mode. No library of the game has such materials.
	material->SetBlendMode(BlendMode(header.uiFlags));
	material->SetNumTextures(header.uiNumTextures);
	if (!ReadTextures(file, header.uiNumTextures, m_ppTextures, m_uiNumTextures, material->m_apTextures))
		return false;
	material->SetFlags(header.uiFlags & MATERIAL_FLAG_1);
	return true;
}

bool TMaterialLibrary::LoadSpriteMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header)
{
	auto* shader = static_cast<TSpriteShader*>(m_pManager->GetShader(TMaterialLibraryManager::SHADER_SPRITE));
	TSpriteMaterial* material = shader->CreateMaterial(nullptr);
	if (material == nullptr)
		return false;
	m_ppMaterials[index] = material;
	material->SetNumTextures(header.uiNumTextures);
	TTextureResource* textures[1] = {};
	if (!ReadTextures(file, header.uiNumTextures, m_ppTextures, m_uiNumTextures, textures))
		return false;
	if (textures[0] != nullptr)
	{
		material->m_pTexture = textures[0];
		textures[0]->SetAddressModeMode(TTextureResource::ADDRESSMODE_CLAMP);
	}
	material->SetBlendMode(BlendMode(header.uiFlags));
	return true;
}

} // namespace Toshi

#include "pguirenderer/PGUITRTextureFactory.h"

#include "pguirenderer/PGUITRDisplayContext.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TMaterialLibraryManager.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSpriteShader.h"
#include "toshi/render/TTextureResource.h"

#include <bit>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace Toshi;

namespace
{

constexpr int FIRST_TEXTURES = 200;
constexpr int MAX_TEXTURE_SIZE = 20000;
constexpr unsigned int TEXTURE_FLAG_16_BIT = 8; // A1R5G5B5
constexpr unsigned int TEXTURE_FLAG_32_BIT = 0x20;

// A cursor in a `.ppm` file. The original also reads beyond the end of a broken file.
class PPMHeader
{
public:
	PPMHeader(const unsigned char* data, int size) : m_pData(data), m_iSize(size) {}

	int GetPosition() const { return m_iPosition; }

	void SkipMagicAndComments()
	{
		m_iPosition = 2;
		do
		{
			while (m_iPosition < m_iSize && m_pData[m_iPosition] != '\n')
				++m_iPosition;
			++m_iPosition;
		} while (m_iPosition < m_iSize && m_pData[m_iPosition] == '#');
	}

	// A number and the space after it; 0 if there is none.
	int ReadNumber()
	{
		constexpr int MAX_DIGITS = 9;
		char text[MAX_DIGITS + 1];
		for (int i = 0; i <= MAX_DIGITS && m_iPosition < m_iSize; ++i)
		{
			const unsigned char character = m_pData[m_iPosition++];
			if (std::isspace(character))
			{
				text[i] = '\0';
				return std::atoi(text);
			}
			text[i] = static_cast<char>(character);
		}
		return 0;
	}

private:
	const unsigned char* m_pData;
	int m_iSize;
	int m_iPosition = 0;
};

bool IsTextureSize(int size)
{
	return size > 0 && size <= MAX_TEXTURE_SIZE && std::has_single_bit(static_cast<unsigned int>(size));
}

} // namespace

JPOG_DEFINE_CLASS(PGUITRTextureFactory, TGUITextureFactory)

PGUITRTextureFactory::Texture::Texture(const TPCString& name, PGUITRTextureFactory* factory, bool validate)
    : m_oName(name), m_pFactory(factory)
{
	if (validate)
		Validate();
}

PGUITRTextureFactory::Texture::Texture(const TPCString& name, PGUITRTextureFactory* factory, TSpriteMaterial* material,
                                       int width, int height)
    : m_oName(name), m_pFactory(factory), m_pMaterial(material), m_iWidth(width), m_iHeight(height)
{
	Validate();
}

PGUITRTextureFactory::Texture::~Texture()
{
	Invalidate();
}

void PGUITRTextureFactory::Texture::Validate()
{
	if (m_oName.IsEmpty())
		return;
	static const TClass* s_pMaterialClass = TClass::Find("TSpriteMaterialHAL", nullptr);
	TMaterialLibraryManager* libraries = TRenderInterface::GetRenderer()->GetMaterialLibraryManager();
	TMaterial* material = libraries->GetMaterial(m_oName->GetString(0));
	if (material == nullptr || s_pMaterialClass == nullptr || !material->IsA(*s_pMaterialClass))
	{
		m_pMaterial = nullptr;
		return;
	}
	m_pMaterial = static_cast<TSpriteMaterial*>(material);
	// The original crashes if the material has no texture.
	if (m_pMaterial->m_pTexture == nullptr)
		return;
	m_iWidth = m_pMaterial->m_pTexture->GetWidth();
	m_iHeight = m_pMaterial->m_pTexture->GetHeight();
}

void PGUITRTextureFactory::Texture::Invalidate()
{
	if (!m_oName.IsEmpty())
		return;
	if (m_pMaterial != nullptr)
	{
		m_pMaterial->DestroyResource();
		m_pMaterial = nullptr;
	}
	if (m_pTexture != nullptr)
	{
		m_pTexture->DestroyResource();
		m_pTexture = nullptr;
	}
}

bool PGUITRTextureFactory::Texture::IsValidated()
{
	return m_pMaterial != nullptr;
}

const TPCString& PGUITRTextureFactory::Texture::GetName() const
{
	return m_oName;
}

TSpriteMaterial* PGUITRTextureFactory::Texture::GetMaterial() const
{
	return m_pMaterial;
}

int PGUITRTextureFactory::Texture::GetWidth()
{
	return m_iWidth;
}

int PGUITRTextureFactory::Texture::GetHeight()
{
	return m_iHeight;
}

bool PGUITRTextureFactory::Texture::GetFlag(TextureFlag flag) const
{
	return (m_iFlags & flag) != 0;
}

// Quirk `gui-texture-flag`: false clears all the other flags instead of the given one. Nothing in the game uses them.
void PGUITRTextureFactory::Texture::SetFlag(TextureFlag flag, bool value)
{
	if (value)
		m_iFlags |= flag;
	else
		m_iFlags &= flag;
}

void PGUITRTextureFactory::Texture::SetMaterial(TSpriteMaterial* material, int width, int height)
{
	Invalidate();
	m_pMaterial = material;
	m_iWidth = width;
	m_iHeight = height;
}

PGUITRTextureFactory::TextureSet::TextureSet(PGUITRTextureFactory* factory) : m_pFactory(factory)
{
}

PGUITRTextureFactory::TextureSet::~TextureSet()
{
}

void PGUITRTextureFactory::TextureSet::Add(const char* name)
{
	const short id = m_pFactory->ReserveTextureID(TSystem::GetCStringPool()->Get(name));
	m_oTextures.InsertTail(new Node(m_pFactory->GetTexture(id)));
}

void PGUITRTextureFactory::TextureSet::Validate()
{
	for (Node* node = m_oTextures.Begin(); node != m_oTextures.End(); node = node->Next())
		node->m_pTexture->Validate();
}

void PGUITRTextureFactory::TextureSet::Invalidate()
{
	for (Node* node = m_oTextures.Begin(); node != m_oTextures.End(); node = node->Next())
		node->m_pTexture->Invalidate();
}

PGUITRTextureFactory::PGUITRTextureFactory()
{
}

// Leaks the textures, as the original: the resources of the unnamed ones may be gone with the renderer.
PGUITRTextureFactory::~PGUITRTextureFactory()
{
}

void PGUITRTextureFactory::Create(PGUITRDisplayContext* context)
{
	m_pDisplayContext = context;
	if (m_aTextures.GetSize() < FIRST_TEXTURES)
		m_aTextures.Resize(FIRST_TEXTURES);
	m_aTextures.Clear();
}

short PGUITRTextureFactory::GetTextureID(const TPCString& name)
{
	const short found = FindTextureID(name);
	if (found != -1)
		return found;
	const short id = AllocateTextureID();
	m_aTextures[id] = new Texture(name, this, false);
	return id;
}

short PGUITRTextureFactory::ReserveTextureID(const TPCString& name)
{
	return PGUITRTextureFactory::GetTextureID(name);
}

short PGUITRTextureFactory::FindTextureID(const TPCString& name)
{
	for (int i = 0; i < m_aTextures.GetNumElements(); ++i)
	{
		if (m_aTextures[i] != nullptr && m_aTextures[i]->GetName() == name)
			return static_cast<short>(i);
	}
	return -1;
}

const TPCString& PGUITRTextureFactory::GetTextureName(short id) const
{
	return m_aTextures[id]->GetName();
}

short PGUITRTextureFactory::GetTextureWidth(short id) const
{
	return static_cast<short>(m_aTextures[id]->GetWidth());
}

short PGUITRTextureFactory::GetTextureHeight(short id) const
{
	return static_cast<short>(m_aTextures[id]->GetHeight());
}

bool PGUITRTextureFactory::GetTextureFlag(short id, TextureFlag flag) const
{
	return m_aTextures[id]->GetFlag(flag);
}

void PGUITRTextureFactory::SetTextureFlag(short id, TextureFlag flag, bool value)
{
	m_aTextures[id]->SetFlag(flag, value);
}

short PGUITRTextureFactory::GetFirstTextureID() const
{
	return 0;
}

short PGUITRTextureFactory::GetNextTextureID(short id) const
{
	return id < m_aTextures.GetNumElements() - 1 ? static_cast<short>(id + 1) : static_cast<short>(-1);
}

bool PGUITRTextureFactory::IsTextureIDValid(short id) const
{
	return id >= 0 && id < m_aTextures.GetNumElements() && m_aTextures[id] != nullptr;
}

TTextureResource* PGUITRTextureFactory::LoadTTexture(const TPCString& name, int& width, int& height)
{
	const TCString path = m_oTextureRoot + "/" + name;
	TFile* file = TFile::Create(path, 1);
	if (file == nullptr)
		return nullptr;
	std::vector<unsigned char> data(static_cast<std::size_t>(file->GetSize()));
	const int size = file->Read(data.data(), static_cast<int>(data.size()));
	TFile::Destroy(file);
	return ReadPPM(data.data(), size, width, height);
}

short PGUITRTextureFactory::GetTextureID(TTextureResource* texture)
{
	TSpriteMaterial* material = GetShader()->CreateMaterial(nullptr);
	material->Create();
	const int width = texture->GetWidth();
	const int height = texture->GetHeight();
	material->m_pTexture = texture;
	const short id = AllocateTextureID();
	m_aTextures[id] = new Texture(TPCString(), this, material, width, height);
	return id;
}

void PGUITRTextureFactory::ReplaceTexture(short id, TTextureResource* texture)
{
	Texture* entry = GetTexture(id);
	if (entry->m_pTexture != nullptr)
		entry->m_pTexture->DestroyResource();
	// The original crashes if the material is missing.
	if (entry->m_pMaterial != nullptr)
		entry->m_pMaterial->m_pTexture = texture;
	entry->m_pTexture = texture;
	entry->m_iWidth = texture->GetWidth();
	entry->m_iHeight = texture->GetHeight();
}

void PGUITRTextureFactory::DestroyTexture(short id)
{
	delete GetTexture(id);
	m_aTextures[id] = nullptr;
}

PGUITRTextureFactory::Texture* PGUITRTextureFactory::GetTexture(const TPCString& name)
{
	const short id = GetTextureID(name);
	return id >= 0 ? m_aTextures[id] : nullptr;
}

PGUITRTextureFactory::Texture* PGUITRTextureFactory::GetTexture(short id)
{
	return m_aTextures[id];
}

int PGUITRTextureFactory::GetTextureCount() const
{
	return m_aTextures.GetNumElements();
}

TSpriteShader* PGUITRTextureFactory::GetShader()
{
	return m_pDisplayContext->GetShader();
}

void PGUITRTextureFactory::SetTextureRoot(const TCString& root)
{
	m_oTextureRoot = static_cast<const char*>(root);
}

void PGUITRTextureFactory::ResolveMaterials()
{
	for (int i = 0; i < m_aTextures.GetNumElements(); ++i)
	{
		if (m_aTextures[i] != nullptr)
			m_aTextures[i]->Validate();
	}
}

short PGUITRTextureFactory::AllocateTextureID()
{
	for (int i = 0; i < m_aTextures.GetNumElements(); ++i)
	{
		if (m_aTextures[i] == nullptr)
			return static_cast<short>(i);
	}
	m_aTextures.Push(nullptr);
	return static_cast<short>(m_aTextures.GetNumElements() - 1);
}

TTextureResource* PGUITRTextureFactory::ReadPPM(unsigned char* data, int size, int& width, int& height)
{
	if (size < 3 || data[0] != 'P' || data[1] < '5' || data[1] > '7')
		return nullptr;
	const bool grey = data[1] == '5';
	const int channels = grey ? 1 : data[1] == '6' ? 3 : 4;

	PPMHeader header(data, size);
	header.SkipMagicAndComments();
	const int fileWidth = header.ReadNumber();
	const int fileHeight = header.ReadNumber();
	header.ReadNumber(); // the largest value
	if (!IsTextureSize(fileWidth) || !IsTextureSize(fileHeight) ||
	    static_cast<long long>(fileWidth) * fileHeight * channels > size - header.GetPosition())
		return nullptr;
	unsigned char* pixels = data + header.GetPosition();
	const int pitch = channels * fileWidth;
	const unsigned int numPixels = static_cast<unsigned int>(fileWidth) * static_cast<unsigned int>(fileHeight);

	const unsigned int textureWidth = static_cast<unsigned int>(fileWidth);
	const unsigned int textureHeight = static_cast<unsigned int>(fileHeight);
	width = fileWidth;
	height = fileHeight;
	auto* textures = static_cast<TTextureFactory*>(
	    m_pDisplayContext->GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY));
	TTextureResource* texture = nullptr;
	if (channels == 3 || TestRGBA16(pixels, fileWidth, fileHeight, pitch, channels))
	{
		std::vector<unsigned char> colours(static_cast<std::size_t>(numPixels) * 2);
		QuantiseRGBA16(pixels, fileWidth, fileHeight, pitch, channels, colours.data(), fileWidth, fileHeight,
		               fileWidth * 2, 2, grey, channels != 3);
		texture = textures->CreateTextureFromMemory(colours.data(), numPixels * 2, TEXTURE_FLAG_16_BIT, textureWidth,
		                                            textureHeight);
	}
	else if (grey)
	{
		// The original takes the grey values for whole pixels, and reads beyond their end.
		std::vector<unsigned char> colours(static_cast<std::size_t>(numPixels) * 4);
		for (std::size_t i = 0; i < colours.size(); ++i)
			colours[i] = pixels[i / 4];
		texture = textures->CreateTextureFromMemory(colours.data(), numPixels * 4, TEXTURE_FLAG_32_BIT, textureWidth,
		                                            textureHeight);
	}
	else
	{
		texture =
		    textures->CreateTextureFromMemory(pixels, numPixels * 4, TEXTURE_FLAG_32_BIT, textureWidth, textureHeight);
	}
	if (texture != nullptr)
		texture->SetAddressModeMode(TTextureResource::ADDRESSMODE_CLAMP);
	return texture;
}

void PGUITRTextureFactory::QuantiseRGBA16(unsigned char* source, int width, int height, int, int channels,
                                          unsigned char* target, int, int, int, int, bool, bool alpha)
{
	const auto pack = [](int red, int green, int blue, bool opaque)
	{ return static_cast<unsigned short>(red >> 3 << 10 | green >> 3 << 5 | blue >> 3 | (opaque ? 0x8000 : 0)); };
	for (int i = 0; i < width * height; ++i, source += channels)
	{
		unsigned short colour;
		if (channels == 1)
			colour = pack(source[0], source[0], source[0], !alpha || source[0] != 0);
		else if (channels == 3)
			colour = pack(source[2], source[1], source[0], true);
		else if (channels == 4)
			colour = pack(source[2], source[1], source[0], !alpha || source[3] >= 0x80);
		else
			return;
		std::memcpy(target, &colour, sizeof(colour));
		target += sizeof(colour);
	}
}

unsigned char PGUITRTextureFactory::QuantisePalette256(unsigned int* palette, unsigned char* source, int, int height,
                                                       int width, unsigned char* target, int, int, int targetPitch,
                                                       int targetStep, bool grey, bool alpha)
{
	unsigned char count = 0;
	if (grey)
	{
		palette[0] = 0;
		palette[1] = 0xFFFFFFFF;
		count = 2;
	}
	for (int row = 0; row < height; ++row, target += targetPitch)
	{
		for (int column = 0; column < width; column += targetStep)
		{
			if (grey)
			{
				target[column] = *source++ != 0;
				continue;
			}
			// Not the usual packing: the colours overlap.
			unsigned int colour = static_cast<unsigned int>(source[2]) << 12 |
			                      static_cast<unsigned int>(source[1]) << 8 | static_cast<unsigned int>(source[0]) << 4;
			if (alpha)
				colour |= source[3];
			source += alpha ? 4 : 3;
			target[column] = InsertColour(palette, count, colour);
		}
	}
	return count;
}

unsigned char PGUITRTextureFactory::InsertColour(unsigned int* palette, unsigned char& count, unsigned int colour)
{
	for (int i = 0; i < count; ++i)
	{
		if (palette[i] == colour)
			return static_cast<unsigned char>(i);
	}
	palette[count] = colour;
	return count++;
}

bool PGUITRTextureFactory::TestRGBA16(unsigned char* data, int, int height, int pitch, int channels)
{
	for (int i = channels - 1; i < height * pitch; i += channels)
	{
		if (data[i] != 0 && data[i] != 0xFF)
			return false;
	}
	return true;
}

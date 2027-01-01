#include "toshi/renderd3d/TTextureResourceHAL.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/ImageFile.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

namespace Toshi
{

namespace
{

// Makes a texture and fills as many of its mipmaps as the image has.
IDirect3DTexture8* CreateTexture(IDirect3DDevice8* device, const jpog::Image& image, unsigned int numLevels)
{
	IDirect3DTexture8* texture = nullptr;
	const HRESULT result = device->CreateTexture(image.uiWidth, image.uiHeight, numLevels, 0,
	                                             static_cast<D3DFORMAT>(image.eFormat), D3DPOOL_MANAGED, &texture);
	TRenderD3DInterface::TD3DAssert(result, "Unable to create a texture");
	if (FAILED(result))
		return nullptr;
	for (unsigned int level = 0; level < image.aLevels.size(); ++level)
	{
		D3DLOCKED_RECT locked = {};
		const HRESULT lockResult = texture->LockRect(level, &locked, nullptr, D3DLOCK_NOSYSLOCK);
		TRenderD3DInterface::TD3DAssert(lockResult, "Unable to lock a new texture");
		if (FAILED(lockResult))
			break;
		const std::size_t rowSize = jpog::GetRowSize(image.eFormat, std::max(image.uiWidth >> level, 1u));
		const unsigned int numRows = jpog::GetNumRows(image.eFormat, std::max(image.uiHeight >> level, 1u));
		// The original takes the rows of pixels from memory to follow each other without gaps.
		for (unsigned int row = 0; row < numRows; ++row)
			std::memcpy(static_cast<unsigned char*>(locked.pBits) + static_cast<std::ptrdiff_t>(row) * locked.Pitch,
			            &image.aLevels[level][row * rowSize], rowSize);
		texture->UnlockRect(level);
	}
	return texture;
}

std::vector<unsigned char> ReadWholeFile(const char* name)
{
	TFile* file = TFile::Create(name, 1);
	if (file == nullptr)
		return {};
	std::vector<unsigned char> bytes(static_cast<std::size_t>(std::max(file->GetSize(), 0)));
	const int size = file->Read(bytes.data(), static_cast<int>(bytes.size()));
	bytes.resize(static_cast<std::size_t>(std::max(size, 0)));
	file->Destroy();
	return bytes;
}

} // namespace

JPOG_DEFINE_CLASS(TTextureFactoryHAL, TTextureFactory)
JPOG_DEFINE_CLASS(TTextureResourceHAL, TTextureResource)

TFreeList TTextureResourceHAL::ms_oFreelist(sizeof(TTextureResourceHAL), 0, 8,
                                            const_cast<char*>("TTextureResourceHAL"));

// --- TTextureFactoryHAL ---

TTextureFactoryHAL::TTextureFactoryHAL() = default;

TTextureFactoryHAL::~TTextureFactoryHAL() = default;

void TTextureFactoryHAL::Dump()
{
	TTextureFactory::Dump();
}

TTextureResource* TTextureFactoryHAL::CreateTextureFromFile(const char* name, unsigned int flags)
{
	if (TTextureResource* loaded = FindTexture(name))
		return loaded;
	auto* texture = static_cast<TTextureResourceHAL*>(TTextureResource::CreateHAL(GetRenderer(), nullptr, this));
	texture->Create(name, flags);
	RegisterTexture(name, texture);
	texture->Validate();
	return texture;
}

TTextureResource* TTextureFactoryHAL::CreateTextureFromMemory(void* data, unsigned int size, unsigned int flags,
                                                              unsigned int width, unsigned int height)
{
	static int s_iNumTextures = 0;
	char name[20] = "mtex:";
	TSystem::StringIntToString(s_iNumTextures++, name + 5, 16);
	auto* texture = static_cast<TTextureResourceHAL*>(TTextureResource::CreateHAL(GetRenderer(), nullptr, this));
	texture->Create(data, size, flags, width, height);
	RegisterTexture(name, texture);
	return texture;
}

TTextureResource* TTextureFactoryHAL::CreateEx(void* data, unsigned int size, unsigned int width, unsigned int height,
                                               unsigned int levels, TTEXTURERESOURCEFORMAT format, unsigned int flags)
{
	static int s_iNumTextures = 0; // so the names of CreateTextureFromMemory are used again
	char name[20] = "mtex:";
	TSystem::StringIntToString(s_iNumTextures++, name + 5, 16);
	auto* texture = static_cast<TTextureResourceHAL*>(TTextureResource::CreateHAL(GetRenderer(), nullptr, this));
	texture->CreateEx(data, size, width, height, levels, format, flags);
	RegisterTexture(name, texture);
	return texture;
}

// --- TTextureResourceHAL ---

TTextureResourceHAL::TTextureResourceHAL()
    : m_iLockCount(0), m_bFromMemory(false), m_pData(nullptr), m_uiDataSize(0), m_uiDataWidth(0), m_uiDataHeight(0),
      m_uiDataLevels(0), m_uiFormatFlags(0), m_eFormat(), m_pTexture(nullptr), m_oImageInfo()
{
}

TTextureResourceHAL::~TTextureResourceHAL() = default;

void* TSTDCALL TTextureResourceHAL::operator new(std::size_t size)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* TSTDCALL TTextureResourceHAL::operator new(std::size_t size, char*, int)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* TSTDCALL TTextureResourceHAL::operator new(std::size_t, void* place)
{
	return place;
}

void TSTDCALL TTextureResourceHAL::operator delete(void* memory)
{
	ms_oFreelist.Delete(memory);
}

TFreeList& TSTDCALL TTextureResourceHAL::GetFreeList()
{
	return ms_oFreelist;
}

bool TTextureResourceHAL::Create(const char* name, unsigned int flags)
{
	if (!TTextureResource::Create(name, flags))
		return false;
	m_uiCreateFlags = flags;
	m_uiFormatFlags = 1;
	return true;
}

bool TTextureResourceHAL::Create(void* data, unsigned int size, unsigned int flags, unsigned int width,
                                 unsigned int height)
{
	if (!TTextureResource::Create(data, size, flags, width, height))
		return false;
	m_uiCreateFlags = flags;
	m_uiDataWidth = width;
	m_uiDataHeight = height;
	m_uiDataLevels = 0;
	m_eFormat = {};
	m_uiFormatFlags = 1;
	m_bFromMemory = true;
	m_pData = data;
	m_uiDataSize = size;
	Validate();
	return true;
}

bool TTextureResourceHAL::CreateEx(void* data, unsigned int size, unsigned int width, unsigned int height,
                                   unsigned int levels, TTEXTURERESOURCEFORMAT format, unsigned int flags)
{
	if (!TTextureResource::CreateEx(data, size, width, height, levels, format, flags))
		return false;
	m_uiCreateFlags = FLAG_FORMAT;
	m_uiDataWidth = width;
	m_uiDataHeight = height;
	m_uiDataLevels = levels;
	m_eFormat = format;
	m_uiFormatFlags = flags;
	m_bFromMemory = true;
	m_pData = data;
	m_uiDataSize = size;
	Validate();
	return true;
}

bool TTextureResourceHAL::Validate()
{
	if (IsValid())
		return true;
	if (m_bFromMemory)
	{
		if (m_pData != nullptr && m_uiDataSize != 0)
		{
			constexpr unsigned int LAYOUT = FLAG_A1B5G5R5 | FLAG_A4B4G4R4 | FLAG_A8B8G8R8;
			const unsigned int layout = m_uiCreateFlags & LAYOUT;
			if ((m_uiCreateFlags & FLAG_FORMAT) != 0)
			{
				if (!CreateFromFormat())
					return false;
			}
			else if (layout == FLAG_A1B5G5R5)
				CreateFromMemory5551(m_uiDataWidth, m_uiDataHeight, 0, m_pData);
			else if (layout == FLAG_A4B4G4R4)
				CreateFromMemory4444(m_uiDataWidth, m_uiDataHeight, 0, m_pData);
			else if (layout == FLAG_A8B8G8R8)
				CreateFromMemory8888(m_uiDataWidth, m_uiDataHeight, 0, m_pData);
			else
				CreateFromMemoryDDS(0, 0, 0, m_pData);
		}
	}
	else if (GetNameEntry() != nullptr && !IsPPM(GetNameEntry()->GetName()))
	{
		std::vector<unsigned char> file = ReadWholeFile(GetNameEntry()->GetName());
		m_uiDataSize = static_cast<unsigned int>(file.size());
		CreateFromMemoryDDS(0, 0, 0, file.data());
	}
	return TResource::Validate();
}

void TTextureResourceHAL::Invalidate()
{
	if (!IsValid())
		return;
	if (m_pTexture != nullptr)
		m_pTexture->Release();
	m_pTexture = nullptr;
	TResource::Invalidate();
}

void TTextureResourceHAL::DestroyResource()
{
	TResource::DestroyResource();
}

int TTextureResourceHAL::GetWidth()
{
	Validate();
	return static_cast<int>(m_oImageInfo.uiWidth);
}

int TTextureResourceHAL::GetHeight()
{
	Validate();
	return static_cast<int>(m_oImageInfo.uiHeight);
}

bool TTextureResourceHAL::Lock(LOCKSTATE& state)
{
	if (m_pTexture == nullptr)
		return false;
	D3DLOCKED_RECT locked = {};
	const HRESULT result = m_pTexture->LockRect(0, &locked, nullptr, 0);
	TRenderD3DInterface::TD3DAssert(result, "Unable to lock texture!");
	if (result != S_OK)
		return false;
	state.iPitch = locked.Pitch;
	state.pBits = locked.pBits;
	++m_iLockCount;
	return true;
}

void TTextureResourceHAL::Unlock()
{
	if (m_iLockCount == 0 || m_pTexture == nullptr)
		return;
	m_pTexture->UnlockRect(0);
	--m_iLockCount;
}

IDirect3DTexture8* TTextureResourceHAL::GetD3DTexture()
{
	return m_pTexture;
}

TRenderD3DInterface* TTextureResourceHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TResource::GetRenderer());
}

bool TTextureResourceHAL::IsPPM(const char* name)
{
	const std::size_t length = std::strlen(name);
	return length > 3 && TSystem::StringCompareNoCase(name + length - 4, ".ppm", -1) == 0;
}

namespace
{

// Converts one pixel from the byte order of the game's own pictures to that of Direct3D.
using ConvertPixel = void (*)(const unsigned char* source, unsigned char* target);

jpog::Image ConvertPixels(jpog::PixelFormat format, unsigned int width, unsigned int height, const void* data,
                          unsigned int pixelSize, ConvertPixel convert)
{
	const std::size_t numPixels = std::size_t{width} * height;
	const std::size_t targetSize = jpog::GetRowSize(format, 1);
	jpog::Image image = {format, format, width, height, {std::vector<unsigned char>(numPixels * targetSize)}};
	for (std::size_t i = 0; i < numPixels; ++i)
		convert(static_cast<const unsigned char*>(data) + i * pixelSize, &image.aLevels[0][i * targetSize]);
	return image;
}

template <std::uint32_t RED, std::uint32_t GREEN_AND_ALPHA, int SHIFT>
void SwapRedAndBlue(const unsigned char* source, unsigned char* target)
{
	const std::uint32_t pixel = source[0] | static_cast<std::uint32_t>(source[1]) << 8;
	const std::uint32_t swapped = (pixel & GREEN_AND_ALPHA) | (pixel & RED) << SHIFT | (pixel >> SHIFT & RED);
	target[0] = static_cast<unsigned char>(swapped);
	target[1] = static_cast<unsigned char>(swapped >> 8);
}

} // namespace

bool TTextureResourceHAL::CreateFromMemory5551(unsigned int width, unsigned int height, unsigned int levels, void* data)
{
	jpog::Image image =
	    ConvertPixels(jpog::PixelFormat::A1R5G5B5, width, height, data, 2, SwapRedAndBlue<0x1F, 0x83E0, 10>);
	if (levels == 0)
		jpog::AddMipmaps(image);
	m_pTexture = CreateTexture(GetRenderer()->GetD3DDevice(), image, levels);
	if (levels == 0) // quirk `texture-size`: the size stays unknown otherwise
		m_oImageInfo = {width, height, 0, 0, 0};
	return true;
}

bool TTextureResourceHAL::CreateFromMemory4444(unsigned int width, unsigned int height, unsigned int levels, void* data)
{
	jpog::Image image =
	    ConvertPixels(jpog::PixelFormat::A4R4G4B4, width, height, data, 2, SwapRedAndBlue<0xF, 0xF0F0, 8>);
	if (levels == 0)
		jpog::AddMipmaps(image);
	m_pTexture = CreateTexture(GetRenderer()->GetD3DDevice(), image, levels);
	if (levels == 0) // quirk `texture-size`: the size stays unknown otherwise
		m_oImageInfo = {width, height, 0, 0, 0};
	return true;
}

bool TTextureResourceHAL::CreateFromMemory8888(unsigned int width, unsigned int height, unsigned int levels, void* data)
{
	jpog::Image image = ConvertPixels(jpog::PixelFormat::A8R8G8B8, width, height, data, 4,
	                                  [](const unsigned char* source, unsigned char* target)
	                                  {
		                                  target[0] = source[2];
		                                  target[1] = source[1];
		                                  target[2] = source[0];
		                                  target[3] = source[3];
	                                  });
	if (levels == 0)
		jpog::AddMipmaps(image);
	m_pTexture = CreateTexture(GetRenderer()->GetD3DDevice(), image, levels);
	if (levels == 0) // quirk `texture-size`: the size stays unknown otherwise
		m_oImageInfo = {width, height, 0, 0, 0};
	return true;
}

bool TTextureResourceHAL::CreateFromMemory888(unsigned int width, unsigned int height, unsigned int levels, void* data)
{
	jpog::Image image = ConvertPixels(jpog::PixelFormat::X8R8G8B8, width, height, data, 3,
	                                  [](const unsigned char* source, unsigned char* target)
	                                  {
		                                  target[0] = source[2];
		                                  target[1] = source[1];
		                                  target[2] = source[0];
		                                  target[3] = 0xFF;
	                                  });
	if (levels == 0)
		jpog::AddMipmaps(image);
	m_pTexture = CreateTexture(GetRenderer()->GetD3DDevice(), image, levels);
	if (levels == 0) // quirk `texture-size`: the size stays unknown otherwise
		m_oImageInfo = {width, height, 0, 0, 0};
	return true;
}
bool TTextureResourceHAL::CreateFromMemoryDDS(unsigned int, unsigned int, unsigned int levels, void* data)
{
	std::optional<jpog::Image> image = jpog::ReadImage(data, m_uiDataSize);
	if (!image)
		return false;
	m_oImageInfo = {image->uiWidth, image->uiHeight, 1, static_cast<unsigned int>(image->aLevels.size()),
	                static_cast<unsigned int>(image->eFileFormat)};
	jpog::AddMipmaps(*image);
	if (levels != 0 && levels < image->aLevels.size())
		image->aLevels.resize(levels);
	m_pTexture = CreateTexture(GetRenderer()->GetD3DDevice(), *image, static_cast<unsigned int>(image->aLevels.size()));
	return m_pTexture != nullptr;
}

bool TTextureResourceHAL::CreateFromFormat()
{
	const unsigned int levels = (m_uiFormatFlags & 1) != 0 ? 0 : m_uiDataLevels;
	switch (m_eFormat)
	{
	case TEXTUREFORMAT_A8R8G8B8:
		return CreateFromMemory8888(m_uiDataWidth, m_uiDataHeight, levels, m_pData);
	case TEXTUREFORMAT_R8G8B8:
		return CreateFromMemory888(m_uiDataWidth, m_uiDataHeight, levels, m_pData);
	case TEXTUREFORMAT_A1R5G5B5:
		return CreateFromMemory5551(m_uiDataWidth, m_uiDataHeight, levels, m_pData);
	case TEXTUREFORMAT_FILE:
		return CreateFromMemoryDDS(m_uiDataWidth, m_uiDataHeight, levels, m_pData);
	case TEXTUREFORMAT_A4R4G4B4:
		return CreateFromMemory4444(m_uiDataWidth, m_uiDataHeight, levels, m_pData);
	default:
		return false;
	}
}

bool TTextureResourceHAL::CreateFromPPMFile(const char*)
{
	return false;
}

} // namespace Toshi

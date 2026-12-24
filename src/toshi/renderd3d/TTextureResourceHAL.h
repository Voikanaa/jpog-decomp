#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/memory/TFreeList.h"
#include "toshi/render/TTextureResource.h"

#include <cstddef>

struct IDirect3DTexture8;

namespace jpog
{
struct Image;
}

namespace Toshi
{

class TRenderD3DInterface;

// Makes the textures of the Direct3D 8 renderer (TRenderD3DInterface.dll).
class TTextureFactoryHAL : public TTextureFactory
{
public:
	TTextureFactoryHAL();
	~TTextureFactoryHAL() override;

	TClass& GetClass() const override;
	void Dump() override;
	// Loads the file, unless a texture of that name is loaded already.
	TTextureResource* CreateTextureFromFile(const char* name, unsigned int flags) override;
	// These two name the textures "mtex:" and a number.
	TTextureResource* CreateTextureFromMemory(void* data, unsigned int size, unsigned int flags, unsigned int width,
	                                          unsigned int height) override;
	TTextureResource* CreateEx(void* data, unsigned int size, unsigned int width, unsigned int height,
	                           unsigned int levels, TTEXTURERESOURCEFORMAT format, unsigned int flags) override;

	TRENDERD3D_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TTextureFactoryHAL, 0x4030);

// A texture in Direct3D 8 (TRenderD3DInterface.dll). Its data in memory must stay valid, because the texture is
// made from it again when it was invalidated.
class TTextureResourceHAL : public TTextureResource
{
	friend class TTextureFactoryHAL;

public:
	// How the data in memory is laid out; without any of them it is a file. Our names.
	enum : unsigned int
	{
		FLAG_A1B5G5R5 = 0x08, // red is in the lowest bits
		FLAG_A4B4G4R4 = 0x10,
		FLAG_A8B8G8R8 = 0x20,
		FLAG_FORMAT = 0x40, // made by CreateEx
	};

	TTextureResourceHAL();
	~TTextureResourceHAL() override;

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, char* file, int line);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void TSTDCALL operator delete(void* memory);
	static TFreeList& TSTDCALL GetFreeList();

	TClass& GetClass() const override;
	bool Validate() override;
	void Invalidate() override;
	void DestroyResource() override;
	int GetWidth() override; // both load the texture if necessary
	int GetHeight() override;
	bool Lock(LOCKSTATE& state) override;
	void Unlock() override;

	IDirect3DTexture8* GetD3DTexture(); // null if it couldn't be loaded
	TRenderD3DInterface* GetRenderer() const;

	TRENDERD3D_DATA static TClass m_sClass;

protected:
	bool Create(const char* name, unsigned int flags) override;
	bool Create(void* data, unsigned int size, unsigned int flags, unsigned int width, unsigned int height) override;
	bool CreateEx(void* data, unsigned int size, unsigned int width, unsigned int height, unsigned int levels,
	              TTEXTURERESOURCEFORMAT format, unsigned int flags) override;
	using TResource::Create;

	bool IsPPM(const char* name);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// `levels` is the number of mipmaps to make room for; 0 makes and fills all of them.
	bool CreateFromMemory5551(unsigned int width, unsigned int height, unsigned int levels, void* data);
	bool CreateFromMemory4444(unsigned int width, unsigned int height, unsigned int levels, void* data);
	bool CreateFromMemory8888(unsigned int width, unsigned int height, unsigned int levels, void* data);
	bool CreateFromMemory888(unsigned int width, unsigned int height, unsigned int levels, void* data);
	bool CreateFromMemoryDDS(unsigned int width, unsigned int height, unsigned int levels, void* data);
	bool CreateFromFormat();
	bool CreateFromPPMFile(const char* name); // does nothing

	int m_iLockCount;
	bool m_bFromMemory;
	void* m_pData;
	unsigned int m_uiDataSize;
	unsigned int m_uiDataWidth;
	unsigned int m_uiDataHeight;
	unsigned int m_uiDataLevels;
	unsigned int m_uiFormatFlags; // of CreateEx: 1 makes the mipmaps
	TTEXTURERESOURCEFORMAT m_eFormat;
	IDirect3DTexture8* m_pTexture;
	struct // D3DXIMAGE_INFO
	{
		unsigned int uiWidth;
		unsigned int uiHeight;
		unsigned int uiDepth;
		unsigned int uiMipLevels;
		unsigned int uiFormat;
	} m_oImageInfo;

	static TFreeList ms_oFreelist;
};

JPOG_ASSERT_SIZE(TTextureResourceHAL, 0x78);

} // namespace Toshi

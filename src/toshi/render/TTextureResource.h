#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TResource.h"

// Textures (TRenderInterface.dll). Declarations only; the virtual order matches the original
// vtables (symbols/vtables.csv).
namespace Toshi
{

enum TTEXTURERESOURCEFORMAT : int
{
	// Our names.
	TEXTUREFORMAT_A8R8G8B8 = 1,
	TEXTUREFORMAT_A1R5G5B5 = 3,
};

class TTextureResource : public TResource
{
public:
	struct LOCKSTATE
	{
		int iPitch;
		void* pBits;
	};

	static constexpr unsigned int ADDRESS_CLAMP = 2; // our name

	virtual int GetWidth() = 0;
	virtual int GetHeight() = 0;
	virtual bool Lock(LOCKSTATE& state);
	virtual void Unlock();

	unsigned int m_uiAddressMode; // the game writes it directly
};

JPOG_ASSERT_SIZE(TTextureResource, 0x34); // up to the last member we use

class TTextureFactory : public TResource
{
public:
	virtual void Dump();
	virtual TTextureResource* CreateTextureFromFile(const char* name, unsigned int flags) = 0;
	virtual TTextureResource* CreateTextureFromMemory(void* data, unsigned int size, unsigned int width,
	                                                  unsigned int height, unsigned int flags) = 0;
	virtual TTextureResource* CreateEx(void* data, unsigned int size, unsigned int width, unsigned int height,
	                                   unsigned int levels, TTEXTURERESOURCEFORMAT format, unsigned int flags) = 0;
};

} // namespace Toshi

#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/render/TResource.h"

// Textures (TRenderInterface.dll); TRenderD3DInterface.dll implements both classes.
namespace Toshi
{

class TTextureResource;

enum TTEXTURERESOURCEFORMAT : int
{
	// Our names.
	TEXTUREFORMAT_A8R8G8B8 = 1,
	TEXTUREFORMAT_R8G8B8 = 2,
	TEXTUREFORMAT_A1R5G5B5 = 3,
	TEXTUREFORMAT_FILE = 4, // the data is a DDS file
	TEXTUREFORMAT_A4R4G4B4 = 5,
};

// Loads textures and finds the loaded ones by name.
class TTextureFactory : public TResource
{
public:
	class NameEntry : public TNodeList<NameEntry>::TNode
	{
	public:
		// Names of 50 or more characters are dropped.
		NameEntry(const char* name, TTextureResource* texture);
		NameEntry(const NameEntry& other) = default;
		~NameEntry();
		NameEntry& operator=(const NameEntry& other);

		const char* GetName() const;
		TTextureResource* GetTexture();

	private:
		char m_szName[50];
		TTextureResource* m_pTexture;
	};

	TTextureFactory();
	~TTextureFactory() override;

	TClass& GetClass() const override;
	// Prints the names and sizes of all registered textures.
	virtual void Dump();
	virtual TTextureResource* CreateTextureFromFile(const char* name, unsigned int flags) = 0;
	virtual TTextureResource* CreateTextureFromMemory(void* data, unsigned int size, unsigned int flags,
	                                                  unsigned int width, unsigned int height) = 0;
	virtual TTextureResource* CreateEx(void* data, unsigned int size, unsigned int width, unsigned int height,
	                                   unsigned int levels, TTEXTURERESOURCEFORMAT format, unsigned int flags) = 0;

	// The renderer's own kind of factory.
	static TTextureFactory* TSTDCALL CreateHAL(TRenderInterface* renderer, const char* name, TResource* parent);

	// Null if there is none; ignores case, except that both spellings must have the same hash.
	TTextureResource* FindTexture(const char* name);
	void DeregisterTexture(TTextureResource* texture);

	TRENDER_DATA static int s_iHALMemoryUsage;
	TRENDER_DATA static TClass m_sClass;

protected:
	NameEntry* RegisterTexture(const char* name, TTextureResource* texture);
	unsigned int HashName(const char* name);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TNodeList<NameEntry> m_aEntries[0x400]; // by hash
};

JPOG_ASSERT_SIZE(TTextureFactory::NameEntry, 0x44);
JPOG_ASSERT_SIZE(TTextureFactory, 0x4030);

class TTextureResource : public TResource
{
	friend class TTextureFactory;

public:
	enum ADDRESSMODE : int
	{
		ADDRESSMODE_CLAMP = 2, // our name
	};

	struct LOCKSTATE
	{
		int iPitch;
		void* pBits;
	};

	TTextureResource();
	~TTextureResource() override;

	TClass& GetClass() const override;
	virtual int GetWidth() = 0;
	virtual int GetHeight() = 0;
	virtual bool Lock(LOCKSTATE& state);
	virtual void Unlock();

	// The renderer's own kind of texture.
	static TTextureResource* TSTDCALL CreateHAL(TRenderInterface* renderer, const char* name, TResource* parent);

	ADDRESSMODE GetAddressMode();
	ADDRESSMODE SetAddressModeMode(ADDRESSMODE mode);
	unsigned int GetCreateFlags();
	// Null if the texture isn't registered with the factory.
	TTextureFactory::NameEntry* GetNameEntry();

	TRENDER_DATA static TClass m_sClass;

protected:
	// MSVC puts overloads in the vtable in reverse order.
	virtual bool Create(const char* name, unsigned int flags) = 0;
	virtual bool Create(void* data, unsigned int size, unsigned int flags, unsigned int width, unsigned int height) = 0;
	virtual bool CreateEx(void* data, unsigned int size, unsigned int width, unsigned int height, unsigned int levels,
	                      TTEXTURERESOURCEFORMAT format, unsigned int flags);
	using TResource::Create;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ADDRESSMODE m_eAddressMode;

protected:
	unsigned int m_uiCreateFlags;

private:
	TTextureFactory::NameEntry* m_pNameEntry;
};

JPOG_ASSERT_SIZE(TTextureResource, 0x3C);

} // namespace Toshi

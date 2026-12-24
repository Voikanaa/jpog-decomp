#pragma once

// A Direct3D 8 device that draws nothing and writes its calls to s_aLog, so that the original renderer and ours
// can be compared call by call. Methods nothing uses yet fail and log their name.

#include "render/FakeRenderer.h"
#include "toshi/render/ImageFile.h"
#include "toshi/renderd3d/Direct3D8.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <d3d9caps.h>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace jpog::test
{

inline std::string BytesText(const void* data, std::size_t size)
{
	std::string text;
	for (std::size_t i = 0; i < size; ++i)
	{
		text += "0123456789ABCDEF"[static_cast<const unsigned char*>(data)[i] >> 4];
		text += "0123456789ABCDEF"[static_cast<const unsigned char*>(data)[i] & 15];
	}
	return text;
}

// Instead of contents that are too long for the log.
inline std::string Checksum(const BYTE* data, std::size_t size)
{
	std::uint32_t checksum = 2166136261;
	for (std::size_t i = 0; i < size; ++i)
		checksum = (checksum ^ data[i]) * 16777619;
	return std::to_string(checksum);
}

inline std::string Text(const std::string& value)
{
	return value;
}
inline std::string Text(const void* value)
{
	char text[20];
	std::snprintf(text, sizeof(text), "%p", value);
	return text;
}
template <class T>
    requires std::is_integral_v<T>
std::string Text(T value)
{
	return std::to_string(value);
}

template <class... Args> HRESULT Log(const char* name, const Args&... args)
{
	std::string line = name;
	((line += " " + Text(args)), ...);
	s_aLog.push_back(line);
	return S_OK;
}

inline HRESULT Unexpected(const char* name)
{
	s_aLog.push_back(std::string("unexpected ") + name);
	return E_NOTIMPL;
}

// The methods all resources share.
template <class Interface> class FakeResource : public Interface
{
public:
	virtual ~FakeResource() = default;

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return Unexpected("QueryInterface"); }
	ULONG STDMETHODCALLTYPE AddRef() override { return ++m_uiReferences; }
	ULONG STDMETHODCALLTYPE Release() override
	{
		if (--m_uiReferences != 0)
			return m_uiReferences;
		OnLastRelease();
		delete this;
		return 0;
	}
	HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice8**) override { return Unexpected("GetDevice"); }
	HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void*, DWORD, DWORD) override
	{
		return Unexpected("SetPrivateData");
	}
	HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void*, DWORD*) override { return Unexpected("GetPrivateData"); }
	HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override { return Unexpected("FreePrivateData"); }

protected:
	virtual void OnLastRelease() {}

private:
	ULONG m_uiReferences = 1;
};

// One mipmap, with its rows further apart than necessary if `padding` isn't 0.
class FakeSurface : public FakeResource<IDirect3DSurface8>
{
public:
	FakeSurface(std::string name, D3DFORMAT format, UINT width, UINT height, std::size_t padding)
	    : m_sName(std::move(name)), m_oDesc{format, D3DRTYPE_SURFACE, 0, D3DPOOL_MANAGED, 0, 0, width, height},
	      m_uiRowSize(GetRowSize(GetFormat(), width)), m_uiPitch(m_uiRowSize + padding),
	      m_aData(m_uiPitch * GetNumRows(GetFormat(), height))
	{
	}

	const std::string& GetName() const { return m_sName; }
	PixelFormat GetFormat() const { return static_cast<PixelFormat>(m_oDesc.Format); }
	// Without the padding.
	std::vector<BYTE> GetPixels() const
	{
		std::vector<BYTE> pixels;
		for (std::size_t row = 0; row < m_aData.size(); row += m_uiPitch)
			pixels.insert(pixels.end(), &m_aData[row], &m_aData[row] + m_uiRowSize);
		return pixels;
	}

	HRESULT STDMETHODCALLTYPE GetContainer(REFIID, void**) override { return Unexpected("GetContainer"); }
	HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC8* desc) override
	{
		*desc = m_oDesc;
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT* locked, const RECT* rect, DWORD) override
	{
		if (rect != nullptr && (rect->left != 0 || rect->top != 0))
			return Unexpected("LockRect of a part");
		locked->Pitch = static_cast<INT>(m_uiPitch);
		locked->pBits = m_aData.data();
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE UnlockRect() override { return S_OK; }

private:
	std::string m_sName;
	D3DSURFACE_DESC8 m_oDesc;
	std::size_t m_uiRowSize;
	std::size_t m_uiPitch;
	std::vector<BYTE> m_aData;
};

class FakeD3DTexture : public FakeResource<IDirect3DTexture8>
{
public:
	FakeD3DTexture(std::string name, D3DFORMAT format, UINT width, UINT height, UINT levels, std::size_t padding)
	    : m_sName(std::move(name))
	{
		if (levels == 0)
			levels = 32; // all
		for (UINT i = 0; i < levels; ++i)
		{
			m_apLevels.push_back(new FakeSurface(m_sName + "-" + std::to_string(i), format, width, height, padding));
			if (width == 1 && height == 1)
				break;
			width = width > 1 ? width / 2 : 1;
			height = height > 1 ? height / 2 : 1;
		}
	}
	~FakeD3DTexture() override
	{
		for (FakeSurface* level : m_apLevels)
			level->Release();
	}

	const std::string& GetName() const { return m_sName; }
	const std::vector<FakeSurface*>& GetLevels() const { return m_apLevels; }

	DWORD STDMETHODCALLTYPE SetPriority(DWORD) override { return 0; }
	DWORD STDMETHODCALLTYPE GetPriority() override { return 0; }
	void STDMETHODCALLTYPE PreLoad() override {}
	DWORD STDMETHODCALLTYPE GetType() override { return D3DRTYPE_TEXTURE; }
	DWORD STDMETHODCALLTYPE SetLOD(DWORD) override { return 0; }
	DWORD STDMETHODCALLTYPE GetLOD() override { return 0; }
	DWORD STDMETHODCALLTYPE GetLevelCount() override { return static_cast<DWORD>(m_apLevels.size()); }
	HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT level, D3DSURFACE_DESC8* desc) override
	{
		return m_apLevels[level]->GetDesc(desc);
	}
	HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT level, IDirect3DSurface8** surface) override
	{
		if (level >= m_apLevels.size())
			return Unexpected("GetSurfaceLevel");
		*surface = m_apLevels[level];
		m_apLevels[level]->AddRef();
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE LockRect(UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) override
	{
		return m_apLevels[level]->LockRect(locked, rect, flags);
	}
	HRESULT STDMETHODCALLTYPE UnlockRect(UINT) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT*) override { return S_OK; }

private:
	std::string m_sName;
	std::vector<FakeSurface*> m_apLevels;
};

// One mipmap of a texture with depth, logged with its contents when it is unlocked.
class FakeVolume : public FakeResource<IDirect3DVolume8>
{
public:
	FakeVolume(std::string name, D3DFORMAT format, UINT width, UINT height, UINT depth, std::size_t padding)
	    : m_sName(std::move(name)), m_oDesc{format, D3DRTYPE_VOLUME, 0, D3DPOOL_MANAGED, 0, width, height, depth},
	      m_uiPitch(GetRowSize(static_cast<PixelFormat>(format), width) + padding),
	      m_aData(m_uiPitch * GetNumRows(static_cast<PixelFormat>(format), height) * depth)
	{
	}

	HRESULT STDMETHODCALLTYPE GetContainer(REFIID, void**) override { return Unexpected("GetContainer"); }
	HRESULT STDMETHODCALLTYPE GetDesc(D3DVOLUME_DESC8* desc) override
	{
		*desc = m_oDesc;
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE LockBox(D3DLOCKED_BOX* locked, const D3DBOX* box, DWORD flags) override
	{
		if (box != nullptr)
			return Unexpected("LockBox of a part");
		locked->RowPitch = static_cast<INT>(m_uiPitch);
		locked->SlicePitch = static_cast<INT>(m_aData.size() / m_oDesc.Depth);
		locked->pBits = m_aData.data();
		return Log("LockBox", m_sName, flags);
	}
	HRESULT STDMETHODCALLTYPE UnlockBox() override
	{
		return Log("UnlockBox", m_sName, Checksum(m_aData.data(), m_aData.size()));
	}

private:
	std::string m_sName;
	D3DVOLUME_DESC8 m_oDesc;
	std::size_t m_uiPitch;
	std::vector<BYTE> m_aData;
};

class FakeVolumeTexture : public FakeResource<IDirect3DVolumeTexture8>
{
public:
	FakeVolumeTexture(std::string name, D3DFORMAT format, UINT width, UINT height, UINT depth, UINT levels,
	                  std::size_t padding)
	    : m_sName(std::move(name))
	{
		if (levels == 0)
			levels = 32; // all
		for (UINT i = 0; i < levels; ++i)
		{
			m_apLevels.push_back(
			    new FakeVolume(m_sName + "-" + std::to_string(i), format, width, height, depth, padding));
			if (width == 1 && height == 1 && depth == 1)
				break;
			width = width > 1 ? width / 2 : 1;
			height = height > 1 ? height / 2 : 1;
			depth = depth > 1 ? depth / 2 : 1;
		}
	}
	~FakeVolumeTexture() override
	{
		for (FakeVolume* level : m_apLevels)
			level->Release();
	}

	const std::string& GetName() const { return m_sName; }

	DWORD STDMETHODCALLTYPE SetPriority(DWORD) override { return 0; }
	DWORD STDMETHODCALLTYPE GetPriority() override { return 0; }
	void STDMETHODCALLTYPE PreLoad() override {}
	DWORD STDMETHODCALLTYPE GetType() override { return D3DRTYPE_VOLUMETEXTURE; }
	DWORD STDMETHODCALLTYPE SetLOD(DWORD) override { return 0; }
	DWORD STDMETHODCALLTYPE GetLOD() override { return 0; }
	DWORD STDMETHODCALLTYPE GetLevelCount() override { return static_cast<DWORD>(m_apLevels.size()); }
	HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT level, D3DVOLUME_DESC8* desc) override
	{
		return m_apLevels[level]->GetDesc(desc);
	}
	HRESULT STDMETHODCALLTYPE GetVolumeLevel(UINT level, IDirect3DVolume8** volume) override
	{
		if (level >= m_apLevels.size())
			return Unexpected("GetVolumeLevel");
		*volume = m_apLevels[level];
		m_apLevels[level]->AddRef();
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE LockBox(UINT level, D3DLOCKED_BOX* locked, const D3DBOX* box, DWORD flags) override
	{
		return m_apLevels[level]->LockBox(locked, box, flags);
	}
	HRESULT STDMETHODCALLTYPE UnlockBox(UINT level) override { return m_apLevels[level]->UnlockBox(); }
	HRESULT STDMETHODCALLTYPE AddDirtyBox(const D3DBOX*) override { return S_OK; }

private:
	std::string m_sName;
	std::vector<FakeVolume*> m_apLevels;
};

inline std::string NameOf(const IDirect3DSurface8* surface)
{
	return surface == nullptr ? "none" : static_cast<const FakeSurface*>(surface)->GetName();
}
inline std::string NameOf(const IDirect3DBaseTexture8* texture)
{
	if (const auto* flat = dynamic_cast<const FakeD3DTexture*>(texture))
		return flat->GetName();
	const auto* volume = dynamic_cast<const FakeVolumeTexture*>(texture);
	return volume == nullptr ? "none" : volume->GetName();
}

// How many of the next locks fail, of the buffers that are written every frame and aren't new.
inline int s_iFailingLocks = 0;

// A vertex or index buffer with its number in the order of creation, logged with its contents when it is unlocked.
template <class Interface> class FakeBuffer : public FakeResource<Interface>
{
public:
	FakeBuffer(unsigned int number, UINT size) : m_uiNumber(number), m_aData(size) {}

	unsigned int GetNumber() const { return m_uiNumber; }

	DWORD STDMETHODCALLTYPE SetPriority(DWORD) override { return 0; }
	DWORD STDMETHODCALLTYPE GetPriority() override { return 0; }
	void STDMETHODCALLTYPE PreLoad() override {}
	DWORD STDMETHODCALLTYPE GetType() override { return 0; }
	HRESULT STDMETHODCALLTYPE Lock(UINT offset, UINT size, BYTE** data, DWORD flags) override
	{
		if (m_bWritten && (flags & D3DLOCK_NOSYSLOCK) != 0 && s_iFailingLocks > 0)
		{
			--s_iFailingLocks;
			Log("LockFailed", m_uiNumber);
			return E_FAIL;
		}
		m_bWritten = true;
		*data = m_aData.data() + offset;
		return Log("Lock", m_uiNumber, offset, size, flags);
	}
	HRESULT STDMETHODCALLTYPE Unlock() override
	{
		return Log("Unlock", m_uiNumber, BytesText(m_aData.data(), m_aData.size()));
	}
	HRESULT STDMETHODCALLTYPE GetDesc(void*) override { return S_OK; } // the shaders ask but don't look at it

protected:
	void OnLastRelease() override { Log("Release", m_uiNumber); }

private:
	unsigned int m_uiNumber;
	bool m_bWritten = false;
	std::vector<BYTE> m_aData;
};

using FakeVertexBuffer = FakeBuffer<IDirect3DVertexBuffer8>;
using FakeIndexBuffer = FakeBuffer<IDirect3DIndexBuffer8>;

// Direct3D itself: every texture format is supported except pixels of 3 bytes, as on real graphics cards.
class FakeDirect3D : public IDirect3D8
{
public:
	virtual ~FakeDirect3D() = default;

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return Unexpected("QueryInterface"); }
	ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
	ULONG STDMETHODCALLTYPE Release() override { return 1; }
	HRESULT STDMETHODCALLTYPE RegisterSoftwareDevice(void*) override { return Unexpected("RegisterSoftwareDevice"); }
	UINT STDMETHODCALLTYPE GetAdapterCount() override { return 0; }
	HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(UINT, DWORD, D3DADAPTER_IDENTIFIER8*) override
	{
		return Unexpected("GetAdapterIdentifier");
	}
	UINT STDMETHODCALLTYPE GetAdapterModeCount(UINT) override { return 0; }
	HRESULT STDMETHODCALLTYPE EnumAdapterModes(UINT, UINT, D3DDISPLAYMODE*) override
	{
		return Unexpected("EnumAdapterModes");
	}
	HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(UINT, D3DDISPLAYMODE*) override
	{
		return Unexpected("GetAdapterDisplayMode");
	}
	HRESULT STDMETHODCALLTYPE CheckDeviceType(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, BOOL) override
	{
		return Unexpected("CheckDeviceType");
	}
	HRESULT STDMETHODCALLTYPE CheckDeviceFormat(UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE,
	                                            D3DFORMAT format) override
	{
		return format == D3DFMT_R8G8B8 ? E_FAIL : S_OK;
	}
	HRESULT STDMETHODCALLTYPE CheckDeviceMultiSampleType(UINT, D3DDEVTYPE, D3DFORMAT, BOOL, DWORD) override
	{
		return Unexpected("CheckDeviceMultiSampleType");
	}
	HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT) override
	{
		return Unexpected("CheckDepthStencilMatch");
	}
	HRESULT STDMETHODCALLTYPE GetDeviceCaps(UINT, D3DDEVTYPE, D3DCAPS8*) override
	{
		return Unexpected("GetDeviceCaps");
	}
	HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(UINT) override { return nullptr; }
	HRESULT STDMETHODCALLTYPE CreateDevice(UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS8*,
	                                       IDirect3DDevice8**) override
	{
		return Unexpected("CreateDevice");
	}
};

template <class Interface> unsigned int GetNumber(Interface* buffer)
{
	return buffer == nullptr ? 0 : static_cast<FakeBuffer<Interface>*>(buffer)->GetNumber();
}

// The tokens of a shader without its comments; the fixed functions have none.
inline std::string ShaderText(const DWORD* tokens)
{
	if (tokens == nullptr)
		return "none";
	constexpr DWORD END = 0xFFFF;
	constexpr DWORD COMMENT = 0xFFFE;
	std::string text;
	for (; *tokens != END; ++tokens)
	{
		if ((*tokens & 0xFFFF) == COMMENT && !text.empty()) // the version of a vertex shader looks similar
			tokens += *tokens >> 16;
		else
			text += Text(*tokens) + " ";
	}
	return text;
}

class FakeDevice : public IDirect3DDevice8
{
public:
	// Extra bytes at the end of each row of a texture.
	std::size_t m_uiTexturePadding = 0;
	DWORD m_uiCaps2 = 0;
	DWORD m_uiVertexShaderVersion = 0xFFFE0101;
	DWORD m_uiPixelShaderVersion = 0xFFFF0101;
	DWORD m_uiRasterCaps = 0;
	DWORD m_uiDevCaps = 0;
	DWORD m_uiTextureOpCaps = 0;
	DWORD m_uiMaxSimultaneousTextures = 0;
	HRESULT m_eCreateVertexShader = S_OK;
	HRESULT m_eCreatePixelShader = S_OK;
	HRESULT m_eCreateVertexBuffer = S_OK;
	HRESULT m_eCreateTexture = S_OK;
	HRESULT m_eCreateDepthSurface = S_OK;
	DWORD m_uiUnsupportedUsage = 0;
	std::set<int> m_aUnsupportedFormats;
	DWORD m_uiTextureCaps = D3DPTEXTURECAPS_MIPMAP;
	DWORD m_uiTextureFilterCaps = 0;
	DWORD m_uiTextureAddressCaps = 0;
	DWORD m_uiMaxTextureWidth = 4096;
	DWORD m_uiMaxTextureHeight = 4096;
	DWORD m_uiMaxVolumeExtent = 0;

	HRESULT STDMETHODCALLTYPE CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format,
	                                        D3DPOOL pool, IDirect3DTexture8** texture) override
	{
		if (FAILED(m_eCreateTexture) || (usage & m_uiUnsupportedUsage) != 0 || m_aUnsupportedFormats.count(format) != 0)
		{
			Log("CreateTexture failed", width, height, usage, int{format});
			return E_FAIL;
		}
		*texture = new FakeD3DTexture("t" + std::to_string(++m_uiLastTexture), format, width, height, levels,
		                              m_uiTexturePadding);
		return Log("CreateTexture", m_uiLastTexture, width, height, (*texture)->GetLevelCount(), usage, int{format},
		           int{pool});
	}
	HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D8** direct3D) override
	{
		static FakeDirect3D s_oDirect3D;
		*direct3D = &s_oDirect3D;
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS8* caps) override
	{
		*caps = {};
		caps->DeviceType = D3DDEVTYPE_HAL;
		caps->Caps2 = m_uiCaps2;
		caps->RasterCaps = m_uiRasterCaps;
		caps->DevCaps = m_uiDevCaps;
		caps->TextureOpCaps = m_uiTextureOpCaps;
		caps->MaxSimultaneousTextures = m_uiMaxSimultaneousTextures;
		caps->VertexShaderVersion = m_uiVertexShaderVersion;
		caps->PixelShaderVersion = m_uiPixelShaderVersion;
		caps->TextureCaps = m_uiTextureCaps;
		caps->TextureFilterCaps = m_uiTextureFilterCaps;
		caps->VolumeTextureFilterCaps = m_uiTextureFilterCaps;
		caps->TextureAddressCaps = m_uiTextureAddressCaps;
		caps->MaxTextureWidth = m_uiMaxTextureWidth;
		caps->MaxTextureHeight = m_uiMaxTextureHeight;
		caps->MaxVolumeExtent = m_uiMaxVolumeExtent;
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE GetDisplayMode(D3DDISPLAYMODE* mode) override
	{
		*mode = {640, 480, 60, D3DFMT_X8R8G8B8};
		return S_OK;
	}
	virtual ~FakeDevice() = default;

	HRESULT STDMETHODCALLTYPE SetTransform(DWORD state, const D3DMATRIX* matrix) override
	{
		return Log("SetTransform", state, BytesText(matrix, sizeof(*matrix)));
	}
	HRESULT STDMETHODCALLTYPE SetRenderState(DWORD state, DWORD value) override
	{
		return Log("SetRenderState", state, value);
	}
	HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD stage, DWORD state, DWORD value) override
	{
		return Log("SetTextureStageState", stage, state, value);
	}
	HRESULT STDMETHODCALLTYPE Clear(DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR colour, float z,
	                                DWORD stencil) override
	{
		return Log("Clear", count, rects, flags, colour, BytesText(&z, sizeof(z)), stencil);
	}
	HRESULT STDMETHODCALLTYPE LightEnable(DWORD index, BOOL enable) override
	{
		return Log("LightEnable", index, enable);
	}
	HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirect3DBaseTexture8* texture) override
	{
		return Log("SetTexture", stage, NameOf(texture));
	}
	HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE type, UINT startVertex, UINT primitiveCount) override
	{
		return Log("DrawPrimitive", int{type}, startVertex, primitiveCount);
	}
	HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE type, UINT minIndex, UINT vertexCount,
	                                               UINT startIndex, UINT primitiveCount) override
	{
		return Log("DrawIndexedPrimitive", int{type}, minIndex, vertexCount, startIndex, primitiveCount);
	}
	HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT primitiveCount, const void*,
	                                          UINT stride) override
	{
		return Log("DrawPrimitiveUP", int{type}, primitiveCount, stride);
	}
	HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type, UINT minIndex, UINT vertexCount,
	                                                 UINT primitiveCount, const void*, D3DFORMAT indexFormat,
	                                                 const void* vertices, UINT stride) override
	{
		return Log("DrawIndexedPrimitiveUP", int{type}, minIndex, vertexCount, primitiveCount, int{indexFormat},
		           BytesText(vertices, std::size_t{vertexCount} * stride), stride);
	}
	HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD* declaration, const DWORD* function, DWORD* handle,
	                                             DWORD usage) override
	{
		std::string elements;
		for (; *declaration != 0xFFFFFFFF; ++declaration)
			elements += Text(*declaration) + " ";
		*handle = ++m_uiLastHandle;
		Log("CreateVertexShader", usage, elements, ShaderText(function));
		return m_eCreateVertexShader;
	}
	HRESULT STDMETHODCALLTYPE SetVertexShader(DWORD handle) override { return Log("SetVertexShader", handle); }
	HRESULT STDMETHODCALLTYPE DeleteVertexShader(DWORD handle) override { return Log("DeleteVertexShader", handle); }
	HRESULT STDMETHODCALLTYPE SetVertexShaderConstant(DWORD firstRegister, const void* data, DWORD count) override
	{
		return Log("SetVertexShaderConstant", firstRegister, BytesText(data, std::size_t{count} * 16));
	}
	HRESULT STDMETHODCALLTYPE SetStreamSource(UINT stream, IDirect3DVertexBuffer8* buffer, UINT stride) override
	{
		return Log("SetStreamSource", stream, GetNumber(buffer), stride);
	}
	HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer8* buffer, UINT baseVertex) override
	{
		return Log("SetIndices", GetNumber(buffer), baseVertex);
	}
	HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD* function, DWORD* handle) override
	{
		*handle = ++m_uiLastHandle;
		Log("CreatePixelShader", ShaderText(function));
		return m_eCreatePixelShader;
	}
	HRESULT STDMETHODCALLTYPE SetPixelShader(DWORD handle) override { return Log("SetPixelShader", handle); }
	HRESULT STDMETHODCALLTYPE DeletePixelShader(DWORD handle) override { return Log("DeletePixelShader", handle); }

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return Unexpected("QueryInterface"); }
	ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
	ULONG STDMETHODCALLTYPE Release() override { return 1; }
	HRESULT STDMETHODCALLTYPE TestCooperativeLevel() override { return Unexpected("TestCooperativeLevel"); }
	UINT STDMETHODCALLTYPE GetAvailableTextureMem() override { return 0; }
	HRESULT STDMETHODCALLTYPE ResourceManagerDiscardBytes(DWORD) override
	{
		return Unexpected("ResourceManagerDiscardBytes");
	}
	HRESULT STDMETHODCALLTYPE GetCreationParameters(void*) override { return Unexpected("GetCreationParameters"); }
	HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT, UINT, IDirect3DSurface8*) override
	{
		return Unexpected("SetCursorProperties");
	}
	void STDMETHODCALLTYPE SetCursorPosition(UINT, UINT, DWORD) override { Unexpected("SetCursorPosition"); }
	BOOL STDMETHODCALLTYPE ShowCursor(BOOL) override { return FALSE; }
	HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(void*, void**) override
	{
		return Unexpected("CreateAdditionalSwapChain");
	}
	HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS8*) override { return Unexpected("Reset"); }
	HRESULT STDMETHODCALLTYPE Present(const RECT*, const RECT*, HWND, const RGNDATA*) override
	{
		return Unexpected("Present");
	}
	HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT, UINT, IDirect3DSurface8**) override
	{
		return Unexpected("GetBackBuffer");
	}
	HRESULT STDMETHODCALLTYPE GetRasterStatus(void*) override { return Unexpected("GetRasterStatus"); }
	void STDMETHODCALLTYPE SetGammaRamp(DWORD, const D3DGAMMARAMP*) override { Unexpected("SetGammaRamp"); }
	void STDMETHODCALLTYPE GetGammaRamp(D3DGAMMARAMP*) override { Unexpected("GetGammaRamp"); }
	HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT width, UINT height, UINT depth, UINT levels, DWORD usage,
	                                              D3DFORMAT format, D3DPOOL pool,
	                                              IDirect3DVolumeTexture8** texture) override
	{
		*texture = new FakeVolumeTexture("t" + std::to_string(++m_uiLastTexture), format, width, height, depth, levels,
		                                 m_uiTexturePadding);
		return Log("CreateVolumeTexture", m_uiLastTexture, width, height, depth, levels, usage, int{format}, int{pool});
	}
	HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, void**) override
	{
		return Unexpected("CreateCubeTexture");
	}
	HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT size, DWORD usage, DWORD fvf, D3DPOOL pool,
	                                             IDirect3DVertexBuffer8** buffer) override
	{
		if (FAILED(m_eCreateVertexBuffer))
		{
			Log("CreateVertexBuffer failed");
			return m_eCreateVertexBuffer;
		}
		*buffer = new FakeVertexBuffer(++m_uiLastBuffer, size);
		return Log("CreateVertexBuffer", m_uiLastBuffer, size, usage, fvf, int{pool});
	}
	HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT size, DWORD usage, D3DFORMAT format, D3DPOOL pool,
	                                            IDirect3DIndexBuffer8** buffer) override
	{
		*buffer = new FakeIndexBuffer(++m_uiLastBuffer, size);
		return Log("CreateIndexBuffer", m_uiLastBuffer, size, usage, int{format}, int{pool});
	}
	HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT, UINT, D3DFORMAT, UINT, BOOL, IDirect3DSurface8**) override
	{
		return Unexpected("CreateRenderTarget");
	}
	HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT width, UINT height, D3DFORMAT format, UINT samples,
	                                                    IDirect3DSurface8** surface) override
	{
		if (FAILED(m_eCreateDepthSurface))
		{
			Log("CreateDepthStencilSurface failed");
			return m_eCreateDepthSurface;
		}
		*surface = new FakeSurface("depth" + std::to_string(++m_uiLastTexture), format, width, height, 0);
		return Log("CreateDepthStencilSurface", m_uiLastTexture, width, height, int{format}, samples);
	}
	HRESULT STDMETHODCALLTYPE CreateImageSurface(UINT, UINT, D3DFORMAT, IDirect3DSurface8**) override
	{
		return Unexpected("CreateImageSurface");
	}
	HRESULT STDMETHODCALLTYPE CopyRects(IDirect3DSurface8*, const RECT*, UINT, IDirect3DSurface8*,
	                                    const POINT*) override
	{
		return Unexpected("CopyRects");
	}
	HRESULT STDMETHODCALLTYPE UpdateTexture(void*, void*) override { return Unexpected("UpdateTexture"); }
	HRESULT STDMETHODCALLTYPE GetFrontBuffer(IDirect3DSurface8*) override { return Unexpected("GetFrontBuffer"); }
	HRESULT STDMETHODCALLTYPE SetRenderTarget(IDirect3DSurface8* target, IDirect3DSurface8* depth) override
	{
		return Log("SetRenderTarget", NameOf(target), NameOf(depth));
	}
	HRESULT STDMETHODCALLTYPE GetRenderTarget(IDirect3DSurface8** target) override
	{
		*target = &m_oScreen;
		m_oScreen.AddRef();
		return Log("GetRenderTarget");
	}
	HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface8** depth) override
	{
		*depth = &m_oScreenDepth;
		m_oScreenDepth.AddRef();
		return Log("GetDepthStencilSurface");
	}
	HRESULT STDMETHODCALLTYPE BeginScene() override { return Log("BeginScene"); }
	HRESULT STDMETHODCALLTYPE EndScene() override { return Log("EndScene"); }
	HRESULT STDMETHODCALLTYPE GetTransform(DWORD, D3DMATRIX*) override { return Unexpected("GetTransform"); }
	HRESULT STDMETHODCALLTYPE MultiplyTransform(DWORD, const D3DMATRIX*) override
	{
		return Unexpected("MultiplyTransform");
	}
	HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9* viewport) override
	{
		return Log("SetViewport", BytesText(viewport, sizeof(*viewport)));
	}
	HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9*) override { return Unexpected("GetViewport"); }
	HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9* material) override
	{
		return Log("SetMaterial", BytesText(material, sizeof(*material)));
	}
	HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9*) override { return Unexpected("GetMaterial"); }
	HRESULT STDMETHODCALLTYPE SetLight(DWORD index, const D3DLIGHT9* light) override
	{
		return Log("SetLight", index, BytesText(light, sizeof(*light)));
	}
	HRESULT STDMETHODCALLTYPE GetLight(DWORD, D3DLIGHT9*) override { return Unexpected("GetLight"); }
	HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD, BOOL*) override { return Unexpected("GetLightEnable"); }
	HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD, const float*) override { return Unexpected("SetClipPlane"); }
	HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD, float*) override { return Unexpected("GetClipPlane"); }
	HRESULT STDMETHODCALLTYPE GetRenderState(DWORD state, DWORD* value) override
	{
		*value = 1;
		return Log("GetRenderState", state);
	}
	HRESULT STDMETHODCALLTYPE BeginStateBlock() override { return Unexpected("BeginStateBlock"); }
	HRESULT STDMETHODCALLTYPE EndStateBlock(DWORD*) override { return Unexpected("EndStateBlock"); }
	HRESULT STDMETHODCALLTYPE ApplyStateBlock(DWORD) override { return Unexpected("ApplyStateBlock"); }
	HRESULT STDMETHODCALLTYPE CaptureStateBlock(DWORD) override { return Unexpected("CaptureStateBlock"); }
	HRESULT STDMETHODCALLTYPE DeleteStateBlock(DWORD) override { return Unexpected("DeleteStateBlock"); }
	HRESULT STDMETHODCALLTYPE CreateStateBlock(DWORD, DWORD*) override { return Unexpected("CreateStateBlock"); }
	HRESULT STDMETHODCALLTYPE SetClipStatus(const void*) override { return Unexpected("SetClipStatus"); }
	HRESULT STDMETHODCALLTYPE GetClipStatus(void*) override { return Unexpected("GetClipStatus"); }
	HRESULT STDMETHODCALLTYPE GetTexture(DWORD, IDirect3DBaseTexture8**) override { return Unexpected("GetTexture"); }
	HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD stage, DWORD state, DWORD* value) override
	{
		*value = stage * 100 + state; // tells which one is put back
		return Log("GetTextureStageState", stage, state);
	}
	HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD*) override { return Unexpected("ValidateDevice"); }
	HRESULT STDMETHODCALLTYPE GetInfo(DWORD, void*, DWORD) override { return Unexpected("GetInfo"); }
	HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT, const PALETTEENTRY*) override
	{
		return Unexpected("SetPaletteEntries");
	}
	HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT, PALETTEENTRY*) override
	{
		return Unexpected("GetPaletteEntries");
	}
	HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT) override { return Unexpected("SetCurrentTexturePalette"); }
	HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT*) override
	{
		return Unexpected("GetCurrentTexturePalette");
	}
	HRESULT STDMETHODCALLTYPE ProcessVertices(UINT, UINT, UINT, IDirect3DVertexBuffer8*, DWORD) override
	{
		return Unexpected("ProcessVertices");
	}
	HRESULT STDMETHODCALLTYPE GetVertexShader(DWORD*) override { return Unexpected("GetVertexShader"); }
	HRESULT STDMETHODCALLTYPE GetVertexShaderConstant(DWORD, void*, DWORD) override
	{
		return Unexpected("GetVertexShaderConstant");
	}
	HRESULT STDMETHODCALLTYPE GetVertexShaderDeclaration(DWORD, void*, DWORD*) override
	{
		return Unexpected("GetVertexShaderDeclaration");
	}
	HRESULT STDMETHODCALLTYPE GetVertexShaderFunction(DWORD, void*, DWORD*) override
	{
		return Unexpected("GetVertexShaderFunction");
	}
	HRESULT STDMETHODCALLTYPE GetStreamSource(UINT, IDirect3DVertexBuffer8**, UINT*) override
	{
		return Unexpected("GetStreamSource");
	}
	HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer8**, UINT*) override { return Unexpected("GetIndices"); }
	HRESULT STDMETHODCALLTYPE GetPixelShader(DWORD*) override { return Unexpected("GetPixelShader"); }
	HRESULT STDMETHODCALLTYPE SetPixelShaderConstant(DWORD firstRegister, const void* data, DWORD count) override
	{
		return Log("SetPixelShaderConstant", firstRegister, BytesText(data, std::size_t{count} * 16));
	}
	HRESULT STDMETHODCALLTYPE GetPixelShaderConstant(DWORD, void*, DWORD) override
	{
		return Unexpected("GetPixelShaderConstant");
	}
	HRESULT STDMETHODCALLTYPE GetPixelShaderFunction(DWORD, void*, DWORD*) override
	{
		return Unexpected("GetPixelShaderFunction");
	}
	HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT, const float*, const void*) override
	{
		return Unexpected("DrawRectPatch");
	}
	HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT, const float*, const void*) override
	{
		return Unexpected("DrawTriPatch");
	}
	HRESULT STDMETHODCALLTYPE DeletePatch(UINT) override { return Unexpected("DeletePatch"); }

private:
	DWORD m_uiLastHandle = 0;
	unsigned int m_uiLastBuffer = 0;
	unsigned int m_uiLastTexture = 0;
	FakeSurface m_oScreen{"screen", D3DFMT_X8R8G8B8, 640, 480, 0};
	FakeSurface m_oScreenDepth{"screendepth", D3DFMT_X8R8G8B8, 640, 480, 0};
};

} // namespace jpog::test

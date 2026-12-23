#pragma once

// A Direct3D 8 device that draws nothing and writes its calls to s_aLog, so that the original renderer and ours
// can be compared call by call. Methods nothing uses yet fail and log their name.

#include "render/FakeRenderer.h"
#include "toshi/renderd3d/Direct3D8.h"

#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>

namespace jpog::test
{

inline std::string Bytes(const void* data, std::size_t size)
{
	std::string text;
	for (std::size_t i = 0; i < size; ++i)
	{
		text += "0123456789ABCDEF"[static_cast<const unsigned char*>(data)[i] >> 4];
		text += "0123456789ABCDEF"[static_cast<const unsigned char*>(data)[i] & 15];
	}
	return text;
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

// A vertex or index buffer with its number in the order of creation, logged with its contents when it is unlocked.
template <class Interface> class FakeBuffer : public Interface
{
public:
	FakeBuffer(unsigned int number, UINT size) : m_uiNumber(number), m_aData(size) {}
	virtual ~FakeBuffer() = default;

	unsigned int GetNumber() const { return m_uiNumber; }

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return Unexpected("QueryInterface"); }
	ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
	ULONG STDMETHODCALLTYPE Release() override
	{
		Log("Release", m_uiNumber);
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
	DWORD STDMETHODCALLTYPE SetPriority(DWORD) override { return 0; }
	DWORD STDMETHODCALLTYPE GetPriority() override { return 0; }
	void STDMETHODCALLTYPE PreLoad() override {}
	DWORD STDMETHODCALLTYPE GetType() override { return 0; }
	HRESULT STDMETHODCALLTYPE Lock(UINT offset, UINT size, BYTE** data, DWORD flags) override
	{
		*data = m_aData.data() + offset;
		return Log("Lock", m_uiNumber, offset, size, flags);
	}
	HRESULT STDMETHODCALLTYPE Unlock() override
	{
		return Log("Unlock", m_uiNumber, Bytes(m_aData.data(), m_aData.size()));
	}
	HRESULT STDMETHODCALLTYPE GetDesc(void*) override { return Unexpected("GetDesc"); }

private:
	unsigned int m_uiNumber;
	std::vector<BYTE> m_aData;
};

using FakeVertexBuffer = FakeBuffer<IDirect3DVertexBuffer8>;
using FakeIndexBuffer = FakeBuffer<IDirect3DIndexBuffer8>;

class FakeDevice : public IDirect3DDevice8
{
public:
	virtual ~FakeDevice() = default;

	HRESULT STDMETHODCALLTYPE SetTransform(DWORD state, const D3DMATRIX* matrix) override
	{
		return Log("SetTransform", state, Bytes(matrix, sizeof(*matrix)));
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
		return Log("Clear", count, rects, flags, colour, Bytes(&z, sizeof(z)), stencil);
	}
	HRESULT STDMETHODCALLTYPE LightEnable(DWORD index, BOOL enable) override
	{
		return Log("LightEnable", index, enable);
	}
	HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirect3DTexture8* texture) override
	{
		return Log("SetTexture", stage, texture);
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
		           Bytes(vertices, std::size_t{vertexCount} * stride), stride);
	}
	HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD*, const DWORD*, DWORD* handle, DWORD usage) override
	{
		*handle = ++m_uiLastHandle;
		return Log("CreateVertexShader", usage);
	}
	HRESULT STDMETHODCALLTYPE SetVertexShader(DWORD handle) override { return Log("SetVertexShader", handle); }
	HRESULT STDMETHODCALLTYPE DeleteVertexShader(DWORD handle) override { return Log("DeleteVertexShader", handle); }
	HRESULT STDMETHODCALLTYPE SetVertexShaderConstant(DWORD firstRegister, const void* data, DWORD count) override
	{
		return Log("SetVertexShaderConstant", firstRegister, Bytes(data, std::size_t{count} * 16));
	}
	HRESULT STDMETHODCALLTYPE SetStreamSource(UINT stream, IDirect3DVertexBuffer8* buffer, UINT stride) override
	{
		return Log("SetStreamSource", stream, buffer, stride);
	}
	HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer8* buffer, UINT baseVertex) override
	{
		return Log("SetIndices", buffer, baseVertex);
	}
	HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD*, DWORD* handle) override
	{
		*handle = ++m_uiLastHandle;
		return Log("CreatePixelShader");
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
	HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D8**) override { return Unexpected("GetDirect3D"); }
	HRESULT STDMETHODCALLTYPE GetDeviceCaps(void*) override { return Unexpected("GetDeviceCaps"); }
	HRESULT STDMETHODCALLTYPE GetDisplayMode(D3DDISPLAYMODE*) override { return Unexpected("GetDisplayMode"); }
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
	HRESULT STDMETHODCALLTYPE Reset(void*) override { return Unexpected("Reset"); }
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
	HRESULT STDMETHODCALLTYPE CreateTexture(UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture8**) override
	{
		return Unexpected("CreateTexture");
	}
	HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, void**) override
	{
		return Unexpected("CreateVolumeTexture");
	}
	HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, void**) override
	{
		return Unexpected("CreateCubeTexture");
	}
	HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT size, DWORD usage, DWORD fvf, D3DPOOL pool,
	                                             IDirect3DVertexBuffer8** buffer) override
	{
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
	HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT, UINT, D3DFORMAT, UINT, IDirect3DSurface8**) override
	{
		return Unexpected("CreateDepthStencilSurface");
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
	HRESULT STDMETHODCALLTYPE SetRenderTarget(IDirect3DSurface8*, IDirect3DSurface8*) override
	{
		return Unexpected("SetRenderTarget");
	}
	HRESULT STDMETHODCALLTYPE GetRenderTarget(IDirect3DSurface8**) override { return Unexpected("GetRenderTarget"); }
	HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface8**) override
	{
		return Unexpected("GetDepthStencilSurface");
	}
	HRESULT STDMETHODCALLTYPE BeginScene() override { return Unexpected("BeginScene"); }
	HRESULT STDMETHODCALLTYPE EndScene() override { return Unexpected("EndScene"); }
	HRESULT STDMETHODCALLTYPE GetTransform(DWORD, D3DMATRIX*) override { return Unexpected("GetTransform"); }
	HRESULT STDMETHODCALLTYPE MultiplyTransform(DWORD, const D3DMATRIX*) override
	{
		return Unexpected("MultiplyTransform");
	}
	HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9*) override { return Unexpected("SetViewport"); }
	HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9*) override { return Unexpected("GetViewport"); }
	HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9*) override { return Unexpected("SetMaterial"); }
	HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9*) override { return Unexpected("GetMaterial"); }
	HRESULT STDMETHODCALLTYPE SetLight(DWORD, const D3DLIGHT9*) override { return Unexpected("SetLight"); }
	HRESULT STDMETHODCALLTYPE GetLight(DWORD, D3DLIGHT9*) override { return Unexpected("GetLight"); }
	HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD, BOOL*) override { return Unexpected("GetLightEnable"); }
	HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD, const float*) override { return Unexpected("SetClipPlane"); }
	HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD, float*) override { return Unexpected("GetClipPlane"); }
	HRESULT STDMETHODCALLTYPE GetRenderState(DWORD, DWORD*) override { return Unexpected("GetRenderState"); }
	HRESULT STDMETHODCALLTYPE BeginStateBlock() override { return Unexpected("BeginStateBlock"); }
	HRESULT STDMETHODCALLTYPE EndStateBlock(DWORD*) override { return Unexpected("EndStateBlock"); }
	HRESULT STDMETHODCALLTYPE ApplyStateBlock(DWORD) override { return Unexpected("ApplyStateBlock"); }
	HRESULT STDMETHODCALLTYPE CaptureStateBlock(DWORD) override { return Unexpected("CaptureStateBlock"); }
	HRESULT STDMETHODCALLTYPE DeleteStateBlock(DWORD) override { return Unexpected("DeleteStateBlock"); }
	HRESULT STDMETHODCALLTYPE CreateStateBlock(DWORD, DWORD*) override { return Unexpected("CreateStateBlock"); }
	HRESULT STDMETHODCALLTYPE SetClipStatus(const void*) override { return Unexpected("SetClipStatus"); }
	HRESULT STDMETHODCALLTYPE GetClipStatus(void*) override { return Unexpected("GetClipStatus"); }
	HRESULT STDMETHODCALLTYPE GetTexture(DWORD, IDirect3DTexture8**) override { return Unexpected("GetTexture"); }
	HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD, DWORD, DWORD*) override
	{
		return Unexpected("GetTextureStageState");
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
	HRESULT STDMETHODCALLTYPE SetPixelShaderConstant(DWORD, const void*, DWORD) override
	{
		return Unexpected("SetPixelShaderConstant");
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
};

} // namespace jpog::test

#pragma once

// The parts of Direct3D 8 the renderer uses. The Windows SDK no longer has d3d8.h, so the interface is
// declared here, in the order of its public documentation; the types it shares with Direct3D 9 come from the
// SDK. Render states, texture stage states and transforms are plain numbers, because their enums differ.

#include "common/layout.h"

#include <windows.h>
#include <d3d9types.h>
#include <unknwn.h>

struct IDirect3D8;
struct IDirect3DBaseTexture8;
struct IDirect3DDevice8;
struct IDirect3DIndexBuffer8;
struct IDirect3DSurface8;
struct IDirect3DTexture8;
struct IDirect3DVertexBuffer8;
struct IDirect3DVolumeTexture8;

// Structures that differ from those of Direct3D 9.

struct D3DCAPS8
{
	D3DDEVTYPE DeviceType;
	DWORD AdapterOrdinal;
	DWORD Caps;
	DWORD Caps2;
	DWORD Caps3;
	DWORD PresentationIntervals;
	DWORD CursorCaps;
	DWORD DevCaps;
	DWORD PrimitiveMiscCaps;
	DWORD RasterCaps;
	DWORD ZCmpCaps;
	DWORD SrcBlendCaps;
	DWORD DestBlendCaps;
	DWORD AlphaCmpCaps;
	DWORD ShadeCaps;
	DWORD TextureCaps;
	DWORD TextureFilterCaps;
	DWORD CubeTextureFilterCaps;
	DWORD VolumeTextureFilterCaps;
	DWORD TextureAddressCaps;
	DWORD VolumeTextureAddressCaps;
	DWORD LineCaps;
	DWORD MaxTextureWidth;
	DWORD MaxTextureHeight;
	DWORD MaxVolumeExtent;
	DWORD MaxTextureRepeat;
	DWORD MaxTextureAspectRatio;
	DWORD MaxAnisotropy;
	float MaxVertexW;
	float GuardBandLeft;
	float GuardBandTop;
	float GuardBandRight;
	float GuardBandBottom;
	float ExtentsAdjust;
	DWORD StencilCaps;
	DWORD FVFCaps;
	DWORD TextureOpCaps;
	DWORD MaxTextureBlendStages;
	DWORD MaxSimultaneousTextures;
	DWORD VertexProcessingCaps;
	DWORD MaxActiveLights;
	DWORD MaxUserClipPlanes;
	DWORD MaxVertexBlendMatrices;
	DWORD MaxVertexBlendMatrixIndex;
	float MaxPointSize;
	DWORD MaxPrimitiveCount;
	DWORD MaxVertexIndex;
	DWORD MaxStreams;
	DWORD MaxStreamStride;
	DWORD VertexShaderVersion;
	DWORD MaxVertexShaderConst;
	DWORD PixelShaderVersion;
	float MaxPixelShaderValue;
};

JPOG_ASSERT_SIZE(D3DCAPS8, 0xD4);

struct D3DADAPTER_IDENTIFIER8
{
	char Driver[512];
	char Description[512];
	WORD DriverVersion[4]; // build, sub-version, version, product
	DWORD VendorId;
	DWORD DeviceId;
	DWORD SubSysId;
	DWORD Revision;
	GUID DeviceIdentifier;
	DWORD WHQLLevel;
};

JPOG_ASSERT_SIZE(D3DADAPTER_IDENTIFIER8, 0x42C);

struct D3DSURFACE_DESC8
{
	D3DFORMAT Format;
	D3DRESOURCETYPE Type;
	DWORD Usage;
	D3DPOOL Pool;
	DWORD Size;
	DWORD MultiSampleType;
	DWORD Width;
	DWORD Height;
};

struct D3DVOLUME_DESC8
{
	D3DFORMAT Format;
	D3DRESOURCETYPE Type;
	DWORD Usage;
	D3DPOOL Pool;
	DWORD Size;
	DWORD Width;
	DWORD Height;
	DWORD Depth;
};

struct D3DPRESENT_PARAMETERS8
{
	DWORD BackBufferWidth;
	DWORD BackBufferHeight;
	D3DFORMAT BackBufferFormat;
	DWORD BackBufferCount;
	DWORD MultiSampleType;
	D3DSWAPEFFECT SwapEffect;
	HWND hDeviceWindow;
	BOOL Windowed;
	BOOL EnableAutoDepthStencil;
	D3DFORMAT AutoDepthStencilFormat;
	DWORD Flags;
	DWORD FullScreen_RefreshRateInHz;
	DWORD FullScreen_PresentationInterval;
};

JPOG_ASSERT_SIZE(D3DPRESENT_PARAMETERS8, 0x34);

constexpr DWORD D3D8CAPS2_FULLSCREENGAMMA = 0x00020000;
constexpr DWORD D3D8CAPS2_CANRENDERWINDOWED = 0x00080000;
constexpr DWORD D3D8DEVCAPS_HWTRANSFORMANDLIGHT = 0x00010000;
constexpr DWORD D3D8DEVCAPS_PUREDEVICE = 0x00100000;
constexpr DWORD D3D8DEVCAPS_NPATCHES = 0x01000000;
constexpr DWORD D3D8PRASTERCAPS_MIPMAPLODBIAS = 0x2000;
constexpr DWORD D3D8PTEXTURECAPS_VOLUMEMAP = 0x2000;
constexpr DWORD D3D8PTFILTERCAPS_MIPFLINEAR = 0x20000;
constexpr DWORD D3D8PTADDRESSCAPS_MIRROR = 0x2;
constexpr DWORD D3D8PTADDRESSCAPS_CLAMP = 0x4;
constexpr DWORD D3D8TEXOPCAPS_MODULATE = 0x8;
constexpr DWORD D3D8ENUM_NO_WHQL_LEVEL = 2; // looking the driver's certificate up takes seconds
constexpr DWORD D3D8CREATE_SOFTWARE_VERTEXPROCESSING = 0x20;
constexpr DWORD D3D8CREATE_HARDWARE_VERTEXPROCESSING = 0x40;
constexpr DWORD D3D8CREATE_MIXED_VERTEXPROCESSING = 0x80;

// Texture stage states that Direct3D 9 moved to its samplers.
constexpr DWORD D3D8TSS_ADDRESSU = 13;
constexpr DWORD D3D8TSS_ADDRESSV = 14;
constexpr DWORD D3D8TSS_MAGFILTER = 16;
constexpr DWORD D3D8TSS_MINFILTER = 17;
constexpr DWORD D3D8TSS_MIPFILTER = 18;
constexpr DWORD D3D8TSS_MIPMAPLODBIAS = 19;
constexpr DWORD D3D8TSS_ADDRESSW = 25;

constexpr DWORD D3D8TS_WORLD = 256;
constexpr DWORD D3D8RS_ZBIAS = 47; // 0 to 16, higher ones are drawn in front

struct IDirect3D8 : IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE RegisterSoftwareDevice(void*) = 0;
	virtual UINT STDMETHODCALLTYPE GetAdapterCount() = 0;
	virtual HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(UINT adapter, DWORD flags,
	                                                       D3DADAPTER_IDENTIFIER8* identifier) = 0;
	virtual UINT STDMETHODCALLTYPE GetAdapterModeCount(UINT adapter) = 0;
	virtual HRESULT STDMETHODCALLTYPE EnumAdapterModes(UINT adapter, UINT index, D3DDISPLAYMODE* mode) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(UINT adapter, D3DDISPLAYMODE* mode) = 0;
	virtual HRESULT STDMETHODCALLTYPE CheckDeviceType(UINT adapter, D3DDEVTYPE type, D3DFORMAT display,
	                                                  D3DFORMAT backBuffer, BOOL windowed) = 0;
	virtual HRESULT STDMETHODCALLTYPE CheckDeviceFormat(UINT adapter, D3DDEVTYPE type, D3DFORMAT display, DWORD usage,
	                                                    D3DRESOURCETYPE resource, D3DFORMAT format) = 0;
	virtual HRESULT STDMETHODCALLTYPE CheckDeviceMultiSampleType(UINT, D3DDEVTYPE, D3DFORMAT, BOOL, DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(UINT adapter, D3DDEVTYPE type, D3DFORMAT display,
	                                                         D3DFORMAT target, D3DFORMAT depthStencil) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDeviceCaps(UINT adapter, D3DDEVTYPE type, D3DCAPS8* caps) = 0;
	virtual HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(UINT adapter) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateDevice(UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags,
	                                               D3DPRESENT_PARAMETERS8* parameters, IDirect3DDevice8** device) = 0;
};

struct IDirect3DResource8 : IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice8** device) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void*, DWORD, DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void*, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) = 0;
	virtual DWORD STDMETHODCALLTYPE SetPriority(DWORD) = 0;
	virtual DWORD STDMETHODCALLTYPE GetPriority() = 0;
	virtual void STDMETHODCALLTYPE PreLoad() = 0;
	virtual DWORD STDMETHODCALLTYPE GetType() = 0;
};

struct IDirect3DSurface8 : IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice8** device) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void*, DWORD, DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void*, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetContainer(REFIID, void**) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC8* desc) = 0;
	virtual HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE UnlockRect() = 0;
};

struct IDirect3DVolume8 : IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice8** device) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void*, DWORD, DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void*, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetContainer(REFIID, void**) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDesc(D3DVOLUME_DESC8* desc) = 0;
	virtual HRESULT STDMETHODCALLTYPE LockBox(D3DLOCKED_BOX* locked, const D3DBOX* box, DWORD flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE UnlockBox() = 0;
};

struct IDirect3DBaseTexture8 : IDirect3DResource8
{
	virtual DWORD STDMETHODCALLTYPE SetLOD(DWORD) = 0;
	virtual DWORD STDMETHODCALLTYPE GetLOD() = 0;
	virtual DWORD STDMETHODCALLTYPE GetLevelCount() = 0;
};

struct IDirect3DVolumeTexture8 : IDirect3DBaseTexture8
{
	virtual HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT level, D3DVOLUME_DESC8* desc) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetVolumeLevel(UINT level, IDirect3DVolume8** volume) = 0;
	virtual HRESULT STDMETHODCALLTYPE LockBox(UINT level, D3DLOCKED_BOX* locked, const D3DBOX* box, DWORD flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE UnlockBox(UINT level) = 0;
	virtual HRESULT STDMETHODCALLTYPE AddDirtyBox(const D3DBOX*) = 0;
};

struct IDirect3DTexture8 : IDirect3DBaseTexture8
{
	virtual HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT level, D3DSURFACE_DESC8* desc) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT level, IDirect3DSurface8** surface) = 0;
	virtual HRESULT STDMETHODCALLTYPE LockRect(UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE UnlockRect(UINT level) = 0;
	virtual HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT*) = 0;
};

struct IDirect3DVertexBuffer8 : IDirect3DResource8
{
	virtual HRESULT STDMETHODCALLTYPE Lock(UINT offset, UINT size, BYTE** data, DWORD flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE Unlock() = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDesc(void*) = 0;
};

struct IDirect3DIndexBuffer8 : IDirect3DResource8
{
	virtual HRESULT STDMETHODCALLTYPE Lock(UINT offset, UINT size, BYTE** data, DWORD flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE Unlock() = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDesc(void*) = 0;
};

struct IDirect3DDevice8 : IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE TestCooperativeLevel() = 0;
	virtual UINT STDMETHODCALLTYPE GetAvailableTextureMem() = 0;
	virtual HRESULT STDMETHODCALLTYPE ResourceManagerDiscardBytes(DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D8**) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS8* caps) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDisplayMode(D3DDISPLAYMODE*) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetCreationParameters(void*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT, UINT, IDirect3DSurface8*) = 0;
	virtual void STDMETHODCALLTYPE SetCursorPosition(UINT x, UINT y, DWORD flags) = 0;
	virtual BOOL STDMETHODCALLTYPE ShowCursor(BOOL show) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(void*, void**) = 0;
	virtual HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS8* parameters) = 0;
	virtual HRESULT STDMETHODCALLTYPE Present(const RECT* source, const RECT* target, HWND window,
	                                          const RGNDATA* dirtyRegion) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT index, UINT type, IDirect3DSurface8** surface) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetRasterStatus(void*) = 0;
	virtual void STDMETHODCALLTYPE SetGammaRamp(DWORD flags, const D3DGAMMARAMP* ramp) = 0;
	virtual void STDMETHODCALLTYPE GetGammaRamp(D3DGAMMARAMP* ramp) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format,
	                                                D3DPOOL pool, IDirect3DTexture8** texture) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT width, UINT height, UINT depth, UINT levels, DWORD usage,
	                                                      D3DFORMAT format, D3DPOOL pool,
	                                                      IDirect3DVolumeTexture8** texture) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, void**) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT size, DWORD usage, DWORD fvf, D3DPOOL pool,
	                                                     IDirect3DVertexBuffer8** buffer) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT size, DWORD usage, D3DFORMAT format, D3DPOOL pool,
	                                                    IDirect3DIndexBuffer8** buffer) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT, UINT, D3DFORMAT, UINT, BOOL, IDirect3DSurface8**) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT width, UINT height, D3DFORMAT format, UINT samples,
	                                                            IDirect3DSurface8** surface) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateImageSurface(UINT width, UINT height, D3DFORMAT format,
	                                                     IDirect3DSurface8** surface) = 0;
	virtual HRESULT STDMETHODCALLTYPE CopyRects(IDirect3DSurface8* source, const RECT* rects, UINT count,
	                                            IDirect3DSurface8* target, const POINT* points) = 0;
	virtual HRESULT STDMETHODCALLTYPE UpdateTexture(void*, void*) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetFrontBuffer(IDirect3DSurface8* target) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetRenderTarget(IDirect3DSurface8* target, IDirect3DSurface8* depth) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetRenderTarget(IDirect3DSurface8** target) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface8** depth) = 0;
	virtual HRESULT STDMETHODCALLTYPE BeginScene() = 0;
	virtual HRESULT STDMETHODCALLTYPE EndScene() = 0;
	virtual HRESULT STDMETHODCALLTYPE Clear(DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR colour, float z,
	                                        DWORD stencil) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetTransform(DWORD state, const D3DMATRIX* matrix) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetTransform(DWORD, D3DMATRIX*) = 0;
	virtual HRESULT STDMETHODCALLTYPE MultiplyTransform(DWORD, const D3DMATRIX*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9* viewport) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9* material) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetLight(DWORD index, const D3DLIGHT9* light) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetLight(DWORD, D3DLIGHT9*) = 0;
	virtual HRESULT STDMETHODCALLTYPE LightEnable(DWORD index, BOOL enable) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD, BOOL*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD index, const float* plane) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD, float*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetRenderState(DWORD state, DWORD value) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetRenderState(DWORD, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE BeginStateBlock() = 0;
	virtual HRESULT STDMETHODCALLTYPE EndStateBlock(DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE ApplyStateBlock(DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE CaptureStateBlock(DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE DeleteStateBlock(DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateStateBlock(DWORD, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetClipStatus(const void*) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetClipStatus(void*) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetTexture(DWORD, IDirect3DBaseTexture8**) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirect3DBaseTexture8* texture) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD, DWORD, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD stage, DWORD state, DWORD value) = 0;
	virtual HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetInfo(DWORD, void*, DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT, const PALETTEENTRY*) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT, PALETTEENTRY*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT*) = 0;
	virtual HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE type, UINT startVertex, UINT primitiveCount) = 0;
	virtual HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE type, UINT minIndex, UINT vertexCount,
	                                                       UINT startIndex, UINT primitiveCount) = 0;
	virtual HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT primitiveCount, const void* vertices,
	                                                  UINT stride) = 0;
	virtual HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type, UINT minIndex, UINT vertexCount,
	                                                         UINT primitiveCount, const void* indices,
	                                                         D3DFORMAT indexFormat, const void* vertices,
	                                                         UINT stride) = 0;
	virtual HRESULT STDMETHODCALLTYPE ProcessVertices(UINT, UINT, UINT, IDirect3DVertexBuffer8*, DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD* declaration, const DWORD* function, DWORD* handle,
	                                                     DWORD usage) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetVertexShader(DWORD handle) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetVertexShader(DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE DeleteVertexShader(DWORD handle) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetVertexShaderConstant(DWORD firstRegister, const void* data, DWORD count) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetVertexShaderConstant(DWORD, void*, DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetVertexShaderDeclaration(DWORD, void*, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetVertexShaderFunction(DWORD, void*, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetStreamSource(UINT stream, IDirect3DVertexBuffer8* buffer, UINT stride) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetStreamSource(UINT, IDirect3DVertexBuffer8**, UINT*) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer8* buffer, UINT baseVertex) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer8**, UINT*) = 0;
	virtual HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD* function, DWORD* handle) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetPixelShader(DWORD handle) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetPixelShader(DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE DeletePixelShader(DWORD handle) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetPixelShaderConstant(DWORD firstRegister, const void* data, DWORD count) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetPixelShaderConstant(DWORD, void*, DWORD) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetPixelShaderFunction(DWORD, void*, DWORD*) = 0;
	virtual HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT, const float*, const void*) = 0;
	virtual HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT, const float*, const void*) = 0;
	virtual HRESULT STDMETHODCALLTYPE DeletePatch(UINT) = 0;
};

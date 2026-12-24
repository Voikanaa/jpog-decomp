#include "renderd3d/D3DRenderer.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/render/TViewport.h"
#include "toshi/renderd3d/TRenderCaptureD3D.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"

#include <algorithm>
#include <cstring>
#include <doctest/doctest.h>
#include <iterator>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

// The private functions of ours that the tests call.
struct PrivateFunctions
{
	using BuildAdapterDatabase = void (TRenderD3DInterface::*)();
	using GetNumAdapters = int (TRenderD3DInterface::*)();
	using Transform = float (TRenderD3DInterface::*)(float, float);
	using Normalize = float (TRenderD3DInterface::*)(float) const;

	static inline BuildAdapterDatabase s_fnBuildAdapterDatabase;
	static inline BuildAdapterDatabase s_fnDestroyAdapterDatabase;
	static inline GetNumAdapters s_fnGetNumAdapters;
	static inline Transform s_fnTransformGamma;
	static inline Transform s_fnTransformContrast;
	static inline Transform s_fnTransformBrightness;
	static inline Normalize s_fnNormalizeValue;
	static inline Normalize s_fnDeNormalizeValue;
};

// Explicit instantiations may name private members.
template <auto& Target, auto Function> struct Expose
{
	static inline const bool s_bDone = (Target = Function, true);
};
template struct Expose<PrivateFunctions::s_fnBuildAdapterDatabase, &TRenderD3DInterface::BuildAdapterDatabase>;
template struct Expose<PrivateFunctions::s_fnDestroyAdapterDatabase, &TRenderD3DInterface::DestroyAdapterDatabase>;
template struct Expose<PrivateFunctions::s_fnGetNumAdapters, &TRenderD3DInterface::GetNumAdapters>;
template struct Expose<PrivateFunctions::s_fnTransformGamma, &TRenderD3DInterface::TransformGamma>;
template struct Expose<PrivateFunctions::s_fnTransformContrast, &TRenderD3DInterface::TransformContrast>;
template struct Expose<PrivateFunctions::s_fnTransformBrightness, &TRenderD3DInterface::TransformBrightness>;
template struct Expose<PrivateFunctions::s_fnNormalizeValue, &TRenderD3DInterface::NormalizeValue>;
template struct Expose<PrivateFunctions::s_fnDeNormalizeValue, &TRenderD3DInterface::DeNormalizeValue>;

constexpr HRESULT DEVICE_LOST = static_cast<HRESULT>(0x88760868);
constexpr HRESULT DEVICE_NOT_RESET = static_cast<HRESULT>(0x88760869);

// A device whose display can be lost. What the original's font for debug text does isn't logged, as ours works
// differently.
class DisplayFakeDevice : public FakeDevice
{
public:
	HRESULT m_ePresent = S_OK;
	HRESULT m_eCooperativeLevel = S_OK;
	HRESULT m_eBeginScene = S_OK;
	HRESULT m_eEndScene = S_OK;
	HRESULT m_eReset = S_OK;
	UINT m_uiScreenWidth = 1024;
	UINT m_uiScreenHeight = 768;

	ULONG STDMETHODCALLTYPE Release() override { return static_cast<ULONG>(Log("device released")); }
	HRESULT STDMETHODCALLTYPE BeginStateBlock() override
	{
		m_bRecording = true;
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE EndStateBlock(DWORD* handle) override
	{
		m_bRecording = false;
		*handle = 1;
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE DeleteStateBlock(DWORD) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE SetRenderState(DWORD state, DWORD value) override
	{
		return m_bRecording ? S_OK : FakeDevice::SetRenderState(state, value);
	}
	HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD stage, DWORD state, DWORD value) override
	{
		return m_bRecording ? S_OK : FakeDevice::SetTextureStageState(stage, state, value);
	}
	HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirect3DBaseTexture8* texture) override
	{
		return m_bRecording ? S_OK : FakeDevice::SetTexture(stage, texture);
	}
	HRESULT STDMETHODCALLTYPE CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format,
	                                        D3DPOOL pool, IDirect3DTexture8** texture) override
	{
		if (width < 256)
			return FakeDevice::CreateTexture(width, height, levels, usage, format, pool, texture);
		*texture = new FakeD3DTexture("texture", format, width, height, levels, 0);
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT size, DWORD, DWORD, D3DPOOL,
	                                             IDirect3DVertexBuffer8** buffer) override
	{
		*buffer = new QuietVertexBuffer(0, size);
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE BeginScene() override
	{
		Log("BeginScene");
		return m_eBeginScene;
	}
	HRESULT STDMETHODCALLTYPE EndScene() override
	{
		Log("EndScene");
		return m_eEndScene;
	}
	HRESULT STDMETHODCALLTYPE Present(const RECT* source, const RECT* target, HWND window,
	                                  const RGNDATA* dirtyRegion) override
	{
		Log("Present", source, target, window, dirtyRegion);
		return m_ePresent;
	}
	HRESULT STDMETHODCALLTYPE TestCooperativeLevel() override
	{
		Log("TestCooperativeLevel");
		return m_eCooperativeLevel;
	}
	HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS8* parameters) override
	{
		Log("Reset", BytesText(parameters, sizeof(*parameters)));
		return m_eReset;
	}
	BOOL STDMETHODCALLTYPE ShowCursor(BOOL show) override
	{
		Log("ShowCursor", show);
		return FALSE;
	}
	HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9* viewport) override
	{
		return Log("SetViewport", BytesText(viewport, sizeof(*viewport)));
	}
	void STDMETHODCALLTYPE SetGammaRamp(DWORD flags, const D3DGAMMARAMP* ramp) override
	{
		Log("SetGammaRamp", flags, BytesText(ramp, sizeof(*ramp)));
	}
	HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT index, UINT type, IDirect3DSurface8** surface) override
	{
		*surface = new FakeSurface("screen", D3DFMT_X8R8G8B8, 640, 480, 0);
		return Log("GetBackBuffer", index, type);
	}
	HRESULT STDMETHODCALLTYPE GetRenderTarget(IDirect3DSurface8** target) override
	{
		// Ours doesn't ask, because nothing uses the answer.
		*target = nullptr;
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE CreateImageSurface(UINT width, UINT height, D3DFORMAT format,
	                                             IDirect3DSurface8** surface) override
	{
		*surface = new FakeSurface("image", format, width, height, 12);
		return Log("CreateImageSurface", width, height, int{format});
	}
	// The colour of each pixel tells where it is.
	HRESULT STDMETHODCALLTYPE GetFrontBuffer(IDirect3DSurface8* target) override
	{
		D3DLOCKED_RECT locked;
		target->LockRect(&locked, nullptr, 0);
		for (UINT y = 0; y < m_uiScreenHeight; ++y)
		{
			auto* row = reinterpret_cast<DWORD*>(static_cast<BYTE*>(locked.pBits) + y * locked.Pitch);
			for (UINT x = 0; x < m_uiScreenWidth; ++x)
				row[x] = y << 12 | x;
		}
		return Log("GetFrontBuffer");
	}

private:
	class QuietVertexBuffer : public FakeVertexBuffer
	{
	public:
		using FakeBuffer::FakeBuffer;
		HRESULT STDMETHODCALLTYPE Lock(UINT, UINT, BYTE** data, DWORD) override
		{
			*data = m_aBytes;
			return S_OK;
		}
		HRESULT STDMETHODCALLTYPE Unlock() override { return S_OK; }

	protected:
		void OnLastRelease() override {}

	private:
		BYTE m_aBytes[1] = {};
	};

	bool m_bRecording = false;
};

// Two graphics cards: the second one can't do much.
class DisplayDirect3D : public FakeDirect3D
{
public:
	DisplayFakeDevice m_oDevice;
	HRESULT m_eCreateDevice = S_OK;

	UINT STDMETHODCALLTYPE GetAdapterCount() override { return 2; }
	HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(UINT adapter, DWORD flags,
	                                               D3DADAPTER_IDENTIFIER8* identifier) override
	{
		auto* bytes = reinterpret_cast<unsigned char*>(identifier);
		for (std::size_t i = 0; i < sizeof(*identifier); ++i)
			bytes[i] = static_cast<unsigned char>(i * 7 + adapter);
		strcpy_s(identifier->Driver, adapter == 0 ? "fast.dll" : "slow.dll");
		strcpy_s(identifier->Description, adapter == 0 ? "Fast card" : "Slow card");
		return Log("GetAdapterIdentifier", adapter, flags);
	}
	UINT STDMETHODCALLTYPE GetAdapterModeCount(UINT adapter) override { return adapter == 0 ? 5 : 2; }
	HRESULT STDMETHODCALLTYPE EnumAdapterModes(UINT adapter, UINT index, D3DDISPLAYMODE* mode) override
	{
		constexpr D3DDISPLAYMODE modes[] = {{640, 480, 60, D3DFMT_R5G6B5},
		                                    {640, 480, 60, D3DFMT_X8R8G8B8},
		                                    {800, 600, 75, D3DFMT_X1R5G5B5},
		                                    {1024, 768, 85, D3DFMT_X8R8G8B8},
		                                    {1024, 768, 85, D3DFMT_X4R4G4B4}};
		*mode = modes[index];
		return Log("EnumAdapterModes", adapter, index);
	}
	HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(UINT, D3DDISPLAYMODE* mode) override
	{
		*mode = {1024, 768, 60, D3DFMT_X8R8G8B8};
		return S_OK;
	}
	HRESULT STDMETHODCALLTYPE CheckDeviceType(UINT adapter, D3DDEVTYPE type, D3DFORMAT display, D3DFORMAT backBuffer,
	                                          BOOL windowed) override
	{
		Log("CheckDeviceType", adapter, int{type}, int{display}, int{backBuffer}, windowed);
		return adapter == 1 && type == D3DDEVTYPE_REF && display == D3DFMT_R5G6B5 ? E_FAIL : S_OK;
	}
	HRESULT STDMETHODCALLTYPE CheckDeviceFormat(UINT adapter, D3DDEVTYPE type, D3DFORMAT display, DWORD usage,
	                                            D3DRESOURCETYPE resource, D3DFORMAT format) override
	{
		if (usage == 0 && resource == D3DRTYPE_TEXTURE && format == D3DFMT_A4R4G4B4)
			return S_OK; // for the original's font
		Log("CheckDeviceFormat", adapter, int{type}, int{display}, usage, int{resource}, int{format});
		return format == D3DFMT_D32 || format == D3DFMT_X8R8G8B8 ? E_FAIL : S_OK;
	}
	HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(UINT adapter, D3DDEVTYPE type, D3DFORMAT display, D3DFORMAT target,
	                                                 D3DFORMAT depthStencil) override
	{
		Log("CheckDepthStencilMatch", adapter, int{type}, int{display}, int{target}, int{depthStencil});
		return depthStencil == D3DFMT_D15S1 ? E_FAIL : S_OK;
	}
	HRESULT STDMETHODCALLTYPE GetDeviceCaps(UINT adapter, D3DDEVTYPE type, D3DCAPS8* caps) override
	{
		*caps = {};
		caps->DeviceType = type;
		caps->AdapterOrdinal = adapter;
		caps->MaxTextureWidth = 2048;
		caps->MaxTextureHeight = 1024;
		if (adapter == 0)
		{
			caps->Caps2 = D3D8CAPS2_CANRENDERWINDOWED;
			caps->DevCaps = D3D8DEVCAPS_HWTRANSFORMANDLIGHT | D3D8DEVCAPS_NPATCHES;
			if (type == D3DDEVTYPE_HAL)
				caps->DevCaps |= D3D8DEVCAPS_PUREDEVICE;
		}
		else
			caps->DevCaps = D3D8DEVCAPS_PUREDEVICE;
		return Log("GetDeviceCaps", adapter, int{type});
	}
	HRESULT STDMETHODCALLTYPE CreateDevice(UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags,
	                                       D3DPRESENT_PARAMETERS8* parameters, IDirect3DDevice8** device) override
	{
		Log("CreateDevice", adapter, int{type}, window, flags, BytesText(parameters, sizeof(*parameters)));
		*device = SUCCEEDED(m_eCreateDevice) ? &m_oDevice : nullptr;
		return m_eCreateDevice;
	}
	ULONG STDMETHODCALLTYPE Release() override { return static_cast<ULONG>(Log("Direct3D released")); }
};

// A whole renderer, the original's or ours, on a fake Direct3D and with a window that is never visible.
class DisplaySide : public D3DSide
{
public:
	explicit DisplaySide(bool original) : D3DSide(original)
	{
		if (original)
		{
			REQUIRE(OriginalModule::TRenderD3DInterface().IsLoaded());
			OriginalModule::TRenderD3DInterface().Get<Method<void*>>("??0TRenderD3DInterface@Toshi@@QAE@XZ")(m_aMemory);
		}
		else
			new (m_aMemory) TRenderD3DInterface();
		// The same for both sides, because the calls contain it.
		static const HWND s_hWindow =
		    CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
		At<IDirect3D8*>(D3D) = &m_oDirect3D;
		SetWindowPos(s_hWindow, nullptr, 0, 0, 0, 0, 0);
		EnableWindow(s_hWindow, FALSE);
		At<HWND>(WINDOW) = s_hWindow;
	}
	~DisplaySide()
	{
		// Not the renderer's to destroy.
		At<HWND>(WINDOW) = nullptr;
		At<IDirect3D8*>(D3D) = nullptr;
		if (IsOriginal())
			OriginalModule::TRenderD3DInterface().Get<Method<void>>("??1TRenderD3DInterface@Toshi@@UAE@XZ")(m_aMemory);
		else
			Get()->~TRenderD3DInterface();
	}

	TRenderD3DInterface* Get() { return reinterpret_cast<TRenderD3DInterface*>(m_aMemory); }
	TRenderD3DInterface* operator->() { return Get(); }
	DisplayFakeDevice& GetFakeDevice() { return m_oDirect3D.m_oDevice; }
	DisplayDirect3D& GetFakeDirect3D() { return m_oDirect3D; }
	bool IsKernelPaused() const { return m_oKernel.IsPaused(); }
	TKernelInterface* GetKernel() { return m_oKernel.Get(); }

	template <class T> T& At(std::size_t offset)
	{
		return *reinterpret_cast<T*>(reinterpret_cast<unsigned char*>(m_aMemory) + offset);
	}

	template <class Result, class Function, class... Arguments>
	Result CallPrivate(Function ours, const char* theirs, Arguments... arguments)
	{
		if (!IsOriginal())
			return (Get()->*ours)(arguments...);
		return OriginalModule::TRenderD3DInterface().Get<Method<Result, Arguments...>>(theirs)(Get(), arguments...);
	}

	void BuildAdapterDatabase()
	{
		CallPrivate<void>(PrivateFunctions::s_fnBuildAdapterDatabase,
		                  "?BuildAdapterDatabase@TRenderD3DInterface@Toshi@@AAEXXZ");
	}

	// What Create does, except for Direct3D and the window, and with only one system resource.
	void Create()
	{
		if (IsOriginal())
		{
			OriginalRender<Method<bool, TKernelInterface*>>(
			    "?Create@TRenderInterface@Toshi@@UAE_NPAVTKernelInterface@2@@Z")(Get(), GetKernel());
			using Find = const TClass*(__stdcall*)(const char*, const TClass*);
			const TClass* factory = OriginalModule::Kernel().Get<Find>("?Find@TClass@Toshi@@SGPBV12@PBDPBV12@@Z")(
			    "TTextureFactoryHAL", nullptr);
			REQUIRE(factory != nullptr);
			At<TResource*>(TEXTURE_FACTORY) = CreateResource(factory, "factory");
		}
		else
		{
			Get()->TRenderInterface::Create(GetKernel());
			At<TResource*>(TEXTURE_FACTORY) = CreateResource(&TTextureFactoryHAL::m_sClass, "factory");
		}
		BuildAdapterDatabase();
	}

	TResource* CreateResource(const TClass* type, const char* name)
	{
		if (!IsOriginal())
			return Get()->CreateResource(type, name, nullptr);
		return OriginalRender<Method<TResource*, const TClass*, const char*, TResource*>>(
		    "?CreateResource@TRenderInterface@Toshi@@QAEPAVTResource@2@PBVTClass@2@PBDPAV32@@Z")(Get(), type, name,
		                                                                                         nullptr);
	}

	void DestroyDisplay()
	{
		Get()->DestroyDisplay();
		// The original frees it but keeps the pointer.
		At<void*>(DEBUG_TEXT) = nullptr;
	}

	// The original's destructor would use the texture factory after it is gone (#20), so it doesn't get to it.
	void Forget() { At<bool>(CREATED) = false; }

	static constexpr std::size_t CREATED = 0x9;
	static constexpr std::size_t TEXTURE_FACTORY = 0x68;
	static constexpr std::size_t DEBUG_TEXT = 0xEC;
	static constexpr std::size_t INVALID_TEXTURE = 0xF0;
	static constexpr std::size_t D3D = 0x174;
	static constexpr std::size_t DEVICE = 0x178;
	static constexpr std::size_t PRESENT_PARAMETERS = 0x17C;
	static constexpr std::size_t WINDOW = 0x1F4;
	static constexpr std::size_t COLOUR_RAMP = 0x21C;

private:
	// Only what the renderer asks for: whether it is paused.
	class Kernel
	{
	public:
		TKernelInterface* Get() { return reinterpret_cast<TKernelInterface*>(m_aFields); }
		bool IsPaused() const { return (m_aFields[0x54 / 4] & 0xFF) != 0; }

	private:
		unsigned int m_aFields[0x40] = {};
	};

	unsigned int m_aMemory[sizeof(TRenderD3DInterface) / 4] = {};
	DisplayDirect3D m_oDirect3D;
	Kernel m_oKernel;
};

std::vector<std::string> TakeLog()
{
	return std::exchange(s_aLog, {});
}

void CheckSameLog(const std::vector<std::string>& original, const std::vector<std::string>& ours)
{
	for (std::size_t i = 0; i < std::min(original.size(), ours.size()); ++i)
	{
		CAPTURE(i);
		REQUIRE(ours[i] == original[i]);
	}
	const std::size_t common = std::min(original.size(), ours.size());
	for (std::size_t i = common; i < ours.size(); ++i)
		FAIL_CHECK("only ours: " << ours[i]);
	for (std::size_t i = common; i < original.size(); ++i)
		FAIL_CHECK("only the original's: " << original[i]);
}

// Runs the same on the original and on ours and compares what they do.
template <class Run> void CompareSides(Run run)
{
	std::vector<std::string> logs[2];
	for (const bool original : {true, false})
	{
		TakeLog();
		{
			DisplaySide side(original);
			run(side);
			s_aLog.push_back("end");
		}
		logs[original] = TakeLog();
	}
	logs[0].resize(std::find(logs[0].begin(), logs[0].end(), "end") - logs[0].begin());
	logs[1].resize(std::find(logs[1].begin(), logs[1].end(), "end") - logs[1].begin());
	REQUIRE(!logs[1].empty());
	CheckSameLog(logs[1], logs[0]);
}

void LogAdapters(DisplaySide& side)
{
	Log("adapters", side.CallPrivate<int>(PrivateFunctions::s_fnGetNumAdapters,
	                                      "?GetNumAdapters@TRenderD3DInterface@Toshi@@AAEHXZ"));
	TNodeList<TRenderAdapter>* adapters = side->GetAdapterList();
	for (TRenderAdapter* adapter = adapters->Begin(); adapter != adapters->End(); adapter = adapter->Next())
	{
		Log("adapter", adapter->GetIndex(), std::string(adapter->GetDriver().GetString(0)),
		    std::string(adapter->GetDescription().GetString(0)), adapter->GetProductID(), adapter->GetVersion(),
		    adapter->GetSubVersion(), adapter->GetBuild(), adapter->GetNumSupportedDevices(),
		    BytesText(adapter->GetIdentifier(), sizeof(TRenderAdapter::Identifier)));
		const auto* d3dAdapter = static_cast<TD3DAdapter*>(adapter);
		Log("ids", d3dAdapter->m_uiVendor, d3dAdapter->m_uiDevice, d3dAdapter->m_uiSubSystem, d3dAdapter->m_uiRevision,
		    d3dAdapter->m_oDesktopMode.GetWidth(), int{d3dAdapter->m_oDesktopMode.m_eFormat});
		TNodeList<TRenderAdapter::Mode>* modes = adapter->GetModeList();
		for (TRenderAdapter::Mode* mode = modes->Begin(); mode != modes->End(); mode = mode->Next())
		{
			CHECK(mode->GetAdapter() == adapter);
			Log("mode", mode->GetIndex(), mode->GetWidth(), mode->GetHeight(), mode->GetRefreshRate(), mode->Is16Bit(),
			    mode->Is32Bit());
			CHECK(mode->GetDevice(-1) == nullptr);
			CHECK(mode->GetDevice(2) == nullptr);
			for (int i = 0; i < 2; ++i)
			{
				auto* device = static_cast<TD3DAdapter::Mode::Device*>(mode->GetDevice(i));
				CHECK(device->GetMode() == mode);
				std::string formats;
				for (int j = 0; j < TRenderAdapter::Mode::Device::NUM_DEPTHSTENCILFORMATS; ++j)
					formats += device->IsDepthStencilFormatSupported(
					               static_cast<TRenderAdapter::Mode::Device::DEPTHSTENCILFORMAT>(j))
					               ? '1'
					               : '0';
				Log("device", device->GetIndex(), std::string(device->GetTypeString()), device->IsSoftware(),
				    device->CanRenderWindowed(), device->SupportsHardwareTransfomations(), device->SupportsPureDevice(),
				    device->m_bCurvedSurfaces, device->m_uiBehaviourFlags, formats,
				    BytesText(&device->m_oCaps, sizeof(device->m_oCaps)));
			}
		}
	}
}

constexpr TRenderInterface::DisplayParams WINDOWED = {640, 480, 32, 0, true};
constexpr TRenderInterface::DisplayParams FULL_SCREEN = {1024, 768, 32, 3, false};
constexpr TRenderInterface::DisplayParams FULL_SCREEN_16 = {640, 480, 16, 0, false};

void LogWindow(DisplaySide& side)
{
	const HWND window = side.At<HWND>(DisplaySide::WINDOW);
	RECT rect = {};
	GetWindowRect(window, &rect);
	Log("window", int{rect.left}, int{rect.top}, int{rect.right}, int{rect.bottom}, IsWindowEnabled(window),
	    side->GetMSWindow()->IsWindowed(), side.IsKernelPaused());
}

} // namespace

TEST_SUITE_BEGIN("TRenderD3DInterface");

TEST_CASE("a new renderer has the original's settings" *
          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	CompareSides(
	    [](DisplaySide& side)
	    {
		    Log("settings", BytesText(&side.At<char>(0x1D0), 0x20), side.At<void*>(0x1F8), side.At<bool>(0x1FC),
		        side.At<bool>(0x1FD), side.At<bool>(0x204), BytesText(&side.At<char>(0x208), 0x10));
		    Log("flags", side.At<bool>(0x218), side.At<bool>(0x219), side.At<bool>(0x21A), side.At<bool>(0x21B),
		        side->IsDeviceLost());
		    LogBits("ratio ", side->GetPixelAspectRatio());
		    CHECK(side->SetPixelAspectRatio(1.5f));
		    LogBits("ratio ", side->GetPixelAspectRatio());
		    const TClass& type = side->GetClass();
		    Log("class", std::string(type.GetName()), type.GetVersionMajor(), type.GetVersionMinor());
		    const TClass& window = side->GetMSWindow()->GetClass();
		    Log("class", std::string(window.GetName()), window.GetVersionMajor(), window.GetVersionMinor());
	    });
}

TEST_CASE("the graphics cards are found as in the original" *
          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	CompareSides(
	    [](DisplaySide& side)
	    {
		    side.BuildAdapterDatabase();
		    LogAdapters(side);
		    side.CallPrivate<void>(PrivateFunctions::s_fnDestroyAdapterDatabase,
		                           "?DestroyAdapterDatabase@TRenderD3DInterface@Toshi@@AAEXXZ");
		    LogAdapters(side);
	    });
}

TEST_CASE("displays are made, lost and changed as in the original" *
          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	CompareSides(
	    [](DisplaySide& side)
	    {
		    DisplayFakeDevice& device = side.GetFakeDevice();
		    side.Create();
		    CHECK_FALSE(side->AdjustDisplay(&WINDOWED));
		    for (const auto* params : {&WINDOWED, &FULL_SCREEN, &FULL_SCREEN_16})
		    {
			    CAPTURE(params->uiWidth);
			    REQUIRE((side->IsDisplayCreated() ? side->AdjustDisplay(params) : side->CreateDisplay(params)));
			    LogWindow(side);
			    Log("parameters", BytesText(&side.At<char>(DisplaySide::PRESENT_PARAMETERS), 0x54),
			        BytesText(side->GetCurrentDisplayParams(), 0x11));
			    Log("textures", side->GetMaxTextureWidth(), side->GetMaxTextureHeight(), side->Supports32BitTextures());
			    for (int i = 0; i < 7; ++i)
				    Log("format", side->IsTextureFormatSupported(static_cast<TTEXTURERESOURCEFORMAT>(i)));
			    TTextureResource* invalid = side->GetInvalidTexture();
			    Log("invalid texture", invalid->GetWidth(), invalid->GetHeight(), std::string(invalid->GetName()));

			    CHECK(side->BeginScene());
			    CHECK(side->IsInScene());
			    CHECK(side->EndScene());
			    CHECK_FALSE(side->IsInScene());
			    CHECK(side->EndScene()); // nothing to end
			    device.m_eBeginScene = E_FAIL;
			    CHECK_FALSE(side->BeginScene());
			    device.m_eBeginScene = S_OK;

			    // Another program takes the screen; it takes a while until the game gets it back.
			    device.m_ePresent = DEVICE_LOST;
			    device.m_eCooperativeLevel = DEVICE_LOST;
			    side->BeginScene();
			    CHECK(side->EndScene());
			    Log("lost", side->IsDeviceLost(), side.IsKernelPaused());
			    side->LostDevice(); // already
			    device.m_eCooperativeLevel = DEVICE_NOT_RESET;
			    device.m_eReset = E_FAIL;
			    side->BeginScene();
			    CHECK(side->EndScene());
			    Log("lost", side->IsDeviceLost(), side.IsKernelPaused());
			    device.m_eReset = S_OK;
			    side->BeginScene();
			    CHECK(side->EndScene());
			    Log("lost", side->IsDeviceLost(), side.IsKernelPaused());
			    device.m_ePresent = S_OK;
		    }
		    CHECK(side->Update(0.0f));
		    side->Exit();
		    CHECK_FALSE(side->Update(0.0f));
		    side.DestroyDisplay();
		    CHECK(side->GetD3DDevice() == nullptr);
		    side.Forget();
	    });
}

TEST_CASE("a device that only has to be reset comes back" *
          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	for (const bool original : {true, false})
	{
		CAPTURE(original);
		DisplaySide side(original);
		DisplayFakeDevice& device = side.GetFakeDevice();
		side.Create();
		REQUIRE(side->CreateDisplay(&WINDOWED));
		device.m_ePresent = DEVICE_LOST;
		device.m_eCooperativeLevel = DEVICE_NOT_RESET;
		side->BeginScene();
		s_aLog.clear();
		CHECK(side->EndScene());
		const auto numResets = std::count_if(s_aLog.begin(), s_aLog.end(),
		                                     [](const std::string& line) { return line.starts_with("Reset "); });
		CHECK(numResets == (original ? 0 : 1)); // the original stays black forever
		CHECK_FALSE(side->IsDeviceLost());
		CHECK_FALSE(side.IsKernelPaused());
		device.m_ePresent = S_OK;
		side.DestroyDisplay();
		side.Forget();
	}
}

TEST_CASE("the colour ramp is the original's" * doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	CompareSides(
	    [](DisplaySide& side)
	    {
		    const GamePrecisionScope precision;
		    side.At<IDirect3DDevice8*>(DisplaySide::DEVICE) = &side.GetFakeDevice();
		    side->UpdateColourSettings();
		    constexpr float values[] = {-1.0f, 0.0f, 0.1f, 0.25f, 0.5f, 0.583f, 0.75f, 0.99f, 1.0f, 2.0f};
		    for (const float contrast : values)
			    for (const float brightness : {0.0f, 0.3f, 0.5f, 0.8f, 1.0f})
				    for (const float gamma : values)
				    {
					    side->SetContrast(contrast);
					    side->SetBrightness(brightness);
					    side->SetGamma(gamma);
					    side->SetSaturate(gamma);
					    LogBits("contrast ", side->GetContrast());
					    LogBits("brightness ", side->GetBrightness());
					    LogBits("gamma ", side->GetGamma());
					    LogBits("saturate ", side->GetSaturate());
					    side->UpdateColourSettings();
				    }
		    for (const float setting : values)
			    for (int i = 0; i <= 64; ++i)
			    {
				    const float value = static_cast<float>(i) / 64.0f;
				    LogBits("gamma ", side.CallPrivate<float>(PrivateFunctions::s_fnTransformGamma,
				                                              "?TransformGamma@TRenderD3DInterface@Toshi@@AAEMMM@Z",
				                                              setting, value));
				    LogBits("contrast ", side.CallPrivate<float>(
				                             PrivateFunctions::s_fnTransformContrast,
				                             "?TransformContrast@TRenderD3DInterface@Toshi@@AAEMMM@Z", setting, value));
				    LogBits("brightness ",
				            side.CallPrivate<float>(PrivateFunctions::s_fnTransformBrightness,
				                                    "?TransformBrightness@TRenderD3DInterface@Toshi@@AAEMMM@Z", setting,
				                                    value));
				    LogBits("normalized ",
				            side.CallPrivate<float>(PrivateFunctions::s_fnNormalizeValue,
				                                    "?NormalizeValue@TRenderD3DInterface@Toshi@@ABEMM@Z", value));
				    LogBits("denormalized ",
				            side.CallPrivate<float>(PrivateFunctions::s_fnDeNormalizeValue,
				                                    "?DeNormalizeValue@TRenderD3DInterface@Toshi@@ABEMM@Z", value));
			    }

		    // Only graphics cards that can do it get it, unless it is forced.
		    for (const DWORD caps : {DWORD{0}, D3D8CAPS2_FULLSCREENGAMMA})
		    {
			    side.GetFakeDevice().m_uiCaps2 = caps;
			    Log("capable", side->IsCapableColourCorrection());
			    for (const bool enable : {true, false})
			    {
				    side->EnableColourCorrection(enable);
				    Log("enabled", side->IsColourCorrection());
				    side->ForceEnableColourCorrection(enable);
				    Log("forced", side->IsColourCorrection());
				    side->UpdateColourSettings();
			    }
		    }
		    side.At<IDirect3DDevice8*>(DisplaySide::DEVICE) = nullptr;
	    });
}

TEST_CASE("viewports are cleared as in the original" * doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	CompareSides(
	    [](DisplaySide& side)
	    {
		    side.At<IDirect3DDevice8*>(DisplaySide::DEVICE) = &side.GetFakeDevice();
		    auto& viewport = *static_cast<TViewport*>(side.CreateResource(&TViewport::m_sClass, "viewport"));
		    CHECK(viewport.Create(true));
		    viewport.SetX(10.6f);
		    viewport.SetY(20.0f);
		    viewport.SetWidth(300.9f);
		    viewport.SetHeight(200.0f);
		    viewport.SetBackgroundColour(1, 2, 3, 4);
		    for (const bool colour : {true, false})
			    for (const bool depth : {true, false})
			    {
				    viewport.AllowBackgroundClear(colour);
				    viewport.AllowDepthClear(depth);
				    TViewport::BeginRenderEvent begin;
				    TViewport::EndRenderEvent end;
				    viewport.GetBeginRenderEmitter().Throw(&begin);
				    viewport.GetEndRenderEmitter().Throw(&end);
			    }
		    viewport.DestroyResource();
		    side->FlushDyingResources();
		    side.At<IDirect3DDevice8*>(DisplaySide::DEVICE) = nullptr;
	    });
}

TEST_CASE("pictures of the screen are the original's" *
          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	CompareSides(
	    [](DisplaySide& side)
	    {
		    side.Create();
		    REQUIRE(side->CreateDisplay(&WINDOWED));
		    for (const auto* params : {&WINDOWED, &FULL_SCREEN})
		    {
			    REQUIRE(side->AdjustDisplay(params));
			    SetWindowPos(side.At<HWND>(DisplaySide::WINDOW), nullptr, 50, 60, 0, 0, SWP_NOSIZE);
			    TRenderCapture* capture = side->CreateCapture();
			    REQUIRE(capture != nullptr);
			    CHECK_FALSE(capture->Poll());
			    for (const int size : {16, 100, 177})
			    {
				    CHECK(capture->Create(TRenderCapture::FORMAT{}, size, size * 3 / 4));
				    CHECK(capture->Request());
				    CHECK(capture->Wait());
				    CHECK(capture->Poll());
				    Log("picture",
				        BytesText(capture->ObtainBuffer(), static_cast<std::size_t>(size * (size * 3 / 4) * 4)));
			    }
			    capture->ReleaseBuffer();
			    CHECK(capture->ObtainBuffer() == nullptr);
			    CHECK(capture->Request());
			    side->DestroyCapture(capture);
		    }
		    side.DestroyDisplay();
		    side.Forget();
	    });
}

TEST_CASE("the window answers messages as the original's" *
          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	CompareSides(
	    [](DisplaySide& side)
	    {
		    side.Create();
		    REQUIRE(side->CreateDisplay(&WINDOWED));
		    TMSWindow* window = side->GetMSWindow();
		    const HWND displayWindow = side.At<HWND>(DisplaySide::WINDOW);
		    side.At<HWND>(DisplaySide::WINDOW) = nullptr;
		    // Windows tells it when other programs' windows are activated, which is only interesting below.
		    side.At<IDirect3DDevice8*>(DisplaySide::DEVICE) = nullptr;
		    REQUIRE(side.Call(&TMSWindow::Create, "?Create@TMSWindow@Toshi@@QAE_NPAVTRenderD3DInterface@2@PBD@Z",
		                      window, side.Get(), "Title"));
		    const HWND handle = window->GetHWND();
		    REQUIRE(handle != nullptr);
		    char text[100];
		    GetWindowTextA(handle, text, sizeof(text));
		    std::string description = text;
		    GetClassNameA(handle, text, sizeof(text));
		    Log("window", description + " " + text, GetWindowLongPtrA(handle, GWL_STYLE), IsWindowVisible(handle),
		        IsWindowEnabled(handle));
		    side.At<IDirect3DDevice8*>(DisplaySide::DEVICE) = &side.GetFakeDevice();
		    TakeLog();

		    for (const bool windowed : {true, false})
		    {
			    side.At<bool>(0x1FD) = windowed;
			    for (const UINT message : {WM_PAINT, WM_COMMAND, WM_SETCURSOR, WM_DESTROY, WM_GETTEXTLENGTH, WM_CLOSE})
				    Log("message", message, SendMessageA(handle, message, 0, 0), side.At<bool>(0x204));
			    for (const WPARAM active : {0, 1})
				    Log("active", SendMessageA(handle, WM_ACTIVATEAPP, active, 0), side->IsDeviceLost(),
				        side.IsKernelPaused());
		    }
		    // In a window they would do something.
		    for (const WPARAM command : {SC_SIZE, SC_MOVE, SC_MAXIMIZE, SC_KEYMENU, SC_MONITORPOWER})
			    Log("command", SendMessageA(handle, WM_SYSCOMMAND, command, 0));

		    side.At<IDirect3DDevice8*>(DisplaySide::DEVICE) = nullptr;
		    side.Call(&TMSWindow::Destroy, "?Destroy@TMSWindow@Toshi@@QAEXXZ", window);
		    Log("destroyed", IsWindow(handle), window->GetHWND());
		    side.At<HWND>(DisplaySide::WINDOW) = displayWindow;
		    side.At<IDirect3DDevice8*>(DisplaySide::DEVICE) = &side.GetFakeDevice();
		    side.DestroyDisplay();
		    side.Forget();
	    });
}

TEST_CASE("errors have the original's names" * doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	using GetString = const char*(__stdcall*)(long);
	const auto original =
	    OriginalModule::TRenderD3DInterface().Get<GetString>("?D3DGetErrorString@TRenderD3DInterface@Toshi@@SGPBDJ@Z");
	for (const unsigned int code : {380,  2072, 2073, 2074, 2075, 2076, 2077, 2078, 2079, 2081, 2082,
	                                2086, 2087, 2150, 2151, 2152, 2153, 2154, 2155, 2156, 2157})
	{
		const long result = static_cast<long>(0x88760000 | code);
		CHECK(std::string(TRenderD3DInterface::D3DGetErrorString(result)) == original(result));
	}
	for (const long result : {S_OK, E_FAIL, E_OUTOFMEMORY, E_INVALIDARG, E_NOTIMPL, 0x12345678L})
		CHECK(std::string(TRenderD3DInterface::D3DGetErrorString(result)) == original(result));
	CHECK(std::string(TRenderD3DInterface::D3DGetErrorDescriptionString(DEVICE_LOST)) == "The device is lost");
}

TEST_SUITE_END();

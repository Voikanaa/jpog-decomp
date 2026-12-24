#include "toshi/renderd3d/TRenderD3DInterface.h"

#include "toshi/input/TInputInterface.h"
#include "toshi/inputdx/TInputDXInterface.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TDebugText.h"
#include "toshi/render/TViewport.h"
#include "toshi/renderd3d/DebugText.h"
#include "toshi/renderd3d/TModelD3D.h"
#include "toshi/renderd3d/TRenderCaptureD3D.h"
#include "toshi/renderd3d/TRenderContextD3D.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace Toshi
{

JPOG_DEFINE_CLASS(TRenderD3DInterface, TRenderInterface)

const float TRenderD3DInterface::scm_fContrastPeak = 5.0f;
const float TRenderD3DInterface::scm_fGammaMin = 0.5f;
const float TRenderD3DInterface::scm_fGammaMax = 6.0f;

namespace
{

using Device = TD3DAdapter::Mode::Device;

constexpr D3DFORMAT DEPTH_STENCIL_FORMATS[] = {D3DFMT_D16, D3DFMT_D15S1, D3DFMT_D24X8, D3DFMT_D24S8, D3DFMT_D32};
static_assert(std::size(DEPTH_STENCIL_FORMATS) == Device::NUM_DEPTHSTENCILFORMATS);

// The Windows SDK has no import library for d3d8.dll anymore.
IDirect3D8* CreateDirect3D()
{
	using Create = IDirect3D8*(WINAPI*)(UINT sdkVersion);
	HMODULE module = LoadLibraryA("d3d8.dll");
	if (module == nullptr)
		return nullptr;
	const auto create = reinterpret_cast<Create>(GetProcAddress(module, "Direct3DCreate8"));
	return create != nullptr ? create(120) : nullptr;
}

// Clears a viewport before it is drawn.
class DefaultHandler : public TViewport::THandler
{
public:
	DefaultHandler(TViewport& viewport, TRenderD3DInterface& renderer) : THandler(viewport), m_oRenderer(renderer)
	{
		m_oBeginRender.Connect(&viewport.GetBeginRenderEmitter(), this, &OnBeginRender, 0);
	}

private:
	static bool TSTDCALL OnBeginRender(DefaultHandler* handler, TViewport* viewport, TViewport::BeginRenderEvent*)
	{
		const D3DVIEWPORT9 area = {static_cast<DWORD>(viewport->GetX()),
		                           static_cast<DWORD>(viewport->GetY()),
		                           static_cast<DWORD>(viewport->GetWidth()),
		                           static_cast<DWORD>(viewport->GetHeight()),
		                           0.0f,
		                           1.0f};
		unsigned char red;
		unsigned char green;
		unsigned char blue;
		unsigned char alpha;
		viewport->GetBackgroundColour(red, green, blue, alpha);
		handler->m_oRenderer.GetD3DDevice()->SetViewport(&area);
		unsigned int flags = 0;
		if (viewport->IsBackgroundClearAllowed())
			flags |= TRenderD3DInterface::CLEAR_COLOUR;
		if (viewport->IsDepthClearAllowed())
			flags |= TRenderD3DInterface::CLEAR_DEPTH;
		if (flags != 0)
			handler->m_oRenderer.Clear(area.X, area.Y, area.Width, area.Height, flags, red, green, blue, 1.0f, 0);
		return true;
	}

	TRenderD3DInterface& m_oRenderer;
	TListener<DefaultHandler, TViewport, TViewport::BeginRenderEvent> m_oBeginRender;
};

// Calls `function` for the resource, those after it and all below them.
template <class Function> void ForEachResource(TResource* first, Function function)
{
	for (TResource* resource = first; resource != nullptr;)
	{
		TResource* next = resource->Next();
		if (next == first || next == resource)
			next = nullptr;
		function(resource);
		ForEachResource(resource->Child(), function);
		resource = next;
	}
}

// Keys that were down when the player switched to another program would stay down.
void ResetInput()
{
	if (TInputInterface* input = TInputDXInterface::GetInterface())
	{
		input->UnacquireAll();
		input->FlushAll();
		input->StopAllRepeats();
	}
}

void PumpMessages(HWND window, HACCEL acceleratorTable)
{
	MSG message;
	while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE))
	{
		if (TranslateAcceleratorA(window, acceleratorTable, &message) != 0)
			continue;
		TranslateMessage(&message);
		DispatchMessageA(&message);
	}
}

void ShowError(const char* titleKey, const char* textKey, const char* defaultText)
{
	char title[1024];
	char text[1024];
	GetPrivateProfileStringA("Setup", titleKey, "Initialization failure", title, sizeof(title), ".\\Setup.ini");
	GetPrivateProfileStringA("Setup", textKey, defaultText, text, sizeof(text), ".\\Setup.ini");
	MessageBoxA(nullptr, text, title, MB_OK);
}

struct ErrorName
{
	HRESULT iResult;
	const char* szName;
	const char* szDescription;
};

constexpr HRESULT MakeD3DError(unsigned int code)
{
	return static_cast<HRESULT>(0x88760000u | code);
}
constexpr HRESULT DEVICE_LOST = MakeD3DError(2152);
constexpr HRESULT DEVICE_NOT_RESET = MakeD3DError(2153);

constexpr ErrorName ERROR_NAMES[] = {
    {S_OK, "S_OK", "No error"},
    {E_OUTOFMEMORY, "E_OUTOFMEMORY", "Not enough memory"},
    {E_INVALIDARG, "E_INVALIDARG", "An argument is wrong"},
    {E_NOTIMPL, "E_NOTIMPL", "Not supported"},
    {E_FAIL, "E_FAIL", "Unknown reason"},
    {MakeD3DError(380), "D3DERR_OUTOFVIDEOMEMORY", "Not enough video memory"},
    {MakeD3DError(2072), "D3DERR_WRONGTEXTUREFORMAT", "The texture has the wrong format"},
    {MakeD3DError(2073), "D3DERR_UNSUPPORTEDCOLOROPERATION", "The colour operation isn't supported"},
    {MakeD3DError(2074), "D3DERR_UNSUPPORTEDCOLORARG", "The colour argument isn't supported"},
    {MakeD3DError(2075), "D3DERR_UNSUPPORTEDALPHAOPERATION", "The alpha operation isn't supported"},
    {MakeD3DError(2076), "D3DERR_UNSUPPORTEDALPHAARG", "The alpha argument isn't supported"},
    {MakeD3DError(2077), "D3DERR_TOOMANYOPERATIONS", "Too many texture operations"},
    {MakeD3DError(2078), "D3DERR_CONFLICTINGTEXTUREFILTER", "The texture filters don't go together"},
    {MakeD3DError(2079), "D3DERR_UNSUPPORTEDFACTORVALUE", "The texture factor isn't supported"},
    {MakeD3DError(2081), "D3DERR_CONFLICTINGRENDERSTATE", "The render states don't go together"},
    {MakeD3DError(2082), "D3DERR_UNSUPPORTEDTEXTUREFILTER", "The texture filter isn't supported"},
    {MakeD3DError(2086), "D3DERR_CONFLICTINGTEXTUREPALETTE", "The texture palettes don't go together"},
    {MakeD3DError(2087), "D3DERR_DRIVERINTERNALERROR", "Error in the driver"},
    {MakeD3DError(2150), "D3DERR_NOTFOUND", "Not found"},
    {MakeD3DError(2151), "D3DERR_MOREDATA", "There is more data than fits"},
    {DEVICE_LOST, "D3DERR_DEVICELOST", "The device is lost"},
    {DEVICE_NOT_RESET, "D3DERR_DEVICENOTRESET", "The device has to be reset"},
    {MakeD3DError(2154), "D3DERR_NOTAVAILABLE", "Not available"},
    {MakeD3DError(2155), "D3DERR_INVALIDDEVICE", "The device is invalid"},
    {MakeD3DError(2156), "D3DERR_INVALIDCALL", "The call is invalid"},
    {MakeD3DError(2157), "D3DERR_DRIVERINVALIDCALL", "The driver can't do this call"},
};
constexpr ErrorName UNKNOWN_ERROR = {0, "Unknown", "Unknown error"};

const ErrorName& FindError(HRESULT result)
{
	const auto* found = std::find_if(std::begin(ERROR_NAMES), std::end(ERROR_NAMES),
	                                 [result](const ErrorName& error) { return error.iResult == result; });
	return found != std::end(ERROR_NAMES) ? *found : UNKNOWN_ERROR;
}

} // namespace

TRenderD3DInterface::TRenderD3DInterface()
    : m_pD3D(nullptr), m_pDevice(nullptr), m_oPresentParameters(), m_oBackBufferDesc(), m_fPixelAspectRatio(1.0f),
      m_pAcceleratorTable(nullptr), m_pCurrentDevice(nullptr), m_oDisplayParams{640, 480, 32, 0, true}, m_bExit(false),
      m_fContrast(0.583012f), m_fBrightness(0.5f), m_fGamma(0.420849f), m_fSaturate(0.5f), m_bColourRampOutdated(true),
      m_bColourCorrectionChecked(false), m_bCapableColourCorrection(false), m_bColourCorrection(true), m_oColourRamp(),
      m_bDeviceLost(false)
{
}

TRenderD3DInterface::~TRenderD3DInterface()
{
	TRenderD3DInterface::Destroy();
}

bool TRenderD3DInterface::Create(TKernelInterface* kernel)
{
	if (!TRenderInterface::Create(kernel))
		return false;
	m_pD3D = CreateDirect3D();
	if (m_pD3D == nullptr)
	{
		FailedD3DMessageBox();
		return false;
	}
	BuildAdapterDatabase();
	CreateAcceleratorTableA();
	if (!m_oWindow.Create(this, m_sClass.GetName()))
		return false;
	LoadShaders();
	CreateSystemResources();
	TCString("Created TRenderD3DInterface\n").Print();
	return true;
}

bool TRenderD3DInterface::Destroy()
{
	if (!IsCreated())
		return true;
	TCString("Destroying TRenderD3DInterface\n").Print();
	FlushDyingResources();
	DestroyShaders();
	FlushDyingResources();
	// The original lets DestroyDisplay do this, but then the texture is already gone with the system resources (#20).
	if (m_pInvalidTexture != nullptr)
	{
		m_pInvalidTexture->DestroyResource();
		m_pInvalidTexture = nullptr;
	}
	DestroySystemResources();
	UnloadShaders();
	DestroyDisplay();
	m_oWindow.Destroy();
	DestroyAcceleratorTable();
	m_pCurrentDevice = nullptr;
	DestroyAdapterDatabase();
	if (m_pD3D != nullptr)
		m_pD3D->Release();
	m_pD3D = nullptr;
	TCString("Destroyed TRenderD3DInterface\n").Print();
	return TRenderInterface::Destroy();
}

// --- The display ---

bool TRenderD3DInterface::CreateDisplay(const DisplayParams* params)
{
	if (!TRenderInterface::CreateDisplay(params))
	{
		FailedDisplayMessageBox();
		return false;
	}
	m_pCurrentDevice = static_cast<Device*>(const_cast<TRenderAdapter::Mode::Device*>(FindDevice(params)));
	m_oDisplayParams = *params;
	if (m_pCurrentDevice == nullptr)
	{
		FailedDisplayMessageBox();
		return false;
	}
	const auto* mode = static_cast<TD3DAdapter::Mode*>(m_pCurrentDevice->GetMode());
	const auto* adapter = static_cast<TD3DAdapter*>(mode->GetAdapter());

	int x = 0;
	int y = 0;
	D3DFORMAT format;
	if (m_oDisplayParams.bWindowed)
	{
		RECT desktop = {};
		GetClientRect(GetDesktopWindow(), &desktop);
		if (desktop.right > 2000) // two monitors
			desktop.right /= 2;
		x = static_cast<int>((static_cast<unsigned int>(desktop.right) - mode->GetWidth()) / 2);
		y = static_cast<int>((static_cast<unsigned int>(desktop.bottom) - mode->GetHeight()) / 2);
		format = adapter->m_oDesktopMode.m_eFormat;
	}
	else if (m_oDisplayParams.uiColourDepth == 32)
		format = D3DFMT_X8R8G8B8;
	else if (m_oDisplayParams.uiColourDepth == 16)
		format = (mode->m_eFormat & D3DFMT_R5G6B5) == 0 ? D3DFMT_X4R4G4B4 : D3DFMT_R5G6B5;
	else
		format = D3DFMT_UNKNOWN;

	m_oPresentParameters = {};
	m_oPresentParameters.BackBufferWidth = m_oDisplayParams.uiWidth;
	m_oPresentParameters.BackBufferHeight = m_oDisplayParams.uiHeight;
	m_oPresentParameters.BackBufferFormat = format;
	m_oPresentParameters.BackBufferCount = 1;
	m_oPresentParameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
	m_oPresentParameters.hDeviceWindow = m_oWindow.GetHWND();
	m_oPresentParameters.Windowed = m_oDisplayParams.bWindowed;
	m_oPresentParameters.EnableAutoDepthStencil = TRUE;
	m_oPresentParameters.AutoDepthStencilFormat =
	    GetD3DDepthStencilFormat(static_cast<Device::DEPTHSTENCILFORMAT>(m_oDisplayParams.eDepthStencilFormat));

	const HRESULT result =
	    m_pD3D->CreateDevice(static_cast<UINT>(adapter->m_iIndex), m_pCurrentDevice->GetD3DType(), m_oWindow.GetHWND(),
	                         m_pCurrentDevice->m_uiBehaviourFlags, &m_oPresentParameters, &m_pDevice);
	if (FAILED(result))
	{
		m_pDevice = nullptr;
		FailedD3DMessageBox();
		TD3DAssert(result, "Failed to create D3D Device!");
		return false;
	}
	SetDefaultRenderStates();

	if (m_oDisplayParams.bWindowed)
		m_oWindow.SetWindowed();
	else
		m_oWindow.SetFullscreen();
	m_oWindow.Position(x, y, static_cast<int>(m_oDisplayParams.uiWidth), static_cast<int>(m_oDisplayParams.uiHeight));
	m_oWindow.Enable();

	IDirect3DSurface8* backBuffer = nullptr;
	if (SUCCEEDED(m_pDevice->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)))
	{
		backBuffer->GetDesc(&m_oBackBufferDesc);
		backBuffer->Release();
	}
	m_pDevice->ShowCursor(TRUE);
	m_pDebugText = jpog::CreateDebugText(*this);

	// Black and transparent. The texture reads it again after the device was lost; the original's is gone by then.
	static unsigned short s_aBlack[8 * 8];
	auto* factory = static_cast<TTextureFactory*>(GetSystemResource(SYSRESOURCE_TEXTUREFACTORY));
	m_pInvalidTexture = factory->CreateTextureFromMemory(s_aBlack, 0x100, 0x11, 8, 8);
	EnableColourCorrection(true);
	m_bDisplayCreated = true;
	return true;
}

bool TRenderD3DInterface::DestroyDisplay()
{
	if (m_pInvalidTexture != nullptr)
	{
		m_pInvalidTexture->DestroyResource();
		m_pInvalidTexture = nullptr;
	}
	FlushDyingResources();
	if (m_pDebugText != nullptr)
	{
		m_pDebugText->Destroy();
		m_pDebugText = nullptr;
	}
	if (!IsDisplayCreated())
		return true;
	if (m_pDevice != nullptr)
	{
		m_pDevice->Release();
		m_pDevice = nullptr;
	}
	return TRenderInterface::DestroyDisplay();
}

bool TRenderD3DInterface::AdjustDisplay(const DisplayParams* params)
{
	if (!IsCreated() || !IsDisplayCreated())
		return false;
	LostDevice();
	DestroyDisplay();
	if (!CreateDisplay(params))
		return false;
	ResetDevice();
	return true;
}

bool TRenderD3DInterface::Update(float deltaTime)
{
	if (TRenderInterface::Update(deltaTime))
		PumpMessages(m_oWindow.GetHWND(), m_pAcceleratorTable);
	while (GetKernelInterface()->IsPaused())
	{
		Sleep(1);
		PumpMessages(m_oWindow.GetHWND(), m_pAcceleratorTable);
	}
	return !m_bExit;
}

bool TRenderD3DInterface::BeginScene()
{
	if (!TRenderInterface::BeginScene())
		return true;
	if (FAILED(m_pDevice->BeginScene()))
		return false;
	RECT window = {};
	GetWindowRect(m_oWindow.GetHWND(), &window);
	const D3DVIEWPORT9 viewport = {
	    0,    0,   static_cast<DWORD>(window.right - window.left), static_cast<DWORD>(window.bottom - window.top),
	    0.0f, 1.0f};
	m_pDevice->SetViewport(&viewport);
	UpdateColourSettings();
	m_bInScene = true;
	BeginSceneEvent event;
	m_oBeginSceneEmitter.Throw(&event);
	return true;
}

bool TRenderD3DInterface::EndScene()
{
	if (IsInScene())
	{
		EndSceneEvent event;
		m_oEndSceneEmitter.Throw(&event);
		if (FAILED(m_pDevice->EndScene()))
			return false;
		if (m_pDevice->Present(nullptr, nullptr, nullptr, nullptr) == DEVICE_LOST)
		{
			const HRESULT state = m_pDevice->TestCooperativeLevel();
			if (state == DEVICE_LOST)
				LostDevice();
			else if (state == DEVICE_NOT_RESET)
			{
				// Windows may skip "lost". The original then never resets the device and stays black.
				if (!m_bDeviceLost)
					LostDevice();
				ResetDevice();
			}
		}
		m_bInScene = false;
	}
	TRenderInterface::EndScene();
	return true;
}

void TRenderD3DInterface::LostDevice()
{
	GetKernelInterface()->Pause(true);
	ResetInput();
	if (m_bDeviceLost)
		return;
	m_bDeviceLost = true;
	ForEachResource(GetResourceTree()->Attached(), [](TResource* resource) { resource->OnLostDevice(); });
	FlushDyingResources();
}

void TRenderD3DInterface::ResetDevice()
{
	if (m_bDeviceLost)
	{
		const HRESULT result = m_pDevice->Reset(&m_oPresentParameters);
		TD3DAssert(result, "D3D Reset FAILED!!!");
		if (result == S_OK)
		{
			ForEachResource(GetResourceTree()->Attached(), [](TResource* resource) { resource->OnResetDevice(); });
			SetDefaultRenderStates();
			m_bDeviceLost = false;
		}
	}
	ResetInput();
	GetKernelInterface()->Pause(false);
}

bool TRenderD3DInterface::IsDeviceLost()
{
	return m_bDeviceLost;
}

void TRenderD3DInterface::Exit()
{
	m_bExit = true;
}

// --- What there is ---

TMSWindow* TRenderD3DInterface::GetMSWindow()
{
	return &m_oWindow;
}

IDirect3D8* TRenderD3DInterface::GetD3DInterface()
{
	return m_pD3D;
}

IDirect3DDevice8* TRenderD3DInterface::GetD3DDevice()
{
	return m_pDevice;
}

HACCEL TRenderD3DInterface::GetAcceleratorTable() const
{
	return m_pAcceleratorTable;
}

TD3DAdapter::Mode::Device* TRenderD3DInterface::GetCurrentDevice() const
{
	return m_pCurrentDevice;
}

const TRenderInterface::DisplayParams* TRenderD3DInterface::GetCurrentDisplayParams() const
{
	return &m_oDisplayParams;
}

float TRenderD3DInterface::GetPixelAspectRatio()
{
	return m_fPixelAspectRatio;
}

bool TRenderD3DInterface::SetPixelAspectRatio(float ratio)
{
	m_fPixelAspectRatio = ratio;
	return true;
}

unsigned int TRenderD3DInterface::GetMaxTextureWidth()
{
	return GetCurrentDevice()->m_oCaps.MaxTextureWidth;
}

unsigned int TRenderD3DInterface::GetMaxTextureHeight()
{
	return GetCurrentDevice()->m_oCaps.MaxTextureHeight;
}

bool TRenderD3DInterface::IsTextureFormatSupported(TTEXTURERESOURCEFORMAT format)
{
	switch (format)
	{
	case TEXTUREFORMAT_A8R8G8B8:
		return IsTextureFormatSupported(D3DFMT_A8R8G8B8);
	case TEXTUREFORMAT_R8G8B8:
		return IsTextureFormatSupported(D3DFMT_X8R8G8B8);
	case TEXTUREFORMAT_A1R5G5B5:
		return IsTextureFormatSupported(D3DFMT_A1R5G5B5);
	case TEXTUREFORMAT_FILE:
		return true;
	default:
		return false;
	}
}

bool TRenderD3DInterface::IsTextureFormatSupported(D3DFORMAT format)
{
	const Device* device = GetCurrentDevice();
	return SUCCEEDED(m_pD3D->CheckDeviceFormat(static_cast<UINT>(device->GetMode()->GetAdapter()->GetIndex()),
	                                           device->GetD3DType(), m_oPresentParameters.BackBufferFormat, 0,
	                                           D3DRTYPE_TEXTURE, format));
}

bool TRenderD3DInterface::Supports32BitTextures()
{
	return IsTextureFormatSupported(TEXTUREFORMAT_A8R8G8B8) && IsTextureFormatSupported(TEXTUREFORMAT_R8G8B8);
}

D3DFORMAT TRenderD3DInterface::GetD3DDepthStencilFormat(TRenderAdapter::Mode::Device::DEPTHSTENCILFORMAT format)
{
	return DEPTH_STENCIL_FORMATS[format];
}

void TRenderD3DInterface::BuildAdapterDatabase()
{
	const UINT numAdapters = m_pD3D->GetAdapterCount();
	for (UINT i = 0; i < numAdapters; ++i)
	{
		auto* adapter = new TD3DAdapter();
		adapter->m_iIndex = static_cast<int>(i);
		const D3DADAPTER_IDENTIFIER8& identifier = adapter->m_oD3DIdentifier;
		m_pD3D->GetAdapterIdentifier(i, D3D8ENUM_NO_WHQL_LEVEL, &adapter->m_oD3DIdentifier);
		adapter->m_sDriver = identifier.Driver;
		adapter->m_sDescription = identifier.Description;
		std::copy(std::begin(identifier.DriverVersion), std::end(identifier.DriverVersion), adapter->m_aDriverVersion);
		adapter->m_uiVendor = identifier.VendorId;
		adapter->m_uiDevice = identifier.DeviceId;
		adapter->m_uiSubSystem = identifier.SubSysId;
		adapter->m_uiRevision = identifier.Revision;
		std::memcpy(&adapter->m_oIdentifier, &identifier.DeviceIdentifier, sizeof(adapter->m_oIdentifier));

		const auto setMode = [](TD3DAdapter::Mode& mode, const D3DDISPLAYMODE& d3dMode)
		{
			mode.m_uiWidth = d3dMode.Width;
			mode.m_uiHeight = d3dMode.Height;
			mode.m_uiRefreshRate = d3dMode.RefreshRate;
			mode.m_eFormat = d3dMode.Format;
		};
		D3DDISPLAYMODE d3dMode = {};
		m_pD3D->GetAdapterDisplayMode(i, &d3dMode);
		setMode(adapter->m_oDesktopMode, d3dMode);

		const UINT numModes = m_pD3D->GetAdapterModeCount(i);
		for (UINT j = 0; j < numModes; ++j)
		{
			auto* mode = new TD3DAdapter::Mode();
			mode->m_pAdapter = adapter;
			mode->m_iIndex = static_cast<int>(j);
			d3dMode = {};
			m_pD3D->EnumAdapterModes(i, j, &d3dMode);
			setMode(*mode, d3dMode);
			for (int k = 0; k < TD3DAdapter::NUM_DEVICES; ++k)
			{
				Device& device = mode->m_aDevices[k];
				device.m_pMode = mode;
				device.m_iIndex = k;
				const D3DDEVTYPE type = device.GetD3DType();
				m_pD3D->GetDeviceCaps(i, type, &device.m_oCaps);
				if (FAILED(m_pD3D->CheckDeviceType(i, type, mode->m_eFormat, mode->m_eFormat, FALSE)))
					continue;
				device.m_bSoftware = type == D3DDEVTYPE_REF;
				device.m_bWindowed = (device.m_oCaps.Caps2 & D3D8CAPS2_CANRENDERWINDOWED) != 0;
				device.m_bHardwareTransformations = (device.m_oCaps.DevCaps & D3D8DEVCAPS_HWTRANSFORMANDLIGHT) != 0;
				device.m_bPureDevice =
				    device.m_bHardwareTransformations && (device.m_oCaps.DevCaps & D3D8DEVCAPS_PUREDEVICE) != 0;
				device.m_bCurvedSurfaces = (device.m_oCaps.DevCaps & D3D8DEVCAPS_NPATCHES) != 0;
				if (!device.SupportsHardwareTransfomations())
					device.m_uiBehaviourFlags = D3D8CREATE_SOFTWARE_VERTEXPROCESSING;
				else if (device.SupportsPureDevice())
					device.m_uiBehaviourFlags = D3D8CREATE_HARDWARE_VERTEXPROCESSING;
				else
					device.m_uiBehaviourFlags = D3D8CREATE_MIXED_VERTEXPROCESSING;
				for (int l = 0; l < Device::NUM_DEPTHSTENCILFORMATS; ++l)
				{
					const D3DFORMAT format = DEPTH_STENCIL_FORMATS[l];
					device.m_aDepthStencilFormats[l] =
					    SUCCEEDED(m_pD3D->CheckDeviceFormat(i, type, mode->m_eFormat, D3DUSAGE_DEPTHSTENCIL,
					                                        D3DRTYPE_SURFACE, format)) &&
					    SUCCEEDED(m_pD3D->CheckDepthStencilMatch(i, type, mode->m_eFormat, mode->m_eFormat, format));
				}
			}
			adapter->GetModeList()->InsertTail(mode);
		}
		GetAdapterList()->InsertTail(adapter);
	}
}

void TRenderD3DInterface::DestroyAdapterDatabase()
{
	GetAdapterList()->DeleteAll();
}

int TRenderD3DInterface::GetNumAdapters()
{
	return GetAdapterList()->Count();
}

// Escape and Alt+Enter become commands, which the window ignores.
void TRenderD3DInterface::CreateAcceleratorTableA()
{
	DestroyAcceleratorTable();
	ACCEL keys[] = {{FVIRTKEY, VK_ESCAPE, 0}, {FALT, VK_RETURN, 1}};
	m_pAcceleratorTable = ::CreateAcceleratorTableA(keys, static_cast<int>(std::size(keys)));
}

void TRenderD3DInterface::DestroyAcceleratorTable()
{
	if (m_pAcceleratorTable != nullptr)
		::DestroyAcceleratorTable(m_pAcceleratorTable);
	m_pAcceleratorTable = nullptr;
}

bool TRenderD3DInterface::LoadShaders()
{
	TCString(">Loading D3D Shaders...\n").Print();
	const TCString folder =
	    TFileManager::GetFileManager()->FindFileSystem(TCString("local"))->GetPrefix() + "\\Shaders\\D3D\\";
	WIN32_FIND_DATAA found;
	HANDLE search = FindFirstFileA((folder + "*.dll").GetString(0), &found);
	if (search == INVALID_HANDLE_VALUE)
		return true;
	do
		// The original never stops trying to load a DLL that doesn't work.
		GetKernelInterface()->LoadInterface(folder + found.cFileName);
	while (FindNextFileA(search, &found));
	FindClose(search);
	return true;
}

void TRenderD3DInterface::UnloadShaders()
{
}

// --- What it makes ---

TRenderContext* TRenderD3DInterface::CreateRenderContext()
{
	return new TRenderContextD3D(*this);
}

TRenderCapture* TRenderD3DInterface::CreateCapture()
{
	return new TRenderCaptureD3D();
}

void TRenderD3DInterface::DestroyCapture(TRenderCapture* capture)
{
	if (capture == nullptr)
		return;
	capture->Destroy();
	delete capture;
}

void TRenderD3DInterface::ConnectDefaultViewportHandlers(TViewport& viewport)
{
	TRenderInterface::ConnectDefaultViewportHandlers(viewport);
	new DefaultHandler(viewport, *this); // the viewport deletes it
}

TModel* TRenderD3DInterface::CreateModel(const char* name, bool load)
{
	auto* model = new TModelD3D();
	if (model->Create(name, load))
		return model;
	model->Delete();
	return nullptr;
}

// --- Errors ---

void TRenderD3DInterface::FailedD3DMessageBox()
{
	ShowError("IDS_D3DDEVICEERRORTITLE", "IDS_D3DDEVICEERROR",
	          "Failed to initialize Direct3D. Please ensure DirectX8.1b is installed AND DirectX8.1b drivers for your "
	          "video card");
}

void TRenderD3DInterface::FailedDisplayMessageBox()
{
	ShowError("IDS_D3DDISPLAYERRORTITLE", "IDS_D3DDISPLAYERROR",
	          "Failed to create the display. Please run the Jurassic Park setup program and reconfigure");
}

const char* TRenderD3DInterface::D3DGetErrorString(long result)
{
	return FindError(result).szName;
}

const char* TRenderD3DInterface::D3DGetErrorDescriptionString(long result)
{
	return FindError(result).szDescription;
}

void TRenderD3DInterface::TD3DAssert(long result, const char* what)
{
	if (SUCCEEDED(result))
		return;
	TCString message;
	message.Format("> %s: D3D Error [%s] : Description [%s] !\n", what != nullptr ? what : "D3D Error",
	               D3DGetErrorString(result), D3DGetErrorDescriptionString(result));
	message.Print();
	OutputDebugStringA(message.GetString(0));
}

long TRenderD3DInterface::LoadAndAssembleShader(char*, char*, ID3DXBuffer** shader)
{
	*shader = nullptr;
	TD3DAssert(E_NOTIMPL, "Failure to assemble the vertex shader!");
	return E_NOTIMPL;
}

// --- Drawing ---

void TRenderD3DInterface::RenderIndexPrimitive(PRIMITIVETYPE type, unsigned int numVertices, unsigned int numPrimitives,
                                               const unsigned short* indices, const void* vertices,
                                               unsigned short stride)
{
	// Position, then colour.
	constexpr DWORD declaration[] = {0x20000000, 0x40020000, 0x40040005, 0xFFFFFFFF};
	static DWORD s_uiVertexShader = static_cast<DWORD>(-1);
	if (s_uiVertexShader == static_cast<DWORD>(-1))
	{
		const bool software = !GetCurrentDevice()->SupportsHardwareTransfomations();
		m_pDevice->CreateVertexShader(declaration, nullptr, &s_uiVertexShader,
		                              software ? D3DUSAGE_SOFTWAREPROCESSING : 0);
		if (s_uiVertexShader == static_cast<DWORD>(-1))
			return;
	}
	auto* context = static_cast<TRenderContextD3D*>(GetCurrentRenderContext());
	m_pDevice->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(&TMatrix44::IDENTITY));
	m_pDevice->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(&context->GetViewProjectionMatrix()));
	m_pDevice->SetTransform(D3D8TS_WORLD, reinterpret_cast<const D3DMATRIX*>(&context->GetModelViewMatrix()));
	m_pDevice->SetVertexShader(s_uiVertexShader);
	// The engine counts the types from 0.
	m_pDevice->DrawIndexedPrimitiveUP(static_cast<D3DPRIMITIVETYPE>(type + 1), 0, numVertices, numPrimitives, indices,
	                                  D3DFMT_INDEX16, vertices, stride);
}

void TRenderD3DInterface::Clear(unsigned int, unsigned int, unsigned int, unsigned int, unsigned int flags,
                                unsigned char red, unsigned char green, unsigned char blue, float depth,
                                unsigned int stencil)
{
	DWORD d3dFlags = 0;
	if ((flags & CLEAR_COLOUR) != 0)
		d3dFlags |= D3DCLEAR_TARGET;
	if ((flags & CLEAR_DEPTH) != 0)
	{
		d3dFlags |= D3DCLEAR_ZBUFFER;
		depth = std::clamp(depth, 0.0f, 1.0f);
	}
	if ((flags & CLEAR_STENCIL) != 0)
		d3dFlags |= D3DCLEAR_STENCIL;
	m_pDevice->Clear(0, nullptr, d3dFlags, D3DCOLOR_XRGB(red, green, blue), depth, stencil);
}

void TRenderD3DInterface::SetDefaultRenderStates()
{
	m_pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	m_pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	m_pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
	m_pDevice->SetTextureStageState(0, D3D8TSS_MINFILTER, D3DTEXF_LINEAR);
	m_pDevice->SetTextureStageState(0, D3D8TSS_MAGFILTER, D3DTEXF_LINEAR);
	m_pDevice->SetTextureStageState(0, D3D8TSS_MIPFILTER, D3DTEXF_LINEAR);
}

void TRenderD3DInterface::SetTextureAddressMode(unsigned int stage, unsigned int mode)
{
	constexpr DWORD modes[] = {D3DTADDRESS_WRAP, D3DTADDRESS_MIRROR, D3DTADDRESS_CLAMP, D3DTADDRESS_BORDER};
	if (mode >= std::size(modes))
		return;
	m_pDevice->SetTextureStageState(stage, D3D8TSS_ADDRESSU, modes[mode]);
	m_pDevice->SetTextureStageState(stage, D3D8TSS_ADDRESSV, modes[mode]);
}

void TRenderD3DInterface::SetTextureColorStage(unsigned int stage, unsigned int argument1, unsigned int operation,
                                               unsigned int argument2)
{
	m_pDevice->SetTextureStageState(stage, D3DTSS_COLOROP, operation);
	m_pDevice->SetTextureStageState(stage, D3DTSS_COLORARG1, argument1);
	m_pDevice->SetTextureStageState(stage, D3DTSS_COLORARG2, argument2);
}

void TRenderD3DInterface::SetTextureAlphaStage(unsigned int stage, unsigned int argument1, unsigned int operation,
                                               unsigned int argument2)
{
	m_pDevice->SetTextureStageState(stage, D3DTSS_ALPHAOP, operation);
	m_pDevice->SetTextureStageState(stage, D3DTSS_ALPHAARG1, argument1);
	m_pDevice->SetTextureStageState(stage, D3DTSS_ALPHAARG2, argument2);
}

// --- Colour correction ---

void TRenderD3DInterface::SetContrast(float contrast)
{
	m_fContrast = std::clamp(contrast, 0.0f, 1.0f);
	m_bColourRampOutdated = true;
}

void TRenderD3DInterface::SetBrightness(float brightness)
{
	m_fBrightness = std::clamp(brightness, 0.0f, 1.0f);
	m_bColourRampOutdated = true;
}

void TRenderD3DInterface::SetGamma(float gamma)
{
	m_fGamma = std::clamp(gamma, 0.0f, 1.0f);
	m_bColourRampOutdated = true;
}

void TRenderD3DInterface::SetSaturate(float saturate)
{
	m_fSaturate = std::clamp(saturate, 0.0f, 1.0f);
	m_bColourRampOutdated = true;
}

float TRenderD3DInterface::GetContrast() const
{
	return m_fContrast;
}

float TRenderD3DInterface::GetBrightness() const
{
	return m_fBrightness;
}

float TRenderD3DInterface::GetGamma() const
{
	return m_fGamma;
}

float TRenderD3DInterface::GetSaturate() const
{
	return m_fSaturate;
}

void TRenderD3DInterface::UpdateColourSettings()
{
	if (IsColourCorrection())
		m_pDevice->SetGammaRamp(0, GetCurrentColourRamp());
}

bool TRenderD3DInterface::IsCapableColourCorrection()
{
	if (m_bColourCorrectionChecked)
		return m_bCapableColourCorrection;
	D3DCAPS8 caps;
	m_bCapableColourCorrection =
	    SUCCEEDED(m_pDevice->GetDeviceCaps(&caps)) && (caps.Caps2 & D3D8CAPS2_FULLSCREENGAMMA) != 0;
	return m_bCapableColourCorrection;
}

void TRenderD3DInterface::EnableColourCorrection(bool enable)
{
	m_bColourCorrection = IsCapableColourCorrection() && enable;
}

void TRenderD3DInterface::ForceEnableColourCorrection(bool enable)
{
	m_bColourCorrection = enable;
}

bool TRenderD3DInterface::IsColourCorrection()
{
	return m_bColourCorrection;
}

D3DGAMMARAMP* TRenderD3DInterface::GetCurrentColourRamp()
{
	ComputeTables();
	return &m_oColourRamp;
}

void TRenderD3DInterface::ComputeTables()
{
	if (!m_bColourRampOutdated)
		return;
	for (int i = 0; i < 256; ++i)
	{
		float value = static_cast<float>(i) * 0.003921569f;
		value = TransformGamma(m_fGamma, value);
		value = TransformContrast(m_fContrast, value);
		value = std::clamp(-0.5f + value + m_fBrightness, 0.0f, 1.0f); // TransformBrightness, but in this order
		const auto level = static_cast<WORD>(TMath::TruncToInt(value * 65535.0f));
		m_oColourRamp.red[i] = level;
		m_oColourRamp.green[i] = level;
		m_oColourRamp.blue[i] = level;
	}
	m_bColourRampOutdated = false;
}

float TRenderD3DInterface::TransformGamma(float gamma, float value)
{
	const float amount = (gamma + -0.5f) * 2.0f;
	if (gamma > 0.5f)
		return TMath::Pow(value, 1.0f / (amount * scm_fGammaMax + (1.0f - amount)));
	if (gamma < 0.5f)
		return TMath::Pow(value, 1.0f / (-amount * scm_fGammaMin + (1.0f - -amount)));
	return value;
}

float TRenderD3DInterface::TransformContrast(float contrast, float value)
{
	if (contrast < 0.5f)
		return (-0.5f + value) * 2.0f * contrast + 0.5f;
	if (contrast > 0.5f)
		return TMath::Gain(contrast, value);
	return value;
}

float TRenderD3DInterface::TransformBrightness(float brightness, float value)
{
	return std::clamp(-0.5f + brightness + value, 0.0f, 1.0f);
}

float TRenderD3DInterface::NormalizeValue(float value) const
{
	return (value + -0.5f) * 2.0f;
}

float TRenderD3DInterface::DeNormalizeValue(float value) const
{
	return value * 0.5f + 0.5f;
}

} // namespace Toshi

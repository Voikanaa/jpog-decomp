// TRenderInterface without its resource tree (TRenderInterfaceResources.cpp).

#include "toshi/render/TRenderInterface.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TIndexPoolResource.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TVertexPoolResource.h"

#include <cstdint>

namespace Toshi
{

namespace
{

using Device = TRenderAdapter::Mode::Device;

constexpr unsigned short MAX_STATIC = 11000; // vertices or indices of each factory

bool s_bFlushShaderSorted = false;

unsigned int FloatToByte(float value)
{
	return static_cast<unsigned int>(static_cast<std::int64_t>(value * 255.0f));
}

const char* YesNo(bool value)
{
	return value ? "Yes!" : "No";
}

bool CanShow(const Device* device, const TRenderInterface::DisplayParams& params)
{
	if (device->IsSoftware())
		return false;
	if (params.uiColourDepth == 32 && !device->GetMode()->Is32Bit())
		return false;
	if (params.uiColourDepth == 16 && !device->GetMode()->Is16Bit())
		return false;
	if (params.bWindowed && !device->CanRenderWindowed())
		return false;
	return device->GetMode()->GetWidth() == params.uiWidth && device->GetMode()->GetHeight() == params.uiHeight &&
	       device->IsDepthStencilFormatSupported(static_cast<Device::DEPTHSTENCILFORMAT>(params.eDepthStencilFormat));
}

void DumpDevice(TFile* file, const Device* device)
{
	static const char* const FORMAT_NAMES[Device::NUM_DEPTHSTENCILFORMATS] = {"D16_S0", "D15_S1", "D24_S0", "D24_S8",
	                                                                          "D32_S0"};
	file->CPrintf("      Supported Device [\"%s\"]: \r\n", device->GetTypeString());
	file->CPrintf("        Supports Hardware TnL? [\"%s\"]: \r\n", YesNo(device->SupportsHardwareTransfomations()));
	file->CPrintf("        Supports Windowed? [\"%s\"]: \r\n", YesNo(device->CanRenderWindowed()));
	file->CPrintf("        Supported Depth/Stencil Modes : ");
	for (int format = 0; format < Device::NUM_DEPTHSTENCILFORMATS; ++format)
	{
		if (device->IsDepthStencilFormatSupported(static_cast<Device::DEPTHSTENCILFORMAT>(format)))
			file->CPrintf("\"%s\" ", FORMAT_NAMES[format]);
	}
	file->CPrintf("\r\n");
}

void DumpAdapter(TFile* file, TRenderAdapter* adapter)
{
	file->CPrintf("Adapter       : %d\r\n", adapter->GetIndex());
	file->CPrintf("  Driver      : %s\r\n", adapter->GetDriver().GetString(0));
	file->CPrintf("  Description : %s\r\n", adapter->GetDescription().GetString(0));
	file->CPrintf("  Product ID  : %u\r\n", adapter->GetProductID());
	file->CPrintf("  Version     : %u\r\n", adapter->GetVersion());
	file->CPrintf("  Sub-version : %u\r\n", adapter->GetSubVersion());
	file->CPrintf("  Build       : %u\r\n", adapter->GetBuild());
	// The original prints the address of the last part.
	const TRenderAdapter::Identifier* id = adapter->GetIdentifier();
	file->CPrintf("  GUID        : %u-%u-%u-%u\r\n", id->uiData1, id->uiData2, id->uiData3, id->aData4[0]);

	TNodeList<TRenderAdapter::Mode>* modes = adapter->GetModeList();
	file->CPrintf("  Supports %d modes:\r\n", modes->Count());
	for (TRenderAdapter::Mode* mode = modes->Begin(); mode != modes->End(); mode = mode->Next())
	{
		// Quirk `dump-modes`: the original forgets the last two values.
		file->CPrintf("    Mode %d: %ux%u , %uhz: 16/32 bit Frame Buffer [%s/%s]\r\n", mode->GetIndex(),
		              mode->GetWidth(), mode->GetHeight(), mode->GetRefreshRate(), YesNo(mode->Is16Bit()),
		              YesNo(mode->Is32Bit()));
		for (int i = 0; i < adapter->GetNumSupportedDevices(); ++i)
			DumpDevice(file, mode->GetDevice(i));
	}
}

// Deletes the resources of a list and everything below them, without OnDestroy.
void DeleteResources(TNodeTree<TResource>& tree, TResource* first)
{
	while (first != nullptr)
	{
		TResource* next = first->Next() == first ? nullptr : first->Next();
		DeleteResources(tree, first->Child());
		tree.Remove(first, false);
		first->Delete();
		first = next;
	}
}

} // namespace

bool TSTDCALL TRenderInterface_GetFlushShaderSorted()
{
	return s_bFlushShaderSorted;
}

JPOG_DEFINE_ABSTRACT_CLASS(TRenderInterface, TObject)

TRenderInterface::BeginSceneEvent& TRenderInterface::BeginSceneEvent::operator=(const BeginSceneEvent&) = default;
TRenderInterface::EndSceneEvent& TRenderInterface::EndSceneEvent::operator=(const EndSceneEvent&) = default;

TRenderInterface::TRenderInterface()
    : m_bInScene(false), m_bCreated(false), m_bDisplayCreated(false), m_oScreenOffset(0.0f, 0.0f),
      m_pCurrentRenderContext(nullptr), m_pRenderContext(nullptr), m_pKernelInterface(nullptr), m_apSystemResources(),
      m_pDebugText(nullptr), m_pInvalidTexture(nullptr), m_uiNextResourceUId(1), m_uiFrameCount(0),
      m_bHasDyingResources(false), m_oBeginSceneEmitter(this), m_oEndSceneEmitter(this)
{
	TCString("Creating TRenderInterface\n").Print();
	s_Interface = this;
	TCString("Created TRenderInterface\n").Print();

	// One white light from above.
	m_oLightDirection.Set(0.47f, -0.74f, 0.47f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	                      0.0f);
	m_oLightColour.Set(128.0f, 128.0f, 128.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	                   0.0f);
}

TRenderInterface::~TRenderInterface()
{
	TCString("Destroying TRenderInterface\n").Print();
	s_Interface = nullptr;
	TCString("Destroyed TRenderInterface\n").Print();
	DeleteResources(m_oResources, m_oResources.Attached());
}

bool TRenderInterface::Create(TKernelInterface* kernel)
{
	m_pKernelInterface = kernel;
	m_pRenderContext = CreateRenderContext();
	if (m_pRenderContext == nullptr)
		return false;
	SetCurrentRenderContext(m_pRenderContext);
	m_bCreated = true;
	return true;
}

bool TRenderInterface::Destroy()
{
	SetCurrentRenderContext(nullptr);
	delete m_pRenderContext;
	m_pRenderContext = nullptr;
	m_pKernelInterface = nullptr;
	m_bCreated = false;
	return true;
}

bool TRenderInterface::CreateDisplay(const DisplayParams*)
{
	m_bDisplayCreated = true;
	return true;
}

bool TRenderInterface::DestroyDisplay()
{
	m_bDisplayCreated = false;
	return true;
}

bool TRenderInterface::Update(float)
{
	FlushDyingResources();
	return true;
}

bool TRenderInterface::BeginScene()
{
	++m_uiFrameCount;
	return true;
}

bool TRenderInterface::EndScene()
{
	return true;
}

void TRenderInterface::RenderIndexPrimitive(PRIMITIVETYPE, unsigned int, unsigned int, const unsigned short*,
                                            const void*, unsigned short)
{
}

void TRenderInterface::ConnectDefaultViewportHandlers(TViewport&)
{
}

void TRenderInterface::FailedD3DMessageBox()
{
}

void TRenderInterface::FailedDisplayMessageBox()
{
}

void TRenderInterface::DumpStats()
{
	TFile* file = TFile::Create("TRenderInterface.txt", 8);
	if (file == nullptr)
		return;
	file->CPrintf("-\r\n");
	file->CPrintf("Toshi rendering interface through object [\"%s\"] Version : %u.%u\r\n", GetClass().GetName(),
	              GetClass().GetVersionMajor(), GetClass().GetVersionMinor());
	file->CPrintf("-\r\n");
	for (TRenderAdapter* adapter = m_oAdapters.Begin(); adapter != m_oAdapters.End(); adapter = adapter->Next())
		DumpAdapter(file, adapter);
	TFile::Destroy(file);
}

const TRenderAdapter::Mode::Device* TRenderInterface::FindDevice(const DisplayParams* params)
{
	for (TRenderAdapter* adapter = m_oAdapters.Begin(); adapter != m_oAdapters.End(); adapter = adapter->Next())
	{
		TNodeList<TRenderAdapter::Mode>* modes = adapter->GetModeList();
		for (TRenderAdapter::Mode* mode = modes->Begin(); mode != modes->End(); mode = mode->Next())
		{
			for (int i = 0; i < adapter->GetNumSupportedDevices(); ++i)
			{
				const Device* device = mode->GetDevice(i);
				if (CanShow(device, *params))
					return device;
			}
		}
	}
	TCString().Format("Unable to find the passed device!\n");
	return nullptr;
}

TRenderAdapter::Mode::Device::DEPTHSTENCILFORMAT TRenderInterface::MakeDepthStencilFormat(unsigned int depthBits,
                                                                                          unsigned int stencilBits)
{
	if (depthBits == 16 && stencilBits == 0)
		return Device::DEPTHSTENCILFORMAT_D16_S0;
	if (depthBits == 15 && stencilBits == 1)
		return Device::DEPTHSTENCILFORMAT_D15_S1;
	if (depthBits == 24 && stencilBits == 1)
		return Device::DEPTHSTENCILFORMAT_D24_S0;
	if (depthBits == 24 && stencilBits == 8)
		return Device::DEPTHSTENCILFORMAT_D24_S8;
	if (depthBits == 32 && stencilBits == 0)
		return Device::DEPTHSTENCILFORMAT_D32_S0;
	return Device::DEPTHSTENCILFORMAT_INVALID;
}

unsigned int TRenderInterface::MakeRGBA(int red, int green, int blue, int alpha)
{
	return MakeRGBA(static_cast<unsigned int>(red), static_cast<unsigned int>(green), static_cast<unsigned int>(blue),
	                static_cast<unsigned int>(alpha));
}

unsigned int TRenderInterface::MakeRGBA(unsigned int red, unsigned int green, unsigned int blue, unsigned int alpha)
{
	return alpha << 24 | red << 16 | green << 8 | blue;
}

unsigned int TRenderInterface::MakeRGBA(float red, float green, float blue, float alpha)
{
	return MakeRGBA(FloatToByte(red), FloatToByte(green), FloatToByte(blue), FloatToByte(alpha));
}

void TRenderInterface::FlushShaders()
{
	if (!m_bInScene)
		return;
	TResource* first = m_apSystemResources[SYSRESOURCE_SHADERS]->Child();
	s_bFlushShaderSorted = false;
	FlushShadersRecurse(first);
	s_bFlushShaderSorted = true;
	FlushShadersRecurse(first);
}

void TRenderInterface::FlushShadersRecurse(TResource* first)
{
	TResource* resource = first;
	while (resource != nullptr)
	{
		if (resource->IsA(TShader::m_sClass))
			static_cast<TShader*>(resource)->Flush();
		resource = resource->Next();
		if (resource == first)
			break;
	}
}

void TRenderInterface::DestroyShaders()
{
	DestroyResourceTypeRecurse(TShader::m_sClass, m_apSystemResources[SYSRESOURCE_SHADERS]);
}

// The classes found by name belong to TRenderD3DInterface.dll and the shader DLLs. The original
// doesn't check that they are there.
bool TRenderInterface::CreateSystemResources()
{
	struct Entry
	{
		SYSRESOURCES resource;
		const char* className; // null for a TNullResource, which only groups others
		const char* name;
		SYSRESOURCES parent; // NUM_SYSRESOURCES for the top level
	};
	static const Entry ENTRIES[] = {
	    {SYSRESOURCE_VFACTORIES, nullptr, "VFactories", NUM_SYSRESOURCES},
	    {SYSRESOURCE_VFSYSVNDUV1, "TVertexFactoryResource", "VFSYSVNDUV1", SYSRESOURCE_VFACTORIES},
	    {SYSRESOURCE_VFSKIN, "TVertexFactoryResource", "VFSKIN", SYSRESOURCE_VFACTORIES},
	    {SYSRESOURCE_SHADERS, nullptr, "Shaders", NUM_SYSRESOURCES},
	    {SYSRESOURCE_SHSYS, "TSysShaderHAL", "SHSYS", SYSRESOURCE_SHADERS},
	    {SYSRESOURCE_SHSKIN, "TSkinShaderHAL", "SHSKIN", SYSRESOURCE_SHADERS},
	    {SYSRESOURCE_SHLINE, "TLineShaderHAL", "SHLINE", SYSRESOURCE_SHADERS},
	    {SYSRESOURCE_IFACTORIES, nullptr, "IFactories", NUM_SYSRESOURCES},
	    {SYSRESOURCE_IFSYS, "TIndexFactoryResource", "IFSYS", SYSRESOURCE_IFACTORIES},
	    {SYSRESOURCE_STORAGE, nullptr, "Storage", NUM_SYSRESOURCES},
	    {SYSRESOURCE_MESHES, nullptr, "Meshes", SYSRESOURCE_STORAGE},
	    {SYSRESOURCE_TEXTURES, nullptr, "Textures", SYSRESOURCE_STORAGE},
	    {SYSRESOURCE_SOUNDS, nullptr, "Sounds", SYSRESOURCE_STORAGE},
	    {SYSRESOURCE_GFXFILES, nullptr, "GFXFiles", SYSRESOURCE_STORAGE},
	    {SYSRESOURCE_SCENE, "TScene", "Scene", NUM_SYSRESOURCES},
	    {SYSRESOURCE_TEXTUREFACTORY, "TTextureFactoryHAL", "TextureFactory", NUM_SYSRESOURCES},
	};

	TCString("  Adding base resources\n").Print();
	for (const Entry& entry : ENTRIES)
	{
		const TClass* type =
		    entry.className == nullptr ? &TNullResource::m_sClass : TClass::Find(entry.className, nullptr);
		if (type == nullptr)
			return false;
		TResource* parent = entry.parent == NUM_SYSRESOURCES ? nullptr : m_apSystemResources[entry.parent];
		TResource* resource = CreateResource(type, entry.name, parent);
		if (resource == nullptr)
			return false;
		m_apSystemResources[entry.resource] = resource;

		if (entry.resource == SYSRESOURCE_VFSYSVNDUV1 || entry.resource == SYSRESOURCE_VFSKIN)
		{
			TVertexFactoryFormat format{};
			format.m_uiNumStreams = 1;
			format.m_aStreams[0].uiVertexSize = entry.resource == SYSRESOURCE_VFSKIN ? 0x28 : 0x18;
			static_cast<TVertexFactoryResourceInterface*>(resource)->Create(&format, MAX_STATIC, 0);
		}
		else if (entry.resource == SYSRESOURCE_IFSYS)
			static_cast<TIndexFactoryResourceInterface*>(resource)->Create(MAX_STATIC, 0);
		else if (entry.className != nullptr)
			resource->Create();
	}

	// The shaders of skin, terrain, terrain decal and system materials.
	const SYSRESOURCES shaders[] = {SYSRESOURCE_SHSKIN, SYSRESOURCE_10, SYSRESOURCE_10, SYSRESOURCE_SHSYS};
	for (int i = 0; i < 4; ++i)
		m_oMaterialLibraryManager.SetShader(i, static_cast<TShader*>(m_apSystemResources[shaders[i]]));
	return true;
}

TRenderContext* TRenderInterface::SetCurrentRenderContext(TRenderContext* context)
{
	TRenderContext* previous = m_pCurrentRenderContext;
	m_pCurrentRenderContext = context;
	return previous;
}

void TRenderInterface::GetScreenOffset(TVector2& offset)
{
	offset = m_oScreenOffset;
}

void TRenderInterface::SetScreenOffset(TVector2& offset)
{
	m_oScreenOffset = offset;
}

float TRenderInterface::GetScreenAspectRatio()
{
	return 4.0f / 3.0f;
}

float TRenderInterface::GetPixelAspectRatio()
{
	return 1.0f;
}

bool TRenderInterface::SetPixelAspectRatio(float)
{
	return false;
}

bool TRenderInterface::IsTextureFormatSupported(TTEXTURERESOURCEFORMAT)
{
	return true;
}

bool TRenderInterface::Supports32BitTextures()
{
	return false;
}

bool TRenderInterface::IsInScene()
{
	return m_bInScene;
}

bool TRenderInterface::IsCreated()
{
	return m_bCreated;
}

bool TRenderInterface::IsDisplayCreated()
{
	return m_bDisplayCreated;
}

TKernelInterface* TRenderInterface::GetKernelInterface()
{
	return m_pKernelInterface;
}

unsigned int TRenderInterface::GetRenderFrameCount()
{
	return m_uiFrameCount;
}

TRenderContext* TRenderInterface::GetCurrentRenderContext()
{
	return m_pCurrentRenderContext;
}

void TRenderInterface::SetLightDirectionMatrix(const TMatrix44& matrix)
{
	m_oLightDirection = matrix;
}

const TMatrix44& TRenderInterface::GetLightDirectionMatrix() const
{
	return m_oLightDirection;
}

void TRenderInterface::GetLightDirectionMatrix(TMatrix44& matrix) const
{
	matrix = m_oLightDirection;
}

void TRenderInterface::SetLightColourMatrix(const TMatrix44& matrix)
{
	m_oLightColour = matrix;
}

const TMatrix44& TRenderInterface::GetLightColourMatrix() const
{
	return m_oLightColour;
}

void TRenderInterface::GetLightColourMatrix(TMatrix44& matrix) const
{
	matrix = m_oLightColour;
}

TNodeList<TRenderAdapter>* TRenderInterface::GetAdapterList()
{
	return &m_oAdapters;
}

TDebugText* TRenderInterface::GetDebugText()
{
	return m_pDebugText;
}

TTextureResource* TRenderInterface::GetInvalidTexture()
{
	return m_pInvalidTexture;
}

void TRenderInterface::CreateMaterialLibraryManager()
{
	m_oMaterialLibraryManager.Create();
}

void TRenderInterface::DestroyMaterialLibraryManager()
{
	m_oMaterialLibraryManager.Destroy();
}

TMaterialLibraryManager* TRenderInterface::GetMaterialLibraryManager()
{
	return &m_oMaterialLibraryManager;
}

TKeyframeLibraryManager& TRenderInterface::GetKeyframeLibraryManager()
{
	return m_oKeyframeLibraryManager;
}

TEmitter<TRenderInterface, TRenderInterface::BeginSceneEvent>* TRenderInterface::GetBeginSceneEmitter()
{
	return &m_oBeginSceneEmitter;
}

TEmitter<TRenderInterface, TRenderInterface::EndSceneEvent>* TRenderInterface::GetEndSceneEmitter()
{
	return &m_oEndSceneEmitter;
}

TRenderInterface* TRenderInterface::GetRenderer()
{
	return s_Interface;
}

} // namespace Toshi

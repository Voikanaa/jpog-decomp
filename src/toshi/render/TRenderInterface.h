#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TRefCounted.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/containers/TNodeTree.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/TKeyframeLibrary.h"
#include "toshi/render/TMaterialLibraryManager.h"
#include "toshi/render/TRenderAdapter.h"
#include "toshi/render/TTextureResource.h"

namespace Toshi
{

class TDebugText;
class TKernelInterface;
class TModel;
class TRenderCapture;
class TRenderContext;
class TResource;
class TViewport;

// Abstract renderer (TRenderInterface.dll); TRenderD3DInterface.dll implements it.
// The virtual order matches the original vtable (symbols/vtables.csv). Holders count references in the
// TRefCounted part (offset 4) and delete the renderer when the count drops to zero.
class TRenderInterface : public TObject, public TRefCounted
{
	friend class TMaterialLibrary;
	friend class TMaterialLibraryManager;
	friend class TTextureResource;

public:
	class DisplayParams
	{
	public:
		unsigned int uiWidth;
		unsigned int uiHeight;
		unsigned int uiColourDepth;
		unsigned int eDepthStencilFormat;
		bool bWindowed;
	};

	// Thrown by TRenderD3DInterface.dll around each scene.
	class BeginSceneEvent
	{
	public:
		BeginSceneEvent& operator=(const BeginSceneEvent& other);
	};
	class EndSceneEvent
	{
	public:
		EndSceneEvent& operator=(const EndSceneEvent& other);
	};

	enum PRIMITIVETYPE : int
	{
		PRIMITIVETYPE_LINES = 1, // our name
	};

	// The renderer's built-in resources, some of them only parents. The names are not exported; ours
	// follow the resources' names.
	enum SYSRESOURCES : int
	{
		SYSRESOURCE_VFACTORIES,
		SYSRESOURCE_VFSYSVNDUV1, // vertices of the system shader
		SYSRESOURCE_VFSKIN,      // vertices of the skin shader
		SYSRESOURCE_3,
		SYSRESOURCE_4,
		SYSRESOURCE_IFACTORIES,
		SYSRESOURCE_IFSYS,
		SYSRESOURCE_SHADERS,
		SYSRESOURCE_SHSYS,
		SYSRESOURCE_SHSKIN,
		SYSRESOURCE_10, // the terrain shader's place, but nothing sets it
		SYSRESOURCE_SHLINE,
		SYSRESOURCE_STORAGE,
		SYSRESOURCE_MESHES,
		SYSRESOURCE_TEXTURES,
		SYSRESOURCE_SOUNDS,
		SYSRESOURCE_GFXFILES,
		SYSRESOURCE_SCENE,
		SYSRESOURCE_TEXTUREFACTORY,
		NUM_SYSRESOURCES,
	};

	// A search for all resources with a name; m_iFound counts how many were returned (our names).
	class FindFirstData
	{
	public:
		const char* m_szName;
		TResource* m_pParent;
		int m_iFound;
	};

	TRenderInterface();
	~TRenderInterface() override;

	TClass& GetClass() const override;
	// These four also have a base implementation, which subclasses call.
	virtual bool CreateDisplay(const DisplayParams* params) = 0;
	virtual bool DestroyDisplay() = 0;
	// Pumps window messages; returns false once the window has been closed.
	virtual bool Update(float deltaTime) = 0; // the base deletes dying resources
	virtual bool BeginScene() = 0;            // the base counts the frame
	virtual bool EndScene() = 0;
	virtual TRenderAdapter::Mode::Device* GetCurrentDevice() const = 0;
	virtual const DisplayParams* GetCurrentDisplayParams() const = 0;
	virtual bool Create(TKernelInterface* kernel);
	virtual bool Destroy();
	virtual void RenderIndexPrimitive(PRIMITIVETYPE type, unsigned int numVertices, unsigned int numPrimitives,
	                                  const unsigned short* indices, const void* vertices, unsigned short stride);
	// Writes the adapters, modes and devices to TRenderInterface.txt.
	virtual void DumpStats();
	virtual void GetScreenOffset(TVector2& offset);
	virtual void SetScreenOffset(TVector2& offset);
	virtual float GetScreenAspectRatio();
	virtual float GetPixelAspectRatio();
	virtual bool SetPixelAspectRatio(float ratio);
	virtual bool IsTextureFormatSupported(TTEXTURERESOURCEFORMAT format);
	virtual bool Supports32BitTextures();
	virtual TRenderContext* CreateRenderContext() = 0;
	virtual TRenderCapture* CreateCapture() = 0;
	virtual void DestroyCapture(TRenderCapture* capture) = 0;
	virtual void SetLightDirectionMatrix(const TMatrix44& matrix);
	virtual void SetLightColourMatrix(const TMatrix44& matrix);
	virtual void ConnectDefaultViewportHandlers(TViewport& viewport);
	virtual TModel* CreateModel(const char* name, bool load) = 0;
	virtual void FailedD3DMessageBox();
	virtual void FailedDisplayMessageBox();

	bool IsInScene();
	bool IsCreated();
	bool IsDisplayCreated();
	TKernelInterface* GetKernelInterface();
	// How many scenes were begun.
	unsigned int GetRenderFrameCount();

	TRenderContext* GetCurrentRenderContext();
	TRenderContext* SetCurrentRenderContext(TRenderContext* context); // returns the old one

	// Up to four lights, one in each row.
	const TMatrix44& GetLightDirectionMatrix() const;
	void GetLightDirectionMatrix(TMatrix44& matrix) const;
	const TMatrix44& GetLightColourMatrix() const;
	void GetLightColourMatrix(TMatrix44& matrix) const;

	TNodeList<TRenderAdapter>* GetAdapterList();
	// The first device that can show the mode `params` asks for, or null.
	const TRenderAdapter::Mode::Device* FindDevice(const DisplayParams* params);
	// DEPTHSTENCILFORMAT_INVALID if there is none with these numbers of bits.
	TRenderAdapter::Mode::Device::DEPTHSTENCILFORMAT MakeDepthStencilFormat(unsigned int depthBits,
	                                                                        unsigned int stencilBits);
	// 0xAARRGGBB. The floats are from 0 to 1.
	static unsigned int TSTDCALL MakeRGBA(int red, int green, int blue, int alpha);
	static unsigned int TSTDCALL MakeRGBA(unsigned int red, unsigned int green, unsigned int blue, unsigned int alpha);
	static unsigned int TSTDCALL MakeRGBA(float red, float green, float blue, float alpha);

	// Draws what the shaders have collected, in a scene only: first unsorted, then sorted things.
	void FlushShaders();

	// Looks a resource up by its path of names below `parent` (or the top level), separated by \ or /.
	TResource* FindResource(const char* path, TResource* parent);
	TResource* FindResource(unsigned int uid, TResource* parent); // always null
	// Looks a resource up by name: `parent` and all below it, or everything if that is null.
	TResource* FindOrphanedResource(const char* name, TResource* parent);
	// The same one after another. Set m_iFound to 0 as well, FindNextResourceInit doesn't.
	void FindNextResourceInit(FindFirstData& data, const char* name, TResource* parent);
	TResource* FindNextResource(FindFirstData& data);
	TResource* GetSystemResource(SYSRESOURCES resource);
	TResource* CreateResource(const TClass* type, const char* name, TResource* parent);
	TResource* CreateResourceInPlace(const TClass* type, void* memory, const char* name, TResource* parent);
	void DestroyResource(TResource* resource);
	void FlushDyingResources();
	void SetAsLastChild(TResource* resource);
	// Prints `resource` and all below it, or everything if that is null.
	void DumpResourceTree(TResource* resource);
	TNodeTree<TResource>* GetResourceTree();

	TDebugText* GetDebugText();
	TTextureResource* GetInvalidTexture();
	void CreateMaterialLibraryManager();
	void DestroyMaterialLibraryManager();
	TMaterialLibraryManager* GetMaterialLibraryManager();
	TKeyframeLibraryManager& GetKeyframeLibraryManager();
	TEmitter<TRenderInterface, BeginSceneEvent>* GetBeginSceneEmitter();
	TEmitter<TRenderInterface, EndSceneEvent>* GetEndSceneEmitter();

	// The renderer; the original reads the private static inline.
	static TRenderInterface* GetInterface() { return s_Interface; }
	static TRenderInterface* TSTDCALL GetRenderer();

	TRENDER_DATA static TClass m_sClass;

protected:
	virtual bool CreateSystemResources();
	virtual void DestroySystemResources();
	void DestroyAllResources();
	void DestroyShaders();

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void FlushShadersRecurse(TResource* first);
	void DestroyResourceRecurse(TResource* first);
	void DestroyResourceTypeRecurse(const TClass& type, TResource* first);
	void DestroyDyingResources(TResource* first);
	void DeleteResource(TResource* resource);
	void DeleteResourceRecurse(TResource* resource);
	void DeleteResourceAtomic(TResource* resource);

	TRENDER_DATA static TRenderInterface* s_Interface;

protected: // for the Direct3D renderer
	bool m_bInScene;
	bool m_bCreated;
	bool m_bDisplayCreated;
	TVector2 m_oScreenOffset;
	TRenderContext* m_pCurrentRenderContext;
	TRenderContext* m_pRenderContext; // its own, made by Create
	TKernelInterface* m_pKernelInterface;
	TResource* m_apSystemResources[NUM_SYSRESOURCES];
	TMatrix44 m_oLightDirection;
	TMatrix44 m_oLightColour;
	TDebugText* m_pDebugText;
	TTextureResource* m_pInvalidTexture;
	TNodeList<TRenderAdapter> m_oAdapters;
	TNodeTree<TResource> m_oResources;
	unsigned int m_uiNextResourceUId;
	unsigned int m_uiFrameCount;
	bool m_bHasDyingResources;
	TMaterialLibraryManager m_oMaterialLibraryManager;
	TKeyframeLibraryManager m_oKeyframeLibraryManager;
	TEmitter<TRenderInterface, BeginSceneEvent> m_oBeginSceneEmitter;
	TEmitter<TRenderInterface, EndSceneEvent> m_oEndSceneEmitter;
};

JPOG_ASSERT_SIZE(TRenderInterface::DisplayParams, 0x14);
JPOG_ASSERT_SIZE(TRenderInterface, 0x174);

// Whether FlushShaders is at the things that have to be drawn sorted.
extern "C" bool TSTDCALL TRenderInterface_GetFlushShaderSorted();

} // namespace Toshi

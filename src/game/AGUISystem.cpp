#include "game/AGUISystem.h"

#include "game/AApplication.h"
#include "game/AGUITempAudioContext.h"
#include "game/AGUITextureFactory.h"
#include "game/ARootTask.h"
#include "pguirenderer/PGUIRenderer.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/TMaterialLibraryManager.h"
#include "toshi/render/TResource.h"

#include <new>

using namespace Toshi;

namespace
{

constexpr int kFirstMonth = 0x1C1F; // the locale's number of "Jan"
constexpr int kSpriteShaderIndex = 4;
constexpr TRenderInterface::SYSRESOURCES kShaderParent = static_cast<TRenderInterface::SYSRESOURCES>(7);

} // namespace

// The version is assumed, as for the placeholder tasks (ASystemTasks.h).
TClass AGUISystem::m_sClass("AGUISystem", &TTask::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                            DeinitialiseStatic, 0x10000);

AGUISystem::AGUISystem()
    : m_pInterface(static_cast<TGUIInterface*>(TClass::Find("TGUIInterface", nullptr)->CreateObject()))
{
	m_pInterface->SetKernelInterface(g_oTheApp.GetKernel());
	m_pTextureFactory = new AGUITextureFactory();
	m_pFontFactory = new PGUITRFontFactory();
	m_pInterface->SetTextureFactory(m_pTextureFactory);
	m_pInterface->SetFontFactory(m_pFontFactory);
	m_oErrorListener.Connect(m_pInterface->GetErrorEmitter(), this, OnErrorEvent, 0);
}

AGUISystem::~AGUISystem()
{
}

TClass& AGUISystem::GetClass() const
{
	return m_sClass;
}

AGUISystem* TSTDCALL AGUISystem::GetGUISystem()
{
	return g_oTheApp.GetRootTask()->GetGUISystem();
}

TManagedPtr<TGUIInterface> AGUISystem::GetGUIInterface() const
{
	return m_pInterface;
}

PGUITRDisplayContext* AGUISystem::GetDisplayContext() const
{
	return m_pDisplayContext;
}

PGUITRTextureFactory* AGUISystem::GetTextureFactory() const
{
	return m_pTextureFactory;
}

PGUITRFontFactory* AGUISystem::GetFontFactory() const
{
	return m_pFontFactory;
}

bool TSTDCALL AGUISystem::OnErrorEvent(AGUISystem*, TGUIInterface*, TGUIInterface::RuntimeError*)
{
	return true;
}

bool AGUISystem::OnCreate()
{
	const TManagedPtr<TRenderInterface> renderer = g_oTheApp.GetRootTask()->GetRenderInterface();
	m_pRootResource = renderer->CreateResource(&TNullResource::m_sClass, nullptr, nullptr);
	m_pSpriteShader = static_cast<TShader*>(renderer->CreateResource(
	    TClass::Find("TSpriteShaderHAL", nullptr), "SHSPRITE", renderer->GetSystemResource(kShaderParent)));
	m_pSpriteShader->Create();
	// The original writes the manager's member inline.
	renderer->GetMaterialLibraryManager()->SetShader(kSpriteShaderIndex, m_pSpriteShader);

	TLocale* locale = TSystem::GetLocale();
	for (int i = 0; i < MONTH_COUNT; i++)
		m_aMonthNames[i] = locale->Get(kFirstMonth + i);

	m_pInterface->Create();
	m_pDisplayContext = new PGUITRDisplayContext();
	m_pDisplayContext->Create(renderer, m_pTextureFactory, m_pFontFactory);
	m_pAudioContext = new AGUITempAudioContext();
	m_pTextureFactory->SetTextureRoot(TCString("data/gui/textures"));
	// TODO(#53): the sound factory and input context, the screen, the menus, the two scenes and
	// LoadMain (main.gui and the GUI's material library).
	return true;
}

bool AGUISystem::OnUpdate(float)
{
	m_pDisplayContext->SetCurrentTime(GetScheduler()->GetTotalTime());
	return true;
}

// Not called when the game exits: the scheduler then only deletes the tasks under Update3.
void AGUISystem::OnDestroy()
{
	g_oTheApp.GetRootTask()->UnloadMaterialLibrary(0);
	// Deletes the texture and font factories too.
	delete m_pDisplayContext;
	m_pDisplayContext = nullptr;
	m_pTextureFactory = nullptr;
	m_pFontFactory = nullptr;
	if (m_pRootResource != nullptr)
		m_pRootResource->DestroyResource();
	TTask::OnDestroy();
}

TObject* TSTDCALL AGUISystem::CreateObject()
{
	return new AGUISystem();
}

TObject* TSTDCALL AGUISystem::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AGUISystem();
}

void TSTDCALL AGUISystem::InitialiseStatic()
{
}

void TSTDCALL AGUISystem::DeinitialiseStatic()
{
}

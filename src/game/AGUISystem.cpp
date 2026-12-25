#include "game/AGUISystem.h"

#include "game/AApplication.h"
#include "game/AGUIMatLibPicture.h"
#include "game/AGUITempAudioContext.h"
#include "game/AGUITempSoundFactory.h"
#include "game/AGUITextureFactory.h"
#include "game/AGameDialog.h"
#include "game/AMoviePlayer.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/ARootTask.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguirenderer/PGUITRDisplayContext.h"
#include "pguirenderer/PGUITRFontFactory.h"
#include "pguirenderer/PGUITRRenderObject.h"
#include "toshi/gui/TGUIMemory.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/TMaterialLibraryManager.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TScene.h"
#include "toshi/render/TSpriteShader.h"

#include <algorithm>
#include <new>

using namespace Toshi;

namespace
{

constexpr int kFirstMonth = 0x1C1F; // the locale's number of "Jan"
constexpr int kMaxScreenWidth = 800;
constexpr int kMaxScreenHeight = 600;
constexpr int kSpriteShaderIndex = 4;
constexpr int kPaintPriority = -0x8000;
constexpr TRenderInterface::SYSRESOURCES kShaderParent = static_cast<TRenderInterface::SYSRESOURCES>(7);

} // namespace

// TODO(#53): there are no parts of the HUD yet.
void jpog::UpdateHintMessage()
{
}

void jpog::UpdateHUDComponents()
{
}

void jpog::UpdateContextButtonLabels()
{
}

AToolbarHudElement* jpog::CreateToolbar()
{
	return nullptr;
}

void jpog::DeleteToolbar(AToolbarHudElement*)
{
}

void jpog::SetPointerVisible(bool isVisible)
{
	AGUISystem::GetGUISystem()->GetScreen()->SetPointerVisible(isVisible);
}

PGUIDialog* jpog::GetSkuDialog(const char* name)
{
	return AGUISystem::GetGUISystem()->GetSkuDialog(name);
}

AGameDialog* jpog::GetCachedGameDialog(const TClass* dialogClass)
{
	return AGUISystem::GetGUISystem()->GetCachedGameDialog(dialogClass);
}

void jpog::ActivateDialog(AGameDialog* dialog)
{
	AGUISystem::GetGUISystem()->ActivateDialog(dialog, dialog->GetLocation());
}

void jpog::DeactivateDialog(AGameDialog* dialog)
{
	AGUISystem::GetGUISystem()->DeactivateDialog(dialog);
}

ADialogFieldManager* jpog::GetDialogFieldManager()
{
	return AGUISystem::GetGUISystem()->GetDialogFieldManager();
}

TGUIInterface* jpog::GetGUIInterface()
{
	return AGUISystem::GetGUISystem()->GetGUIInterface().Get();
}

void jpog::AddDialog(TGUIWidget* dialog)
{
	AGUISystem::GetGUISystem()->AddDialog(dialog);
}

void jpog::RemoveDialog(TGUIWidget* dialog)
{
	AGUISystem::GetGUISystem()->RemoveDialog(dialog);
}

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

TGUIScreen* AGUISystem::GetScreen() const
{
	return m_pScreen;
}

TScene* AGUISystem::GetScene(int index) const
{
	return m_apScenes[index];
}

TSpriteShader* AGUISystem::GetSpriteShader() const
{
	return m_pSpriteShader;
}

void AGUISystem::AddDialog(TGUIWidget* dialog)
{
	m_pScreen->AddWidget(dialog, false);
}

void AGUISystem::RemoveDialog(TGUIWidget* dialog)
{
	m_pScreen->ReleaseFocus(dialog);
	m_pScreen->RemoveWidget(dialog);
}

// TODO(#53): the original asks the screen first while the pointer is over the toolbar.
bool AGUISystem::NotifyInputEvent(TInputInterface::InputEvent* event, AInputMap* map)
{
	ARootStateController* controller = g_oTheApp.GetRootTask()->GetRootStateController();
	if (m_pScreen->GetInputManager() == static_cast<TGUIInputManager*>(m_pScreen))
		return controller->ProcessInput(event, map) || m_pScreen->NotifyInputEvent(event);
	return m_pScreen->NotifyInputEvent(event) || controller->ProcessInput(event, map);
}

// TODO(#53): the original also draws its fades to and from black.
bool TSTDCALL AGUISystem::OnScreenPaint(AGUISystem* system, TGUIScreen*, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase != TGUIScreenPaintEvent::PHASE_BEGIN)
		return true;
	system->m_pPicture->Render();
	if (AMoviePlayer* player = g_oTheApp.GetRootTask()->GetMoviePlayer())
		player->Render();
	return true;
}

bool TSTDCALL AGUISystem::OnFocusChange(AGUISystem*, TGUIScreen*, TGUIFocusChangeEvent*)
{
	return true;
}

bool TSTDCALL AGUISystem::OnErrorEvent(AGUISystem*, TGUIInterface*, TGUIInterface::RuntimeError*)
{
	return true;
}

bool AGUISystem::OnCreate()
{
	const TManagedPtr<TRenderInterface> renderer = g_oTheApp.GetRootTask()->GetRenderInterface();
	m_pRootResource = renderer->CreateResource(&TNullResource::m_sClass, nullptr, nullptr);
	m_pSpriteShader = static_cast<TSpriteShader*>(renderer->CreateResource(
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
	m_pSoundFactory = new AGUITempSoundFactory();
	m_pAudioContext = new AGUITempAudioContext();
	m_pTextureFactory->SetTextureRoot(TCString("data/gui/textures"));
	m_pInterface->SetSoundFactory(m_pSoundFactory);
	CreateScreen();
	for (int i = 0; i < SCENE_COUNT; i++)
		CreateScene(i);
	m_pPicture = std::make_unique<AGUIMatLibPicture>();
	m_pPicture->Create(m_pSpriteShader);
	// TODO(#53): AGUIInputContext (the context buttons) and AGUIMenu.
	LoadMain();
	return true;
}

// The GUI is laid out for at most 800x600; the display context scales it to the viewport.
void AGUISystem::CreateScreen()
{
	const TManagedPtr<TRenderInterface> renderer = g_oTheApp.GetRootTask()->GetRenderInterface();
	const TRenderInterface::DisplayParams* params = renderer->GetCurrentDisplayParams();
	m_pScreen = new TGUIScreen();
	m_pScreen->SetSize(std::min(static_cast<int>(params->uiWidth), kMaxScreenWidth),
	                   std::min(static_cast<int>(params->uiHeight), kMaxScreenHeight));
	m_pScreen->SetDisplayContext(m_pDisplayContext);
	m_pScreen->SetAudioContext(m_pAudioContext);
	m_pScreen->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	m_oFocusListener.Connect(m_pScreen->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	m_oPaintListener.Connect(m_pScreen->GetPaintEmitter(), this, OnScreenPaint, kPaintPriority);
	m_pInterface->AddScreenInstance(m_pScreen);
}

void AGUISystem::CreateScene(int index)
{
	const TManagedPtr<TRenderInterface> renderer = g_oTheApp.GetRootTask()->GetRenderInterface();
	const TRenderInterface::DisplayParams* params = renderer->GetCurrentDisplayParams();
	TCString name;
	name.Format("Scene%d", index);
	auto* scene =
	    static_cast<TScene*>(renderer->CreateResource(&TScene::m_sClass, static_cast<const char*>(name), nullptr));
	m_apScenes[index] = scene;
	scene->Create();

	TViewport* viewport = scene->CreateViewport("GUIViewport", nullptr, true);
	viewport->SetX(0.0f);
	viewport->SetY(0.0f);
	viewport->SetWidth(static_cast<float>(static_cast<int>(params->uiWidth)));
	viewport->SetHeight(static_cast<float>(static_cast<int>(params->uiHeight)));
	viewport->SetMinZ(0.0f);
	viewport->SetMaxZ(1.0f);
	viewport->SetBackgroundColour(0x96, 0, 0, 0xFF);
	viewport->AllowBackgroundClear(false);
	viewport->AllowDepthClear(true);

	auto* painter = static_cast<PGUITRRenderObject*>(
	    renderer->CreateResource(TClass::Find("PGUITRRenderObject", nullptr), "ScreenSet1", viewport));
	painter->Create(index);
	painter->SetViewport(viewport);
	painter->SetScreen(m_pScreen);
}

PGUIDialog* AGUISystem::GetSkuDialog(const char* name)
{
	TCStringPool* pool = TSystem::GetCStringPool();
	TCString skuName(name);
	skuName += "_WIN";
	TGUIWidget* dialog = nullptr;
	if (const TPCString pooledName = pool->GetOptional(skuName); !pooledName->IsEmpty())
		dialog = m_pInterface->FindTopLevelInstance(pooledName, 0);
	if (dialog == nullptr)
		dialog = m_pInterface->FindTopLevelInstance(pool->Get(name), 0);
	return dialog != nullptr && dialog->IsA(PGUIDialog::m_sClass) ? static_cast<PGUIDialog*>(dialog) : nullptr;
}

void AGUISystem::LoadMain()
{
	if (*TSystem::GetLocale()->GetCurrentLocaleInfo()->GetName() == "Japanese")
	{
		const TManagedPtr<TRenderInterface> renderer = g_oTheApp.GetRootTask()->GetRenderInterface();
		m_pInterface->LoadDefinitionFile(TCString("data/gui/japanese.gui"));
		renderer->GetMaterialLibraryManager()->LoadMaterialLibrary("data/matlibs/gui_japanese.tml");
	}
	m_pInterface->LoadDefinitionFile(TCString("data/gui/main.gui"));
	g_oTheApp.GetRootTask()->LoadMaterialLibrary(0);
	// TODO(#53): the rest of SetupGUIMenus.
	const TPCString pointer = TSystem::GetCStringPool()->Get("cursor_default");
	m_pScreen->SetPointerImage(m_pInterface->FindTextureSection(pointer), 0, 0);
	TGUIMemory::ms_bAllocUsePile = false;
}

bool AGUISystem::OnUpdate(float)
{
	m_pDisplayContext->SetCurrentTime(GetScheduler()->GetTotalTime());
	m_pScreen->InvalidateWidgetUnderPointer();
	const ARootState& state = g_oTheApp.GetRootTask()->GetRootStateController()->GetCurrentGameState();
	const TCString& picture = state.GetHUDState().GetBackgroundMatLib();
	if (m_pPicture->GetFileName() != picture)
	{
		m_pPicture->SetFile(picture.GetString(0));
		if (!picture.IsEmpty())
			m_pPicture->Cache();
	}
	return true;
}

// Not called when the game exits: the scheduler then only deletes the tasks under Update3.
void AGUISystem::OnDestroy()
{
	m_pPicture.reset();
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

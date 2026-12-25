#include "game/AGUISystem.h"

#include "game/ADialogFieldManager.h"
#include "game/AGUIInputContext.h"
#include "game/AGUIMatLibPicture.h"
#include "game/AGUIMenu.h"
#include "game/AGUITempAudioContext.h"
#include "game/AGUITempSoundFactory.h"
#include "game/AGUITextureFactory.h"
#include "game/AGameDialog.h"
#include "game/AHelpMessageHudElement.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/AStartMenuState.h"
#include "game/AToolbarHudElement.h"
#include "game/AUnit.h"
#include "game/AUnitBuildingDialog.h"
#include "game/AUnitDialog.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIMenuDialog.h"
#include "pguirenderer/PGUITRDisplayContext.h"
#include "pguirenderer/PGUITRFontFactory.h"
#include "pguirenderer/PGUITRRenderObject.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIMemory.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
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
constexpr float kDialogUpdateInterval = 0.2f;
constexpr int kFirstContextDoodad = 0x10009;
constexpr int kHudGap = 12;
constexpr int kStatusGap = 40;
constexpr int kMenuMarginTop = 48;
constexpr int kMenuGap = 8;

float GetTime()
{
	return jpog::GetGameKernel()->GetScheduler()->GetTotalTime();
}

ARootState& GetCurrentState()
{
	return ARootStateController::GetRootStateController()->GetCurrentGameState();
}

void LayOut(TGUIWidget& widget)
{
	widget.Layout(-1, -1);
	widget.Pack();
}

// Where something begins that is in the middle of `space`, or at its start if it doesn't fit.
int Centre(int space, int size)
{
	return std::max((space - size) / 2, 0);
}

TScene* CreateScene(int index, TGUIScreen* screen)
{
	TRenderInterface* renderer = jpog::GetRenderInterface();
	const TRenderInterface::DisplayParams* params = renderer->GetCurrentDisplayParams();
	TCString name;
	name.Format("Scene%d", index);
	auto* scene =
	    static_cast<TScene*>(renderer->CreateResource(&TScene::m_sClass, static_cast<const char*>(name), nullptr));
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
	painter->SetScreen(screen);
	return scene;
}

void PlaceDialog(PGUIDialog& dialog, AGUISystem::DialogLocation location, const TGUIScreen& screen)
{
	const int screenWidth = screen.GetWidth() - (AGUISystem::SCREEN_MARGIN_LEFT + AGUISystem::SCREEN_MARGIN_RIGHT);
	const int screenHeight = screen.GetHeight() - (AGUISystem::SCREEN_MARGIN_TOP + AGUISystem::SCREEN_MARGIN_BOTTOM);
	const int dialogHeight = screen.GetHeight() - (AGUISystem::DIALOG_MARGIN_TOP + AGUISystem::DIALOG_MARGIN_BOTTOM);
	TGUIRectangle place;
	switch (location)
	{
	case AGUISystem::DIALOG_LARGE:
		place.iWidth = std::min(screenWidth, 544);
		place.iHeight = std::min(screenHeight, 408);
		place.iX = AGUISystem::SCREEN_MARGIN_LEFT + Centre(screenWidth, place.iWidth);
		place.iY = AGUISystem::SCREEN_MARGIN_TOP + Centre(screenHeight, place.iHeight);
		break;
	case AGUISystem::DIALOG_CENTER:
		place.iWidth = std::min(screenWidth, 544);
		place.iHeight = std::min(dialogHeight, 295);
		place.iX = AGUISystem::SCREEN_MARGIN_LEFT + Centre(screenWidth, place.iWidth);
		place.iY = AGUISystem::DIALOG_MARGIN_TOP + Centre(dialogHeight, place.iHeight);
		break;
	case AGUISystem::DIALOG_RIGHT:
		place.iWidth = std::min(screenWidth, 272);
		place.iHeight = std::min(dialogHeight, 295);
		place.iX = screen.GetWidth() - (AGUISystem::SCREEN_MARGIN_RIGHT + place.iWidth);
		place.iY = AGUISystem::DIALOG_MARGIN_TOP + Centre(dialogHeight, place.iHeight);
		break;
	case AGUISystem::DIALOG_POPUP:
		LayOut(dialog);
		dialog.SetPositionCenter();
		return;
	case AGUISystem::DIALOG_SCREEN:
		place.iWidth = std::min(screen.GetWidth(), 640);
		place.iHeight = std::min(screen.GetHeight(), 480);
		place.iX = Centre(screen.GetWidth(), place.iWidth);
		place.iY = Centre(screen.GetHeight(), place.iHeight);
		break;
	default:
		return;
	}
	dialog.SetPosition(place.iX, place.iY);
	dialog.SetFixedSize(place.iWidth, place.iHeight);
	LayOut(dialog);
}

} // namespace

// The original has no length for it: it ends with the next picture.
void jpog::HudFade::Start(State state)
{
	m_eState = state;
	m_fStart = GetTime();
	m_fEnd = GetTime();
}

int AGUISystem::SCREEN_MARGIN_RIGHT = 0;
int AGUISystem::SCREEN_MARGIN_LEFT = 0;
int AGUISystem::SCREEN_MARGIN_BOTTOM = 0;
int AGUISystem::SCREEN_MARGIN_TOP = 0;
int AGUISystem::DIALOG_MARGIN_LEFT = AGUISystem::SCREEN_MARGIN_LEFT;
int AGUISystem::DIALOG_MARGIN_RIGHT = AGUISystem::SCREEN_MARGIN_RIGHT;
int AGUISystem::DIALOG_MARGIN_TOP = AGUISystem::SCREEN_MARGIN_TOP;
int AGUISystem::DIALOG_MARGIN_BOTTOM = AGUISystem::SCREEN_MARGIN_BOTTOM;

TClass AGUISystem::m_sClass("AGUISystem", &TTask::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                            DeinitialiseStatic, 0x10000);

AGUISystem::AGUISystem()
    : m_pInterface(static_cast<TGUIInterface*>(TClass::Find("TGUIInterface", nullptr)->CreateObject()))
{
	TCStringPool* pool = TSystem::GetCStringPool();
	m_asMenus[MENU_PARK_MANAGER] = pool->Get("ParkManager");
	m_asMenus[MENU_START] = pool->Get("Start");
	m_pInterface->SetKernelInterface(jpog::GetGameKernel());
	m_pTextureFactory = new AGUITextureFactory();
	m_pFontFactory = new PGUITRFontFactory();
	m_pInterface->SetTextureFactory(m_pTextureFactory);
	m_pInterface->SetFontFactory(m_pFontFactory);
	m_oErrorListener.Connect(m_pInterface->GetErrorEmitter(), this, OnErrorEvent, 0);
}

AGUISystem::~AGUISystem()
{
	for (TScene*& scene : m_apScenes)
	{
		if (scene != nullptr)
			jpog::GetRenderInterface()->DestroyResource(scene);
		scene = nullptr;
	}
}

TClass& AGUISystem::GetClass() const
{
	return m_sClass;
}

AGUISystem* TSTDCALL AGUISystem::GetGUISystem()
{
	return jpog::GetGameGUISystem();
}

TManagedPtr<TGUIInterface> AGUISystem::GetTGUIInterface() const
{
	return m_pInterface;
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

AGUIInputContext* AGUISystem::GetInputContext() const
{
	return m_pInputContext.get();
}

TGUIScreen* AGUISystem::GetScreen() const
{
	return m_pScreen;
}

TSpriteShader* AGUISystem::GetShader()
{
	return m_pSpriteShader;
}

ADialogFieldManager* AGUISystem::GetDialogFieldManager() const
{
	return m_pFieldManager.get();
}

TScene* AGUISystem::GetScene(int index)
{
	return m_apScenes[index];
}

void AGUISystem::SetDialogMarginLeft(int margin)
{
	DIALOG_MARGIN_LEFT = margin;
}

void AGUISystem::SetDialogMarginRight(int margin)
{
	DIALOG_MARGIN_RIGHT = margin;
}

void AGUISystem::SetDialogMarginTop(int margin)
{
	DIALOG_MARGIN_TOP = margin;
}

void AGUISystem::SetDialogMarginBottom(int margin)
{
	DIALOG_MARGIN_BOTTOM = margin;
}

bool AGUISystem::OnCreate()
{
	m_pFieldManager = std::make_unique<ADialogFieldManager>();
	const TManagedPtr<TRenderInterface> renderer(jpog::GetRenderInterface());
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
	m_pInputContext = std::make_unique<AGUIInputContext>();
	m_pTextureFactory->SetTextureRoot(TCString("data/gui/textures"));
	m_pInterface->SetSoundFactory(m_pSoundFactory);
	// The GUI is laid out for at most 800x600; the display context scales it to the viewport.
	const TRenderInterface::DisplayParams* params = renderer->GetCurrentDisplayParams();
	m_pScreen = new TGUIScreen();
	m_pScreen->SetSize(std::min(static_cast<int>(params->uiWidth), kMaxScreenWidth),
	                   std::min(static_cast<int>(params->uiHeight), kMaxScreenHeight));
	m_pScreen->SetDisplayContext(m_pDisplayContext);
	m_pScreen->SetAudioContext(m_pAudioContext);
	m_pScreen->SetInputContext(m_pInputContext.get());
	m_pScreen->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	m_oFocusListener.Connect(m_pScreen->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	m_oPaintListener.Connect(m_pScreen->GetPaintEmitter(), this, OnScreenPaint, kPaintPriority);
	m_pInputContext->SetScreen(m_pScreen);
	m_pInterface->AddScreenInstance(m_pScreen);
	m_pMenu = std::make_unique<AGUIMenu>();
	m_pMenu->SetInterface(m_pInterface.Get());
	m_pMenu->SetScreen(m_pScreen);
	for (int i = 0; i < SCENE_COUNT; i++)
		m_apScenes[i] = CreateScene(i, m_pScreen);
	m_pPicture = std::make_unique<AGUIMatLibPicture>();
	m_pPicture->Create(m_pSpriteShader);
	LoadMain();
	return true;
}

void AGUISystem::LoadMain()
{
	if (*TSystem::GetLocale()->GetCurrentLocaleInfo()->GetName() == "Japanese")
	{
		TRenderInterface* renderer = jpog::GetRenderInterface();
		m_pInterface->LoadDefinitionFile(TCString("data/gui/japanese.gui"));
		renderer->GetMaterialLibraryManager()->LoadMaterialLibrary("data/matlibs/gui_japanese.tml");
	}
	m_pTextureFactory->ResolveMaterials();
	m_pInterface->LoadDefinitionFile(TCString("data/gui/main.gui"));
	jpog::LoadMaterialLibrary(0);
	SetupGUIMenus();
	TGUIMemory::ms_bAllocUsePile = false;
}

void AGUISystem::SetupGUIMenus()
{
	m_pListMenuStyle = m_pMenu->CreateMenuStyleGroup("CurrentItem", "CurrentItemSelected", "NextItem", nullptr,
	                                                 "CurrentMenu", "NextMenuTemplate");
	m_pDiscMenuStyle = m_pMenu->CreateMenuStyleGroup("CurrentDiscItem", "CurrentDiscItemSelected", "NextItem", nullptr,
	                                                 "CurrentDiscMenu", nullptr);
	m_pDiscMenuStyleNoIcon = m_pMenu->CreateMenuStyleGroup("CurrentDiscItemNoIcon", "CurrentDiscItemNoIconSelected",
	                                                       "NextItem", nullptr, "CurrentDiscMenu", nullptr);
	for (const char* file : {"Data/GUI/StrtMenu.ini", "Data/GUI/MngrMenu.ini", "Data/GUI/BldMenu.ini"})
		m_pMenu->Load(file, m_pDiscMenuStyle, m_pDiscMenuStyleNoIcon);
	m_pInputContext->Create();
	m_pScreen->SetPointerImage(m_pInterface->FindTextureSection(TSystem::GetCStringPool()->Get("cursor_default")), 0,
	                           0);
	m_pScreen->SetPointerSpeed(1.0f); // the original writes these two members inline
	m_pScreen->SetPointerVisible(false);

	m_pBackDialog = GetSkuDialog("BackHUD");
	m_pScreen->AddWidget(m_pBackDialog, false);
	LayOut(*m_pBackDialog);
	m_pBackDialog->SetPosition(SCREEN_MARGIN_LEFT + kHudGap,
	                           m_pScreen->GetHeight() - m_pBackDialog->GetHeight() - kHudGap - SCREEN_MARGIN_BOTTOM);
	m_pBackDialog->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pBackDialog->SetState(TGUIWidget::STATE_ENABLED, true);

	m_pContextDialog = GetSkuDialog("ContextButtonHUD");
	m_pScreen->AddWidget(m_pContextDialog, false);
	LayOut(*m_pContextDialog);
	m_pContextDialog->SetPosition(SCREEN_MARGIN_LEFT,
	                              m_pScreen->GetHeight() - SCREEN_MARGIN_BOTTOM - m_pContextDialog->GetHeight());
	m_pContextDialog->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pContextDialog->SetState(TGUIWidget::STATE_ENABLED, true);
	for (int i = 0; i < CONTEXT_BUTTONS; ++i)
	{
		TCString name;
		name.Format("CONTEXT%d", i + 1);
		m_apContextLabels[i] = m_pContextDialog->FindNamedChild(name.GetString(0));
		name.Format("CONTEXTICON%d", i + 1);
		m_apContextIcons[i] = m_pContextDialog->FindNamedChild(name.GetString(0));
	}
	for (int i = 0; i < CONTEXT_BUTTONS; ++i)
		m_pInputContext->SetContextButton(i, kFirstContextDoodad + i, m_apContextLabels[i], 0);

	m_pErrorDialog = GetSkuDialog("ErrorMessageHUD");
	m_pScreen->AddWidget(m_pErrorDialog, false);
	LayOut(*m_pErrorDialog);
	m_pErrorDialog->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pErrorDialog->SetState(TGUIWidget::STATE_ENABLED, false);
	m_pErrorText = m_pErrorDialog->FindNamedChild("Message");

	m_pStatusDialog = GetSkuDialog("LoadStatusDialog");
	m_pScreen->AddWidget(m_pStatusDialog, false);
	LayOut(*m_pStatusDialog);
	m_pStatusDialog->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pStatusDialog->SetState(TGUIWidget::STATE_ENABLED, false);
	m_pStatusDialog->SetPosition((m_pScreen->GetWidth() - m_pStatusDialog->GetWidth()) / 2,
	                             m_pScreen->GetHeight() - m_pStatusDialog->GetHeight() - kStatusGap -
	                                 SCREEN_MARGIN_BOTTOM);
	m_pStatusText = m_pStatusDialog->FindNamedChild("Message");

	m_pMenu->SetScreenMarginLeft(DIALOG_MARGIN_LEFT);
	m_pMenu->SetScreenMarginRight(DIALOG_MARGIN_RIGHT);
	m_pMenu->SetScreenMarginTop(DIALOG_MARGIN_TOP + kMenuMarginTop);
	m_pMenu->SetScreenMarginBottom(m_pScreen->GetHeight() - m_pBackDialog->GetYPos() + kMenuGap);
	AUnit::InitialiseAllToshiStatics();
	AStartMenuState::GenerateDebugMenu();
}

AGUIMenu* AGUISystem::GetMenu()
{
	return m_pMenu.get();
}

AGUIMenuItem* AGUISystem::GetMenu(Menu menu)
{
	return m_pMenu->FindItemByCommand(m_asMenus[menu], false);
}

AGUIMenuItem* AGUISystem::FindMenu(Menu menu)
{
	return m_pMenu->FindItemByCommand(m_asMenus[menu], false);
}

bool AGUISystem::ActivateMenu(AGUIMenuItem* menu, int x, int y)
{
	return m_pMenu->InvokeMenu(menu, x, y);
}

AGUIMenuItem* AGUISystem::DeactivateMenu()
{
	m_pScreen->ReleaseFocus(m_pMenu->GetCurrentMenu());
	m_pMenu->CancelMenu();
	return static_cast<AGUIMenuItem*>(m_pMenu->GetSelectedItem());
}

PGUIMenuTreeItemStyle* AGUISystem::GetListMenuStyle()
{
	return m_pListMenuStyle;
}

PGUIMenuTreeItemStyle* AGUISystem::GetDiscMenuStyle()
{
	return m_pDiscMenuStyle;
}

PGUIMenuTreeItemStyle* AGUISystem::GetDiscMenuStyleNoIcon()
{
	return m_pDiscMenuStyleNoIcon;
}

TGUIWidget* AGUISystem::GetContextMenu()
{
	return m_pContextDialog;
}

void AGUISystem::RefreshHints()
{
	m_pMenu->RefreshHints();
}

void AGUISystem::SetHUDVisible(bool isVisible)
{
	if (!isVisible)
	{
		if (m_bHUDVisible)
			m_oFade.Start(jpog::HudFade::FADE_OUT);
		return;
	}
	if (m_oFade.m_eState == jpog::HudFade::FADE_IN)
		return;
	m_bHUDVisible = true;
	m_oFade.Start(jpog::HudFade::FADE_IN);
	UpdateHUDComponents();
}

bool AGUISystem::IsHUDVisible() const
{
	return m_bHUDVisible && m_oFade.m_eState != jpog::HudFade::FADE_OUT;
}

void AGUISystem::AddHudElement(AHudElement* element)
{
	m_oHudElements.InsertTail(element);
	element->SetHudVisibility(m_bHUDVisible ? GetCurrentState().GetHUDState().GetHUD() : AGUIGameHUD::HUD_NONE);
}

void AGUISystem::RemoveHudElement(AHudElement* element)
{
	m_oHudElements.Remove(element);
}

AHudElement* AGUISystem::FindHudElement(const TClass* elementClass)
{
	for (AHudElement* element = m_oHudElements.Begin(); element != m_oHudElements.End(); element = element->Next())
	{
		if (element->IsA(*elementClass))
			return element;
	}
	return nullptr;
}

void AGUISystem::PositionHudElement(AHudElement* element, BetweenPosition position, int gap, const TGUIRectangle& first,
                                    const TGUIRectangle& second)
{
	TGUIRectangle place;
	element->GetRectangle(place);
	if (position == BETWEEN_HORIZONTALLY)
	{
		const int end = first.iX + first.iWidth;
		element->SetPosition(end + gap, place.iY);
		element->SetFixedSize(second.iX - 2 * gap - end, place.iHeight);
	}
	else if (position == BETWEEN_VERTICALLY)
	{
		const int end = first.iY + first.iHeight;
		element->SetPosition(place.iX, end + gap);
		element->SetFixedSize(place.iWidth, second.iY - 2 * gap - end);
	}
}

void AGUISystem::PositionHudElement(AHudElement* element, RelativePosition position, int gap,
                                    const TGUIRectangle& other)
{
	TGUIRectangle place;
	element->GetRectangle(place);
	switch (position)
	{
	case RELATIVE_LEFT:
		element->SetPosition(other.iX - gap - place.iWidth, place.iY);
		break;
	case RELATIVE_RIGHT:
		element->SetPosition(other.iX + other.iWidth + gap, place.iY);
		break;
	case RELATIVE_ABOVE:
		element->SetPosition(place.iX, other.iY - gap - place.iHeight);
		break;
	case RELATIVE_BELOW:
		element->SetPosition(place.iX, other.iY + other.iHeight + gap);
		break;
	}
}

void AGUISystem::PositionHudElement(AHudElement* element, AbsolutePosition position)
{
	TGUIRectangle place;
	element->GetRectangle(place);
	const int right = m_pScreen->GetWidth() - SCREEN_MARGIN_RIGHT - place.iWidth;
	const int bottom = m_pScreen->GetHeight() - SCREEN_MARGIN_BOTTOM - place.iHeight;
	switch (position)
	{
	case ABSOLUTE_TOP_LEFT:
		element->SetPosition(SCREEN_MARGIN_LEFT, SCREEN_MARGIN_TOP);
		break;
	case ABSOLUTE_TOP_RIGHT:
		element->SetPosition(right, SCREEN_MARGIN_TOP);
		break;
	case ABSOLUTE_BOTTOM_LEFT:
		element->SetPosition(SCREEN_MARGIN_LEFT, bottom);
		break;
	case ABSOLUTE_BOTTOM_RIGHT:
		element->SetPosition(right, bottom);
		break;
	}
}

TGUIWidget* AGUISystem::GetHUDDialog(AGUIGameHUD::HUDComponents component)
{
	if (component == HUD_BACK)
		return m_pBackDialog;
	return component == HUD_ERROR_MESSAGE ? m_pErrorDialog : nullptr;
}

void AGUISystem::UpdateHUDComponents()
{
	if (m_pErrorDialog == nullptr)
		return;
	const AGUIGameHUD::HUDComponents components =
	    m_bHUDVisible ? GetCurrentState().GetHUDState().GetHUD() : AGUIGameHUD::HUD_NONE;
	m_pErrorDialog->SetState(TGUIWidget::STATE_VISIBLE, (components & HUD_ERROR_MESSAGE) != 0);
	for (AHudElement* element = m_oHudElements.Begin(); element != m_oHudElements.End();)
	{
		AHudElement* next = element->Next();
		element->SetHudVisibility(components);
		element = next;
	}
}

void AGUISystem::UpdateHintMessageText(const TLString& text)
{
	if (AHudElement* element = FindHudElement(&AHelpMessageHudElement::m_sClass))
		static_cast<AHelpMessageHudElement*>(element)->SetText(text);
}

// The hint, and the message in the middle.
void AGUISystem::UpdateHintMessage()
{
	if (m_pStatusDialog == nullptr)
		return;
	AGUIGameHUD& hud = GetCurrentState().GetHUDState();
	if (!m_bHintLocked)
		UpdateHintMessageText(hud.GetHintMessage());
	const TLString& status = jpog::HudView{hud}.GetStatusMessage();
	if (status.GetLocalisedString().IsEmpty())
	{
		m_pStatusDialog->SetState(TGUIWidget::STATE_VISIBLE, false);
		return;
	}
	m_pStatusText->SetParameter(0, status);
	LayOut(*m_pStatusDialog);
	m_pStatusDialog->SetPosition((m_pScreen->GetWidth() - m_pStatusDialog->GetWidth()) / 2, m_pStatusDialog->GetYPos());
	m_pStatusDialog->SetState(TGUIWidget::STATE_VISIBLE, true);
}

void AGUISystem::UpdateContextButtonLabels()
{
	m_pInputContext->UpdateStatusDisplay();
}

void AGUISystem::LockHintMessage()
{
	UpdateHintMessageText(GetCurrentState().GetHUDState().GetHintMessage());
	m_bHintLocked = true;
}

void AGUISystem::LockHintMessage(const TLString& text)
{
	m_bHintLocked = true;
	UpdateHintMessageText(text);
}

void AGUISystem::UnlockHintMessage()
{
	m_bHintLocked = false;
	UpdateHintMessageText(TLString());
}

void AGUISystem::SetFeatureNAMessage(const TWString& feature)
{
	if (m_pErrorDialog == nullptr)
		return;
	TWString text;
	text = TWString("This Feature Is Not Available [");
	text.Concat(feature, -1);
	text.Concat(TWString("]"), -1);
	m_pErrorText->SetParameter(0, TSystem::GetLocale()->GetTemporary(text));
	LayOut(*m_pErrorDialog);
	m_pErrorDialog->SetPositionCenter();
}

// Enables the menus' items with the feature's name, or the first of them.
bool TSTDCALL AGUISystem::OnFeatureChange(AGUISystem* system, AFeatureInfo*, AFeatureInfo::FeatureChangeEvent* event)
{
	AGUIMenu* menu = system->GetMenu();
	auto* root = static_cast<AGUIMenuItem*>(menu->GetRootItem());
	AGUIMenuItem* item = root != nullptr ? root->FindChildItem(event->m_sName, true) : nullptr;
	if (item == nullptr)
		return true;
	const bool isUsable =
	    (event->m_uiFlags & (AFeatureInfo::FEATURE_NOT_ALLOWED | AFeatureInfo::FEATURE_NOT_AVAILABLE)) == 0;
	item->SetState(TGUIWidget::STATE_ENABLED, isUsable);
	menu->PropagateState(TGUIWidget::STATE_ENABLED, root);
	if (menu->IsInvoked())
		menu->UpdateMenu(nullptr);
	return true;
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

void AGUISystem::AddDialog(TGUIWidget* dialog)
{
	dialog->SetState(TGUIWidget::STATE_VISIBLE, true);
	m_pScreen->AddWidgetBefore(dialog, m_pBackDialog);
}

void AGUISystem::RemoveDialog(TGUIWidget* dialog)
{
	m_pScreen->ReleaseFocus(dialog);
	m_pScreen->RemoveWidget(dialog);
}

bool AGUISystem::ActivateDialog(AGameDialog* dialog, DialogLocation location)
{
	if (dialog->List() == &m_oDialogs)
		return true;
	PushDialog(location);
	PGUIDialog& widget = *dialog->GetGUIDialog();
	if (widget.GetParentWidget() != nullptr)
		return false;
	AddDialog(&widget);
	PlaceDialog(widget, location, *m_pScreen);
	// A panel below the dialog, at its right edge.
	if (TGUIWidget* panel = widget.FindNamedChild("ExtraPanel"))
	{
		panel->SetPosition(panel->GetXPos(), widget.GetHeight() + 4);
		panel->SetPosition(widget.GetWidth() - panel->GetWidth(), panel->GetYPos());
	}
	m_oDialogs.InsertTail(dialog);
	dialog->OnActivate();
	return true;
}

bool AGUISystem::DeactivateDialog(AGameDialog* dialog)
{
	if (dialog->List() != &m_oDialogs)
		return true;
	m_oDialogs.Remove(dialog);
	PopDialog();
	if (dialog->GetGUIDialog()->GetParentWidget() == nullptr)
		return false;
	dialog->OnDeactivate();
	RemoveDialog(dialog->GetGUIDialog());
	return true;
}

void AGUISystem::PushDialog(DialogLocation location)
{
	if (m_oDialogs.IsEmpty())
		return;
	AGameDialog* last = m_oDialogs.Last();
	if (location != DIALOG_POPUP || last->GetLocation() == DIALOG_POPUP)
		last->GetGUIDialog()->SetState(TGUIWidget::STATE_VISIBLE, false);
}

void AGUISystem::PopDialog()
{
	if (!m_oDialogs.IsEmpty())
		m_oDialogs.Last()->GetGUIDialog()->SetState(TGUIWidget::STATE_VISIBLE, true);
}

template <class Key> AGameDialog* AGUISystem::AddToCache(DialogCache<Key>& cache, Key key, AGameDialog* dialog)
{
	if (!dialog->Create())
	{
		delete dialog;
		return nullptr;
	}
	cache.Insert(key, dialog);
	return dialog;
}

AGameDialog* AGUISystem::GetCachedGameDialog(const TClass* dialogClass)
{
	if (AGameDialog* const* dialog = m_oGameDialogs.Find(dialogClass))
		return *dialog;
	return AddToCache(m_oGameDialogs, dialogClass, static_cast<AGameDialog*>(dialogClass->CreateObject()));
}

AGameDialog* AGUISystem::GetCachedUnitDialog(AUnitFactoryUnitType* type)
{
	if (AGameDialog* const* dialog = m_oUnitDialogs.Find(type))
		return *dialog;
	return AddToCache<AUnitFactoryUnitType*>(m_oUnitDialogs, type, new AUnitDialog(type, DIALOG_RIGHT));
}

AGameDialog* AGUISystem::GetCachedBuildingDialog(AUnitFactoryUnitType* type)
{
	if (AGameDialog* const* dialog = m_oUnitDialogs.Find(type))
		return *dialog;
	return AddToCache<AUnitFactoryUnitType*>(m_oUnitDialogs, type, new AUnitBuildingDialog(type));
}

template <class Key> void AGUISystem::FlushCache(DialogCache<Key>& cache)
{
	cache.ForEach([](const Key&, AGameDialog* dialog) { delete dialog; });
	cache.Clear();
}

void AGUISystem::FlushDialogCaches()
{
	FlushCache(m_oGameDialogs);
	FlushCache(m_oUnitDialogs);
	m_pMenu->FlushOldDialogs();
}

bool AGUISystem::NotifyInputEvent(TInputInterface::InputEvent* event, AInputMap* map)
{
	ARootStateController* controller = ARootStateController::GetRootStateController();
	if (m_pScreen->GetInputManager() != static_cast<TGUIInputManager*>(m_pScreen))
		return m_pScreen->NotifyInputEvent(event) || controller->ProcessInput(event, map);
	// The toolbar gets it first while the pointer is over it.
	AToolbarHudElement* toolbar = controller->GetToolbarHudElement();
	if (m_pScreen->GetWidgetUnderPointer()->GetWindow() == toolbar->GetWidget() && m_pScreen->NotifyInputEvent(event))
		return true;
	return controller->ProcessInput(event, map) || m_pScreen->NotifyInputEvent(event);
}

bool TSTDCALL AGUISystem::OnErrorEvent(AGUISystem*, TGUIInterface*, TGUIInterface::RuntimeError*)
{
	return true;
}

bool TSTDCALL AGUISystem::OnFocusChange(AGUISystem*, TGUIScreen*, TGUIFocusChangeEvent*)
{
	return true;
}

bool TSTDCALL AGUISystem::OnScreenPaint(AGUISystem* system, TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase == TGUIScreenPaintEvent::PHASE_BEGIN)
	{
		system->m_pPicture->Render();
		jpog::RenderMovie();
		if (system->m_oFade.m_eState == jpog::HudFade::FADE_NONE)
			return true;
		float alpha = static_cast<float>((static_cast<double>(GetTime()) - system->m_oFade.m_fStart) /
		                                 (static_cast<double>(system->m_oFade.m_fEnd) - system->m_oFade.m_fStart));
		TMath::Clip(alpha, 0.0f, 1.0f); // 0/0 at the start becomes 0
		if (system->m_oFade.m_eState == jpog::HudFade::FADE_OUT)
			alpha = 1.0f - alpha;
		screen->GetDisplayContext()->PushModulateColour(
		    TGUIColour(0xFF, 0xFF, 0xFF, static_cast<unsigned char>(alpha * 255.0f)));
	}
	else if (event->m_ePhase == TGUIScreenPaintEvent::PHASE_END && system->m_oFade.m_eState != jpog::HudFade::FADE_NONE)
	{
		if (GetTime() >= system->m_oFade.m_fEnd)
		{
			system->m_bHUDVisible = system->m_oFade.m_eState == jpog::HudFade::FADE_IN;
			system->m_oFade.m_eState = jpog::HudFade::FADE_NONE;
			system->UpdateHUDComponents();
		}
		screen->GetDisplayContext()->PopModulateColour();
	}
	return true;
}

bool AGUISystem::OnUpdate(float deltaTime)
{
	m_pDisplayContext->SetCurrentTime(GetTime());
	const TCString& picture = jpog::HudView{GetCurrentState().GetHUDState()}.GetBackgroundMatLib();
	if (m_pPicture->GetFileName() != picture)
	{
		m_pPicture->SetFile(picture.GetString(0));
		if (!picture.IsEmpty())
			m_pPicture->Cache();
	}
	if (deltaTime > 0.0f)
	{
		// The dialogs get only the time of the last step.
		static float s_fTimeLeft = kDialogUpdateInterval;
		s_fTimeLeft -= deltaTime;
		if (s_fTimeLeft < 0.0f)
		{
			s_fTimeLeft = kDialogUpdateInterval;
			for (AGameDialog* dialog = m_oDialogs.Begin(); dialog != m_oDialogs.End();)
			{
				AGameDialog* next = dialog->Next();
				dialog->OnUpdate(deltaTime);
				dialog = next;
			}
		}
	}
	for (AHudElement* element = m_oHudElements.Begin(); element != m_oHudElements.End();)
	{
		AHudElement* next = element->Next();
		element->Update(deltaTime);
		element = next;
	}
	m_pScreen->InvalidateWidgetUnderPointer();
	return true;
}

void AGUISystem::OnActivate()
{
	m_oFeatureListener.Connect(&jpog::GetFeatureInfo().GetChangeEmitter(), this, OnFeatureChange, 0);
}

void AGUISystem::OnDeactivate()
{
}

// Not called when the game exits: the scheduler then only deletes the tasks under Update3.
void AGUISystem::OnDestroy()
{
	jpog::UnloadMaterialLibrary(0);
	while (!m_oDialogs.IsEmpty())
		DeactivateDialog(m_oDialogs.Last());
	m_oHudElements.DeleteAll();
	m_pPicture.reset();
	m_pMenu.reset();
	// Deletes the texture and font factories too.
	delete m_pDisplayContext;
	m_pDisplayContext = nullptr;
	m_pTextureFactory = nullptr;
	m_pFontFactory = nullptr;
	if (m_pRootResource != nullptr)
		m_pRootResource->DestroyResource();
	m_oErrorListener.Disconnect();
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

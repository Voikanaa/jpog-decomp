#include "game/ABuildPreviewPopup.h"

#include "game/AGUIRenderModel.h"
#include "game/Ground.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSceneObject.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(ABuildPreviewPopup, AGameDialog)

ABuildPreviewPopup::ABuildPreviewPopup()
    : AGameDialog("BuildingInfoPanel", AGUISystem::DIALOG_POPUP, jpog::DEFAULT_DIALOG_HUD)
{
	Initialise();
}

ABuildPreviewPopup::ABuildPreviewPopup(const char* name)
    : AGameDialog(name, AGUISystem::DIALOG_POPUP, jpog::DEFAULT_DIALOG_HUD)
{
	Initialise();
}

ABuildPreviewPopup::~ABuildPreviewPopup()
{
	jpog::RemoveRenderObject(m_pPreviewRenderer);
	delete m_pPreviewRenderer;
	m_pCostLabel->SetParameter(0, TLString());
	m_pCountLabel->SetParameter(0, TLString());
}

void ABuildPreviewPopup::Initialise()
{
	m_pPreviewRenderer = new AGUIRenderModel(true, true);
	jpog::AddRenderObject(m_pPreviewRenderer, 0);
	const Toshi::TLightingNode* parkLights = jpog::GetSceneLights(jpog::LIGHTS_PREVIEW);
	Toshi::TLightingNode* light = m_pPreviewRenderer->GetLight(0);
	light->SetAmbientColour(parkLights->GetAmbientColour());
	light->SetLightDirectionMatrix(parkLights->GetLightDirectionMatrix());
	light->SetLightColourMatrix(parkLights->GetLightColourMatrix());

	Toshi::TCStringPool* strings = TSystem::GetCStringPool();
	m_pPreview = m_pGUIDialog->FindNamedChild(strings->Get("Preview"));
	m_pHelpLabel = m_pGUIDialog->FindNamedChild(strings->Get("Help"));
	m_pCostLabel = m_pGUIDialog->FindNamedChild(strings->Get("Cost"));
	m_pCountLabel = m_pGUIDialog->FindNamedChild(strings->Get("Count"));
	// Texts of their own, which the menu changes.
	Toshi::TLocale* locale = TSystem::GetLocale();
	m_pCostLabel->SetParameter(0, locale->GetVolatile(Toshi::TWString()));
	m_pCountLabel->SetParameter(0, locale->GetVolatile(Toshi::TWString()));
	m_pPreview->AddWidget(m_pPreviewRenderer, 0);
	m_pGUIDialog->SetState(TGUIWidget::STATE_ENABLED, 0u);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
}

bool ABuildPreviewPopup::OnActivate()
{
	return AGameDialog::OnActivate();
}

bool ABuildPreviewPopup::OnDeactivate()
{
	return AGameDialog::OnDeactivate();
}

bool ABuildPreviewPopup::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

TGUIWidget* ABuildPreviewPopup::GetNameLabel()
{
	return m_pNameLabel;
}

TGUIWidget* ABuildPreviewPopup::GetCostLabel()
{
	return m_pCostLabel;
}

TGUIWidget* ABuildPreviewPopup::GetCountLabel()
{
	return m_pCountLabel;
}

TGUIWidget* ABuildPreviewPopup::GetHelpLabel()
{
	return m_pHelpLabel;
}

TGUIWidget* ABuildPreviewPopup::GetFootprint()
{
	return m_pFootprint;
}

AGUIRenderModel* ABuildPreviewPopup::GetPreviewRenderer()
{
	return m_pPreviewRenderer;
}

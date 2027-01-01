#include "game/units/AUnitHatcheryDialog.h"

#include "game/ADNAManager.h"
#include "game/ADialogFields.h"
#include "game/ADinoConstants.h"
#include "game/ADinoInfo.h"
#include "game/ADinoList.h"
#include "game/AGUIRenderModel.h"
#include "game/AGameState.h"
#include "game/AHatcheryComponent.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisibleUnit.h"
#include "game/Ground.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUISliderBar.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSceneObject.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;
using Toshi::TWString;

namespace
{

void TSTDCALL TranslateCategory(const PPropertyValue& value, PPropertyValue& text)
{
	text = TSystem::GetLocale()->Get(ADinoConstants::DinoClassNames[value.GetInteger()]);
}

// The text of a label that only this dialog uses.
TWString& GetLabelText(TGUIWidget& label)
{
	return label.GetParameter(0).GetTLString().GetVolatileString();
}

void SetVisible(TGUIWidget& widget, bool isVisible)
{
	widget.SetState(TGUIWidget::STATE_VISIBLE, isVisible);
}

constexpr float DEGREES = 0.00555555569f; // in radians, times PI

} // namespace

JPOG_DEFINE_CLASS(AUnitHatcheryDialog, AUnitBuildingDialog)

TLString AUnitHatcheryDialog::sm_aoNumberNames[MAX_NUMBER + 1];

AUnitHatcheryDialog::AUnitHatcheryDialog() : AUnitBuildingDialog("AUnitHatcheryDialog")
{
	Toshi::TLocale* locale = TSystem::GetLocale();
	SetUnitType(AUnitManager::GetUnitManager()->GetUnitType("hatchery"));
	for (int i = 0; i <= MAX_NUMBER; ++i)
	{
		TWString text;
		text.Format(TWString("%d").GetString(0), i);
		sm_aoNumberNames[i] = locale->GetTemporary(text);
	}
	m_oFields.InsertTail(new ADialogCycleField("Category", TranslateCategory));
	m_oFields.InsertTail(new ADialogCycleField("Species"));
	m_oFields.InsertTail(new ADialogSliderField("Number", 0.0f, static_cast<float>(MAX_NUMBER), 1.0f, nullptr));
	m_oFields.InsertTail(new ADialogSliderField("Progress", 0.0f, 1.0f, 0.0f, nullptr));
	m_oFields.InsertTail(new ADialogSliderField("DinoRating", 0.0f, 5.0f, 0.5f, nullptr));

	m_pInfoPanel = m_pGUIDialog->FindNamedChild("DinoInfoPanel");
	m_pCostLabel = m_pGUIDialog->FindNamedChild("DinoCost");
	m_pDNALabel = m_pGUIDialog->FindNamedChild("DinoDNA");
	m_pLifespanLabel = m_pGUIDialog->FindNamedChild("DinoLifespan");
	m_pPopulationLabel = m_pGUIDialog->FindNamedChild("DinoPopulation");
	m_pPreview = m_pGUIDialog->FindNamedChild("Preview");
	m_pRating = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("DinoRating"));
	m_pProgress = m_pGUIDialog->FindNamedChild("Progress");
	m_pSpeciesLabel = m_pGUIDialog->FindNamedChild("SpeciesLabel");
	for (TGUIWidget* label : {m_pCostLabel, m_pDNALabel, m_pLifespanLabel, m_pPopulationLabel})
		label->SetParameter(0, locale->GetVolatile(TWString()));

	m_pModel = new AGUIRenderModel(false, true);
	m_pModel->SetViewAngle(Toshi::TMath::PI * DEGREES * 30.0f);
	const Toshi::TLightingNode* parkLights = jpog::GetSceneLights(jpog::LIGHTS_DINOSAURS);
	Toshi::TLightingNode* light = m_pModel->GetLight(0);
	light->SetAmbientColour(parkLights->GetAmbientColour());
	light->SetLightDirectionMatrix(parkLights->GetLightDirectionMatrix());
	light->SetLightColourMatrix(parkLights->GetLightColourMatrix());
	m_pPreview->AddWidget(m_pModel, 0);
	m_oFlushListener.Connect(&AGameState::GetGameController()->GetFlushDinosaurModelsEmitter(), this,
	                         OnFlushDinosaurModelsResponse, 0);
}

AUnitHatcheryDialog::~AUnitHatcheryDialog()
{
	delete m_pModel;
	for (TGUIWidget* label : {m_pCostLabel, m_pDNALabel, m_pLifespanLabel, m_pPopulationLabel})
		label->SetParameter(0, TLString());
}

bool AUnitHatcheryDialog::OnActivate()
{
	AUnitBuildingDialog::OnActivate();
	jpog::AddRenderObject(m_pModel, 0);
	UpdateFields();
	return true;
}

bool AUnitHatcheryDialog::OnDeactivate()
{
	jpog::RemoveRenderObject(m_pModel);
	return AUnitBuildingDialog::OnDeactivate();
}

void AUnitHatcheryDialog::UpdateFields()
{
	constexpr int MIN_DNA = 50;
	AUnitDialog::UpdateFields();
	auto* hatchery = static_cast<AHatcheryComponent*>(
	    static_cast<AVisibleUnit*>(GetAttachedUnit())->GetComponent(AHatcheryComponent::m_sClass));
	hatchery->RefreshDinoType();
	SetVisible(*m_pProgress, hatchery->GetNumberDemanded() != 0);

	const int type = hatchery->GetCurrentDinoType();
	const ADinoInfo* species = type == -1 ? nullptr : AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(type);
	const bool canHatch = species && !species->IsSpecial() && species->GetDNALevel() >= MIN_DNA;
	SetVisible(*m_pSpeciesLabel, canHatch);
	SetVisible(*m_pInfoPanel, canHatch);
	if (!canHatch)
		GetLabelText(*m_pCostLabel) = TWString();
	SetVisible(*m_pModel, canHatch);
	if (!canHatch)
		return;

	GetLabelText(*m_pDNALabel).Format(TWString("%d%%").GetString(0), species->GetDNALevel());
	GetLabelText(*m_pPopulationLabel).Format(TWString("%d").GetString(0), species->GetPopulation());
	ALocale::FormatMoney(species->GetProductionCost(false), GetLabelText(*m_pCostLabel));
	ALocale::FormatTime(species->GetLifeSpan(), GetLabelText(*m_pLifespanLabel));
	m_pRating->SetCurrentValue(static_cast<float>(species->GetWorth()));

	if (species != m_pShownSpecies)
	{
		auto* unitType = const_cast<AUnitFactoryUnitType*>(species->GetUnitTypeInfo());
		if (unitType->GetSubSection("PreviewScene"))
		{
			m_pModel->Clear();
			m_pModel->Load(unitType);
		}
		else
		{
			Toshi::TPCString model;
			unitType->GetUnitAttribute(model, "Model", "Animations");
			m_pModel->SetModel(model->GetString(0), nullptr);
			float radius = 0.0f; // the original leaves it undefined
			unitType->GetUnitAttribute(radius, "CamRadius", "Traits");
			m_pModel->SetViewRadius(radius);
			m_pModel->SetModelOffset(Toshi::TVector3(0.0f, radius * 0.1f + 0.5f, 0.0f));
			m_pModel->SetModelAngle(Toshi::TMath::PI * DEGREES * 45.0f);
		}
	}
	m_pModel->ForceModelUpdate();
	m_pShownSpecies = species;
}

void AUnitHatcheryDialog::TranslateNumber(const PPropertyValue& value, PPropertyValue& text)
{
	constexpr int TEXT_ANY_NUMBER = 0x800; // our name
	const int number = value.GetInteger();
	if (number == -1)
		text = TSystem::GetLocale()->Get(TEXT_ANY_NUMBER);
	else
		text = sm_aoNumberNames[number];
}

bool AUnitHatcheryDialog::OnFlushDinosaurModelsResponse(AUnitHatcheryDialog* dialog, AGameController*,
                                                        AGameController::FlushDinosaurModelsEvent*)
{
	dialog->m_pModel->Clear();
	dialog->m_pShownSpecies = nullptr;
	return true;
}

#include "game/AUnitDinosaurDebugDialog.h"

#include "game/ADefaultState.h"
#include "game/ADrivesEnumeration.h"
#include "game/ARootStateController.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "game/PushButtonListener.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitDinosaurDebugDialog, AUnitDialog)

namespace
{

constexpr unsigned int TRAIT_HEALTH = 0; // what it has at most

AUnitDinosaur& GetDinosaur(const Toshi::TManagedPtr<AUnitProxy>& proxy)
{
	return static_cast<AUnitDinosaur&>(*proxy->GetUnit());
}

float GetMaxHealth(const AUnitDinosaur& dinosaur)
{
	const float health = dinosaur.GetTrait(TRAIT_HEALTH);
	return health > 0.0f ? health : 1.0f;
}

template <class Widget> Widget* Find(const PGUIDialog& dialog, const char* name)
{
	Toshi::TGUIWidget* widget = dialog.FindNamedChild(name);
	return widget && widget->IsA(Widget::m_sClass) ? static_cast<Widget*>(widget) : nullptr;
}

} // namespace

AUnitDinosaurDebugDialog::AUnitDinosaurDebugDialog() : AUnitDialog("AUnitDinosaurDebugDialog", AGUISystem::DIALOG_RIGHT)
{
	m_pHeading = Find<Toshi::TGUIWidget>(*m_pGUIDialog, "Heading");
	m_pHealth = Find<PGUISliderBar>(*m_pGUIDialog, "Health");
	m_pAge = Find<Toshi::TGUIWidget>(*m_pGUIDialog, "Age");
	m_pLength = Find<Toshi::TGUIWidget>(*m_pGUIDialog, "Length");
	m_pEnergy = Find<PGUISliderBar>(*m_pGUIDialog, "Energy");
	m_pHunger = Find<PGUISliderBar>(*m_pGUIDialog, "Hunger");
	m_pThirst = Find<PGUISliderBar>(*m_pGUIDialog, "Thirst");
	m_pWaste = Find<PGUISliderBar>(*m_pGUIDialog, "Waste");
	m_pFatigue = Find<PGUISliderBar>(*m_pGUIDialog, "Fatigue");
	m_pSocialise = Find<PGUISliderBar>(*m_pGUIDialog, "Socialise");
	m_pStress = Find<PGUISliderBar>(*m_pGUIDialog, "Stress");
	m_pActivity = Find<Toshi::TGUIWidget>(*m_pGUIDialog, "Activity");
	for (PGUISliderBar* slider :
	     {m_pHealth, m_pEnergy, m_pHunger, m_pThirst, m_pWaste, m_pFatigue, m_pSocialise, m_pStress})
	{
		slider->SetRange(0.0f, 1.0f);
		slider->SetStepValue(0.05f);
	}

	m_oHealthListener.Connect(m_pHealth->GetValueEmitter(), this, OnHealthValueChange, 0);
	m_oEnergyListener.Connect(m_pEnergy->GetValueEmitter(), this, OnEnergyValueChange, 0);
	m_oHungerListener.Connect(m_pHunger->GetValueEmitter(), this, OnHungerValueChange, 0);
	m_oThirstListener.Connect(m_pThirst->GetValueEmitter(), this, OnThirstValueChange, 0);
	m_oWasteListener.Connect(m_pWaste->GetValueEmitter(), this, OnWasteValueChange, 0);
	m_oFatigueListener.Connect(m_pFatigue->GetValueEmitter(), this, OnFatigueValueChange, 0);
	m_oSocialiseListener.Connect(m_pSocialise->GetValueEmitter(), this, OnSocialiseValueChange, 0);
	m_oStressListener.Connect(m_pStress->GetValueEmitter(), this, OnStressValueChange, 0);
	jpog::ListenToPushButton(m_oDeleteListener, *m_pGUIDialog, "Delete", this, OnDeleteAction);
}

AUnitDinosaurDebugDialog::~AUnitDinosaurDebugDialog() = default;

void AUnitDinosaurDebugDialog::UpdateFields()
{
	const AUnitDinosaur& dinosaur = GetDinosaur(m_pUnit);
	SetSliderField(m_pHealth, dinosaur.GetVar(AActiveUnit::VAR_HEALTH) / GetMaxHealth(dinosaur));
	SetFloatField(m_pAge, static_cast<float>(static_cast<int>(dinosaur.GetAgeInYears())), 0);
	SetFloatField(m_pLength, dinosaur.GetDinosaurSize(), 0);
	SetSliderField(m_pEnergy, dinosaur.GetVar(AActiveUnit::VAR_USABLE_ENERGY));
	SetSliderField(m_pHunger, 1.0f - dinosaur.GetVar(AActiveUnit::VAR_FOOD_ENERGY));
	SetSliderField(m_pThirst, 1.0f - dinosaur.GetVar(AActiveUnit::VAR_WATER));
	SetSliderField(m_pWaste, dinosaur.GetVar(AActiveUnit::VAR_WASTE));
	SetSliderField(m_pFatigue, dinosaur.GetVar(AActiveUnit::VAR_SLEEPYNESS));
	SetSliderField(m_pSocialise, dinosaur.GetVar(AActiveUnit::VAR_SOCIALIZE));
	SetSliderField(m_pStress, dinosaur.GetVar(AActiveUnit::VAR_STRESS));
	SetStringField(m_pActivity, ADrivesEnumeration::GetName(dinosaur.GetCurrentDrive()), 0);
	SetStringField(m_pHeading, dinosaur.GetScreenName().GetLocalisedString(), 0);
}

bool AUnitDinosaurDebugDialog::OnHealthValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar*,
                                                   Toshi::TGUIValueChangeEvent* event)
{
	AUnitDinosaur& dinosaur = GetDinosaur(dialog->m_pUnit);
	dinosaur.SetVar(AActiveUnit::VAR_HEALTH, event->GetFloat() * GetMaxHealth(dinosaur));
	return true;
}

bool AUnitDinosaurDebugDialog::OnEnergyValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar*,
                                                   Toshi::TGUIValueChangeEvent* event)
{
	GetDinosaur(dialog->m_pUnit).SetVar(AActiveUnit::VAR_USABLE_ENERGY, event->GetFloat());
	return true;
}

bool AUnitDinosaurDebugDialog::OnHungerValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar*,
                                                   Toshi::TGUIValueChangeEvent* event)
{
	GetDinosaur(dialog->m_pUnit).SetVar(AActiveUnit::VAR_FOOD_ENERGY, 1.0f - event->GetFloat());
	return true;
}

bool AUnitDinosaurDebugDialog::OnThirstValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar*,
                                                   Toshi::TGUIValueChangeEvent* event)
{
	GetDinosaur(dialog->m_pUnit).SetVar(AActiveUnit::VAR_WATER, 1.0f - event->GetFloat());
	return true;
}

bool AUnitDinosaurDebugDialog::OnWasteValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar*,
                                                  Toshi::TGUIValueChangeEvent* event)
{
	GetDinosaur(dialog->m_pUnit).SetVar(AActiveUnit::VAR_WASTE, event->GetFloat());
	return true;
}

bool AUnitDinosaurDebugDialog::OnFatigueValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar*,
                                                    Toshi::TGUIValueChangeEvent* event)
{
	GetDinosaur(dialog->m_pUnit).SetVar(AActiveUnit::VAR_SLEEPYNESS, event->GetFloat());
	return true;
}

bool AUnitDinosaurDebugDialog::OnSocialiseValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar*,
                                                      Toshi::TGUIValueChangeEvent* event)
{
	GetDinosaur(dialog->m_pUnit).SetVar(AActiveUnit::VAR_SOCIALIZE, event->GetFloat());
	return true;
}

bool AUnitDinosaurDebugDialog::OnStressValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar*,
                                                   Toshi::TGUIValueChangeEvent* event)
{
	GetDinosaur(dialog->m_pUnit).SetVar(AActiveUnit::VAR_STRESS, event->GetFloat());
	return true;
}

bool AUnitDinosaurDebugDialog::OnDeleteAction(AUnitDinosaurDebugDialog* dialog, PGUIPushButton*,
                                              Toshi::TGUIActionEvent*)
{
	AUnitManager::GetUnitManager()->DestroyUnit(dialog->m_pUnit->GetUnit());
	jpog::GetRootStateController().ReturnToState(ADefaultState::m_sClass);
	return true;
}

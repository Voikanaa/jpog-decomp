#include "game/AUnitVaccinationOrderPopup.h"

#include "game/AConstants.h"
#include "game/ALocale.h"
#include "game/AMessagePopupState.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/ARangerControllerList.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AVaccinateServiceTarget.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/WidgetText.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIToggleButton.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AUnitVaccinationOrderPopup, AUnitDialog)

const int AUnitVaccinationOrderPopup::sciNumGuiVaccinesSupported;
const AUnitVaccinationOrderPopup::_AVaccineInfo AUnitVaccinationOrderPopup::scoDefaultVaccineInfo = {DISEASE_FLU};
const Toshi::TCString AUnitVaccinationOrderPopup::scoNotSickTextureName("EMPTY");
const Toshi::TCString AUnitVaccinationOrderPopup::scoSickTextureName("icon_bubble_disease");

namespace
{

constexpr int SOUND_NOT_ALLOWED = 11;
constexpr int SOUND_RANGERS_ON_THEIR_WAY = 601;

constexpr int TEXT_VACCINATED = 0x1027;
constexpr int TEXT_NOT_VACCINATED = 0x1028;
constexpr int TEXT_UNIT_EQUATION = 0x1029;
constexpr int TEXT_SPECIES_EQUATION = 0x102A;
constexpr int TEXT_NO_MONEY_HEADING = 0x1082;
constexpr int TEXT_NO_MONEY = 0x1458;

constexpr int BUTTON_TEXT = 1; // its parameter; the icon is before it

Toshi::TPCString GetName(const Toshi::TCString& name)
{
	return TSystem::GetCStringPool()->Get(name);
}

TGUIWidget* FindCostLabel(const PGUIDialog& dialog, const char* name, bool isVisible)
{
	TGUIWidget* label = dialog.FindNamedChild(name);
	jpog::GiveText(*label);
	label->SetState(TGUIWidget::STATE_VISIBLE, isVisible);
	return label;
}

ADiseaseManager& GetDiseases()
{
	return *AUnitManager::GetUnitManager()->GetDiseaseManager();
}

ARangerControllerList& GetRangers()
{
	return *AParkManager::GetParkManager()->GetRangerControllerList();
}

AUnitDinosaur* GetDinosaur(const Toshi::TManagedPtr<AUnitProxy>& proxy)
{
	return proxy ? static_cast<AUnitDinosaur*>(proxy->GetUnit()) : nullptr;
}

bool CanBeVaccinated(const AUnit* unit)
{
	return unit && !unit->IsUnitDead() && unit->IsDinosaur();
}

// Calls `function` with each living dinosaur of a species.
template <class Function> void ForEachOfSpecies(const AUnitFactoryUnitType* species, Function function)
{
	Toshi::TNodeList<AUnitProxyNode>& nodes =
	    AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_DINOSAURS);
	for (const AUnitProxyNode* node = nodes.Begin(); node != nodes.End(); node = node->Next())
	{
		AUnitDinosaur* dinosaur = GetDinosaur(node->m_pUnit);
		if (dinosaur && !dinosaur->IsUnitDead() && dinosaur->GetTypeInfo() == species)
			function(*dinosaur);
	}
}

void LeaveAfterOrder()
{
	if (!GetRangers().IsBadWeather())
		ASoundManager::GetInstance()->PlaySound(SOUND_RANGERS_ON_THEIR_WAY);
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
}

} // namespace

AUnitVaccinationOrderPopup::AUnitVaccinationOrderPopup()
    : AUnitDialog("AUnitVaccinationOrderPopup", AGUISystem::DIALOG_POPUP)
{
	for (int row = 0; row < sciNumGuiVaccinesSupported; ++row)
	{
		m_apVaccineButtons[row] =
		    static_cast<PGUIToggleButton*>(jpog::FindNumberedChild(*m_pGUIDialog, "Vaccine%dButton", row + 1));
		m_aoVaccineListeners[row].Connect(m_apVaccineButtons[row]->GetActionEmitter(), this, OnVaccinateButtonEvent, 0);
		m_apRemainingLabels[row] = jpog::FindNumberedChild(*m_pGUIDialog, "Vaccine%dRemaining", row + 1);
		m_apCostLabels[row] = jpog::FindNumberedChild(*m_pGUIDialog, "Vaccine%dCost", row + 1);
		jpog::GiveText(*m_apCostLabels[row]);
	}
	m_pVaccinateUnit = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("VaccinateUnit"));
	m_pVaccinateSpecies = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("VaccinateSpecies"));
	m_pCancel = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("CancelButton"));
	m_oVaccinateUnitListener.Connect(m_pVaccinateUnit->GetActionEmitter(), this, OnActionEvent, 0);
	m_oVaccinateSpeciesListener.Connect(m_pVaccinateSpecies->GetActionEmitter(), this, OnActionEvent, 0);
	m_oCancelListener.Connect(m_pCancel->GetActionEmitter(), this, OnActionEvent, 0);

	m_pUnitTotalCost = FindCostLabel(*m_pGUIDialog, "UnitTotalCost", true);
	m_pUnitCostEquation = FindCostLabel(*m_pGUIDialog, "UnitCostEquation", false);
	m_pSpeciesTotalCost = FindCostLabel(*m_pGUIDialog, "SpeciesTotalCost", true);
	m_pSpeciesCostEquation = FindCostLabel(*m_pGUIDialog, "SpeciesCostEquation", false);

	m_iIconParameter = m_apVaccineButtons[0]->GetStyle()->FindParameter(GetName("ICON"));
	m_pNotSickTexture = jpog::GetGUIInterface()->FindTextureSection(GetName(scoNotSickTextureName));
	m_pSickTexture = jpog::GetGUIInterface()->FindTextureSection(GetName(scoSickTextureName));
}

AUnitVaccinationOrderPopup::~AUnitVaccinationOrderPopup()
{
	for (TGUIWidget* label : {m_pSpeciesTotalCost, m_pUnitTotalCost, m_pUnitCostEquation, m_pSpeciesCostEquation})
		if (label)
			label->SetParameter(0, Toshi::TLString());
	m_oFocusListener.Disconnect();
}

bool AUnitVaccinationOrderPopup::OnActivate()
{
	AUnitDialog::OnActivate();
	UpdateAvailableVaccines();
	for (int row = 0; row < sciNumGuiVaccinesSupported; ++row)
		m_apVaccineButtons[row]->SetState(PGUIToggleButton::STATE_TOGGLED, false);
	SelectRow(-1);
	if (m_iVaccineCount > 0)
	{
		SelectRow(0);
		m_pGUIDialog->SetDefaultFocus(m_apVaccineButtons[m_iSelectedRow]);
	}
	UpdateVaccineList();
	return true;
}

bool AUnitVaccinationOrderPopup::OnUpdate(float deltaTime)
{
	AUnitDialog::OnUpdate(deltaTime);
	if (AGUISystem::GetGUISystem()->GetScreen()->GetFocusedWindow() == m_pGUIDialog)
	{
		UpdateAvailableVaccines();
		UpdateContextButtons();
	}
	return true;
}

bool AUnitVaccinationOrderPopup::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_NEXT_SELECTION:
	case AGUICommands::COMMAND_PREV_SELECTION:
		break;
	case AGUICommands::COMMAND_VACCINATE_UNIT:
		if (EnableUnitButton())
			HandleVaccinateUnitCommand();
		else
			ASoundManager::GetInstance()->PlaySound(SOUND_NOT_ALLOWED);
		break;
	case AGUICommands::COMMAND_VACCINATE_SPECIES:
		if (EnableSpeciesButton())
			HandleVaccinateSpeciesCommand();
		else
			ASoundManager::GetInstance()->PlaySound(SOUND_NOT_ALLOWED);
		break;
	default:
		return AUnitDialog::ProcessCommand(command, widget);
	}
	return true;
}

// What the dialog shows

void AUnitVaccinationOrderPopup::UpdateContextButtons()
{
	const bool canUnit = EnableUnitButton();
	const bool canSpecies = EnableSpeciesButton();
	const int cost = static_cast<int>(m_fSelectedCost);

	Toshi::TWString unitCost;
	Toshi::TWString speciesCost;
	ALocale::FormatMoney(canUnit ? cost : 0, unitCost);
	ALocale::FormatMoney(m_iSpeciesUnvaccinated * cost, speciesCost);
	m_pSpeciesTotalCost->SetParameter(0, speciesCost);
	m_pUnitTotalCost->SetParameter(0, unitCost);
	m_pUnitCostEquation->SetParameter(
	    0, ALocale::FormatTags(TEXT_UNIT_EQUATION, PPropertyValue(canUnit ? 1 : 0), PPropertyValue(cost)));
	m_pSpeciesCostEquation->SetParameter(0, ALocale::FormatTags(TEXT_SPECIES_EQUATION,
	                                                            PPropertyValue(m_iSpeciesUnvaccinated),
	                                                            PPropertyValue(m_iSpeciesTotal), PPropertyValue(cost)));

	m_pUnitCostEquation->SetState(TGUIWidget::STATE_ENABLED, canUnit);
	m_pUnitTotalCost->SetState(TGUIWidget::STATE_ENABLED, canUnit);
	m_pSpeciesCostEquation->SetState(TGUIWidget::STATE_ENABLED, canSpecies);
	m_pSpeciesTotalCost->SetState(TGUIWidget::STATE_ENABLED, canSpecies);
}

void AUnitVaccinationOrderPopup::UpdateVaccineList()
{
	const AUnitDinosaur* dinosaur = GetDinosaur(m_pUnit);
	const float now = AParkManager::GetParkTime()->GetTotalParkTime();
	for (int row = 0; row < m_iVaccineCount; ++row)
	{
		const DISEASE_TYPES disease = m_aVaccines[row].m_eDisease;
		bool hasDisease = false;
		float remaining = -1.0f;
		if (dinosaur)
		{
			hasDisease = dinosaur->GetDisease() == static_cast<unsigned int>(disease);
			const float endTime = dinosaur->GetVaccinationEndTime(disease);
			if (endTime >= 0.0f)
				remaining = std::max(endTime - now, 0.0f);
		}
		SetVaccineButtonName(row, disease, true);
		SetHasDisease(row, hasDisease, true);
		SetVaccineRemainingLabel(row, remaining, true);
		SetVaccineCost(row, GetDiseases().GetVaccineCost(disease), true);
		IsVaccineSelected(row); // nothing uses it
	}
	for (int row = m_iVaccineCount; row < sciNumGuiVaccinesSupported; ++row)
		DisableRow(row);
	UpdateContextButtons();
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
}

void AUnitVaccinationOrderPopup::SelectRow(int row)
{
	if (m_iSelectedRow != -1)
		m_apVaccineButtons[m_iSelectedRow]->SetState(PGUIToggleButton::STATE_TOGGLED, false);
	m_iSelectedRow = row;
	if (row == -1)
	{
		m_pCancel->RequestFocus();
		m_pVaccinateUnit->SetState(TGUIWidget::STATE_ENABLED, false);
		m_pVaccinateSpecies->SetState(TGUIWidget::STATE_ENABLED, false);
		m_eSelectedDisease = DISEASE_FLU;
		m_fSelectedCost = 0.0f;
		m_iSpeciesTotal = 0;
		m_iSpeciesUnvaccinated = 0;
		return;
	}
	m_eSelectedDisease = m_aVaccines[row].m_eDisease;
	m_apVaccineButtons[row]->RequestFocus();
	m_apVaccineButtons[row]->SetState(PGUIToggleButton::STATE_TOGGLED, true);
	m_fSelectedCost = GetDiseases().GetVaccineCost(m_eSelectedDisease);
	GetSpeciesNum(m_iSpeciesUnvaccinated, m_iSpeciesTotal, m_eSelectedDisease);
	m_pVaccinateUnit->SetState(TGUIWidget::STATE_ENABLED, EnableUnitButton());
	m_pVaccinateSpecies->SetState(TGUIWidget::STATE_ENABLED, EnableSpeciesButton());
}

void AUnitVaccinationOrderPopup::DisableRow(int row)
{
	SetVaccineButtonName(row, DISEASE_FLU, false);
	SetHasDisease(row, false, false);
	SetVaccineRemainingLabel(row, -1.0f, false);
	SetVaccineCost(row, -1.0f, false);
}

void AUnitVaccinationOrderPopup::SetHasDisease(int row, bool hasDisease, bool /*isVisible*/)
{
	if (row < sciNumGuiVaccinesSupported)
		m_apVaccineButtons[row]->SetParameter(m_iIconParameter, hasDisease ? m_pSickTexture : m_pNotSickTexture);
}

void AUnitVaccinationOrderPopup::SetVaccineButtonName(int row, DISEASE_TYPES disease, bool isVisible)
{
	if (row >= sciNumGuiVaccinesSupported)
		return;
	isVisible = isVisible && disease != DISEASE_FLU;
	if (isVisible)
		m_apVaccineButtons[row]->SetParameter(BUTTON_TEXT, TSystem::GetLocale()->Get(jpog::DISEASE_TEXTS[disease]));
	m_apVaccineButtons[row]->SetState(TGUIWidget::STATE_VISIBLE, isVisible);
}

void AUnitVaccinationOrderPopup::SetVaccineRemainingLabel(int row, float time, bool isVisible)
{
	if (row >= sciNumGuiVaccinesSupported)
		return;
	if (isVisible)
	{
		const bool isOver = Toshi::TMath::Abs(time) < Toshi::TMath::FLOATEPSILON;
		m_apRemainingLabels[row]->SetParameter(
		    0, TSystem::GetLocale()->Get(isOver ? TEXT_NOT_VACCINATED : TEXT_VACCINATED));
	}
	m_apRemainingLabels[row]->SetState(TGUIWidget::STATE_VISIBLE, isVisible);
}

void AUnitVaccinationOrderPopup::SetVaccineCost(int row, float cost, bool isVisible)
{
	if (row >= sciNumGuiVaccinesSupported)
		return;
	isVisible = isVisible && cost >= 0.0f;
	if (isVisible)
		ALocale::FormatMoney(static_cast<int>(cost), jpog::GetOwnText(*m_apCostLabels[row]));
	m_apCostLabels[row]->SetState(TGUIWidget::STATE_VISIBLE, isVisible);
}

bool AUnitVaccinationOrderPopup::IsVaccineSelected(int row)
{
	return row < sciNumGuiVaccinesSupported && m_apVaccineButtons[row]->IsState(PGUIToggleButton::STATE_TOGGLED);
}

// The vaccines that are found

void AUnitVaccinationOrderPopup::UpdateAvailableVaccines()
{
	for (int disease = 0; disease < DISEASE_COUNT; ++disease)
	{
		const auto type = static_cast<DISEASE_TYPES>(disease);
		SetVaccineAvailable(type, GetDiseases().IsVaccineFound(type));
	}
	UpdateVaccineList();
}

void AUnitVaccinationOrderPopup::SetVaccineAvailable(DISEASE_TYPES disease, bool isAvailable)
{
	if (isAvailable)
		AddDisease(disease);
	else
		RemoveDisease(disease);
}

void AUnitVaccinationOrderPopup::AddDisease(DISEASE_TYPES disease)
{
	if (GetArrayPosOf(disease) == -1)
		m_aVaccines[m_iVaccineCount++].m_eDisease = disease;
}

void AUnitVaccinationOrderPopup::RemoveDisease(DISEASE_TYPES disease)
{
	const int row = GetArrayPosOf(disease);
	if (row == -1)
		return;
	--m_iVaccineCount;
	for (int i = row; i < m_iVaccineCount; ++i)
		m_aVaccines[i] = m_aVaccines[i + 1];
	m_aVaccines[m_iVaccineCount] = scoDefaultVaccineInfo;
}

int AUnitVaccinationOrderPopup::GetArrayPosOf(DISEASE_TYPES disease) const
{
	for (int row = 0; row < m_iVaccineCount; ++row)
		if (m_aVaccines[row].m_eDisease == disease)
			return row;
	return -1;
}

AUnitVaccinationOrderPopup::_AVaccineInfo& AUnitVaccinationOrderPopup::GetVaccineInfoAt(int row)
{
	return m_aVaccines[row];
}

// Giving the order

bool AUnitVaccinationOrderPopup::EnableUnitButton() const
{
	if (m_iSelectedRow < 0)
		return false;
	const AUnitDinosaur* dinosaur = GetDinosaur(m_pUnit);
	// The button stays on for a dead dinosaur, but then it does nothing.
	return !CanBeVaccinated(dinosaur) || !dinosaur->IsVaccinated(m_eSelectedDisease);
}

bool AUnitVaccinationOrderPopup::EnableSpeciesButton() const
{
	return m_iSelectedRow >= 0 && m_iSpeciesUnvaccinated > 0;
}

void AUnitVaccinationOrderPopup::GetSpeciesNum(int& unvaccinated, int& total, DISEASE_TYPES disease)
{
	unvaccinated = 0;
	total = 0;
	const AUnit* unit = GetAttachedUnit();
	if (!unit || disease == DISEASE_FLU)
		return;
	ForEachOfSpecies(unit->GetTypeInfo(),
	                 [&](const AUnitDinosaur& dinosaur)
	                 {
		                 ++total;
		                 if (!dinosaur.IsVaccinated(disease))
			                 ++unvaccinated;
	                 });
}

void AUnitVaccinationOrderPopup::HandleVaccinateUnitCommand()
{
	AUnit* unit = GetAttachedUnit();
	if (!CanBeVaccinated(unit))
		return;
	if (AParkManager::GetPlayerInfo()->HaveCost(static_cast<int>(m_fSelectedCost), APlayerInfo::MONEY_DINOSAURS))
		VaccinateUnit(unit);
	else
		DisplayOutOfMoneyDialog();
}

void AUnitVaccinationOrderPopup::HandleVaccinateSpeciesCommand()
{
	const AUnit* unit = GetAttachedUnit();
	if (!CanBeVaccinated(unit))
		return;
	const float cost = static_cast<float>(m_iSpeciesUnvaccinated) * m_fSelectedCost;
	if (AParkManager::GetPlayerInfo()->HaveCost(static_cast<int>(cost), APlayerInfo::MONEY_DINOSAURS))
		VaccinateSpecies(unit->GetTypeInfo());
	else
		DisplayOutOfMoneyDialog();
}

void AUnitVaccinationOrderPopup::VaccinateUnit(AUnit* unit)
{
	AddVaccinateTarget(unit, false);
	LeaveAfterOrder();
}

void AUnitVaccinationOrderPopup::VaccinateSpecies(AUnitFactoryUnitType* species)
{
	ForEachOfSpecies(species,
	                 [this](AUnitDinosaur& dinosaur)
	                 {
		                 if (!dinosaur.IsVaccinated(m_eSelectedDisease))
			                 AddVaccinateTarget(&dinosaur, true);
	                 });
	LeaveAfterOrder();
}

void AUnitVaccinationOrderPopup::AddVaccinateTarget(AUnit* unit, bool isOneOfMany)
{
	auto* target = new AVaccinateServiceTarget(unit);
	target->SetBasePriority(AConstants::GetIntConstant(isOneOfMany
	                                                       ? AConstantTypes::RangerUserVaccinateMultiPriority
	                                                       : AConstantTypes::RangerUserVaccinateSinglePriority));
	target->AddVaccine(m_eSelectedDisease);
	GetRangers().AddServiceTarget(target);
}

void AUnitVaccinationOrderPopup::DisplayOutOfMoneyDialog()
{
	ASoundManager::GetInstance()->PlaySound(SOUND_NOT_ALLOWED);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(new AMessagePopupState(
	    TSystem::GetLocale()->Get(TEXT_NO_MONEY_HEADING), TSystem::GetLocale()->Get(TEXT_NO_MONEY), true,
	    AGUICommands::COMMAND_OK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	    false, 60.0f));
}

// The buttons

bool AUnitVaccinationOrderPopup::OnActionEvent(PGUIButton* button, Toshi::TGUIActionEvent*)
{
	if (button == m_pVaccinateUnit)
		HandleVaccinateUnitCommand();
	else if (button == m_pVaccinateSpecies)
		HandleVaccinateSpeciesCommand();
	else if (button == m_pCancel)
		jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	return true;
}

bool AUnitVaccinationOrderPopup::OnActionEvent(AUnitVaccinationOrderPopup* popup, PGUIButton* button,
                                               Toshi::TGUIActionEvent* event)
{
	return popup->OnActionEvent(button, event);
}

bool AUnitVaccinationOrderPopup::OnVaccinateButtonEvent(PGUIButton* button, Toshi::TGUIActionEvent*)
{
	for (int row = 0; row < sciNumGuiVaccinesSupported; ++row)
	{
		if (button != m_apVaccineButtons[row])
			continue;
		SelectRow(row);
		UpdateVaccineList();
		break;
	}
	return true;
}

bool AUnitVaccinationOrderPopup::OnVaccinateButtonEvent(AUnitVaccinationOrderPopup* popup, PGUIButton* button,
                                                        Toshi::TGUIActionEvent* event)
{
	return popup->OnVaccinateButtonEvent(button, event);
}

bool AUnitVaccinationOrderPopup::OnScreenFocusChange(Toshi::TGUIScreen*, Toshi::TGUIFocusChangeEvent*)
{
	return true;
}

bool AUnitVaccinationOrderPopup::OnScreenFocusChangeHandler(AUnitVaccinationOrderPopup* popup,
                                                            Toshi::TGUIScreen* screen,
                                                            Toshi::TGUIFocusChangeEvent* event)
{
	return popup->OnScreenFocusChange(screen, event);
}

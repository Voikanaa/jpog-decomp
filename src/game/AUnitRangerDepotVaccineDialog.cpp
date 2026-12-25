#include "game/AUnitRangerDepotVaccineDialog.h"

#include "game/ADiseaseManager.h"
#include "game/AUnitManager.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitRangerDepotVaccineDialog, AUnitDialog)

AUnitRangerDepotVaccineDialog::AUnitRangerDepotVaccineDialog()
    : AUnitDialog("AUnitRangerDepotVaccinePopup", AGUISystem::DIALOG_CENTER)
{
	ADiseaseManager& diseases = *AUnitManager::GetUnitManager()->GetDiseaseManager();
	for (int i = 0; i < VACCINE_COUNT; ++i)
	{
		const auto disease = static_cast<DISEASE_TYPES>(i + 1);
		Toshi::TCString name;
		name.Format("VaccineIcon%d", disease);
		m_apIcons[i] = m_pGUIDialog->FindNamedChild(name.GetString(0));
		m_apIcons[i]->SetParameter(0, diseases.GetDiseaseIconTexture(disease));
		m_apIcons[i]->SetState(TGUIWidget::STATE_ENABLED, false);

		name.Format("VaccineName%d", disease);
		m_apNames[i] = m_pGUIDialog->FindNamedChild(name.GetString(0));
		m_apNames[i]->SetParameter(0, Toshi::TSystem::GetLocale()->Get(jpog::DISEASE_TEXTS[disease]));
		m_apNames[i]->SetState(TGUIWidget::STATE_ENABLED, false);
	}
}

AUnitRangerDepotVaccineDialog::~AUnitRangerDepotVaccineDialog() = default;

void AUnitRangerDepotVaccineDialog::UpdateFields()
{
	AUnitDialog::UpdateFields();
	const ADiseaseManager& diseases = *AUnitManager::GetUnitManager()->GetDiseaseManager();
	for (int i = 0; i < VACCINE_COUNT; ++i)
	{
		const bool isFound = diseases.IsVaccineFound(static_cast<DISEASE_TYPES>(i + 1));
		m_apIcons[i]->SetState(TGUIWidget::STATE_ENABLED, isFound);
		m_apNames[i]->SetState(TGUIWidget::STATE_ENABLED, isFound);
	}
}

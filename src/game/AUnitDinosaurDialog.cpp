#include "game/AUnitDinosaurDialog.h"

#include "game/ADialogFieldManager.h"
#include "game/ADialogFields.h"
#include "game/ADiseaseManager.h"
#include "game/AUnitManager.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <iterator>
#include <string>

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitDinosaurDialog, AUnitDialog)

namespace
{

// A null stays without an icon.
constexpr const char* CAUSE_OF_DEATH_ICONS[AUnitDinosaur::KILL_CAUSE_COUNT] = {nullptr,
                                                                               "CauseOfDeath_NaturalCauses",
                                                                               "CauseOfDeath_Retired",
                                                                               "CauseOfDeath_DinoConflict",
                                                                               nullptr, // shows the disease
                                                                               "CauseOfDeath_Electro",
                                                                               "CauseOfDeath_Malnutrition",
                                                                               "CauseOfDeath_Disaster",
                                                                               "CauseOfDeath_NaturalCauses"};

ADiseaseManager& GetDiseaseManager()
{
	return *AUnitManager::GetUnitManager()->GetDiseaseManager();
}

DISEASE_TYPES GetVaccineDisease(int index)
{
	return static_cast<DISEASE_TYPES>(index + 1);
}

void SetVisible(TGUIWidget& widget, bool isVisible)
{
	widget.SetState(TGUIWidget::STATE_VISIBLE, isVisible);
}

} // namespace

AUnitDinosaurDialog::AUnitDinosaurDialog() : AUnitDialog("AUnitDinosaurDialog", AGUISystem::DIALOG_RIGHT)
{
	Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
	const auto addLabel = [this](const char* name) { m_oFields.InsertTail(new ADialogLabelField(name)); };
	const auto addFormatted = [&](const char* name, const char* format)
	{ m_oFields.InsertTail(new ADialogLabelField(name, locale.Get(format))); };
	addLabel("SpeciesName");
	m_oFields.InsertTail(
	    new ADialogSliderField("SpeciesRating", -5.0f, 0.0f, 1.0f, ADialogFieldManager::TranslateNegate));
	addLabel("SpeciesEra");
	addFormatted("Age", "FieldFormat_Time");
	addFormatted("Lifespan", "FieldFormat_Time");
	addLabel("Health");
	addFormatted("DNA", "FieldFormat_NumberPercent");
	addFormatted("Experience", "FieldFormat_Number");
	addLabel("Activity");
	addLabel("CurrDiseaseName");

	for (int i = 0; i < static_cast<int>(std::size(m_apVaccineIcons)); ++i)
	{
		const DISEASE_TYPES disease = GetVaccineDisease(i);
		const std::string number = std::to_string(disease);
		m_apVaccineIcons[i] = m_pGUIDialog->FindNamedChild(("VaccineIcon" + number).c_str());
		m_apVaccineIcons[i]->SetParameter(0, GetDiseaseManager().GetDiseaseIconTexture(disease));
		m_apVaccineNames[i] = m_pGUIDialog->FindNamedChild(("VaccineName" + number).c_str());
		m_apVaccineNames[i]->SetParameter(0, locale.Get(jpog::DISEASE_TEXTS[disease]));
		for (TGUIWidget* widget : {m_apVaccineIcons[i], m_apVaccineNames[i]})
			widget->SetState(TGUIWidget::STATE_ENABLED, false);
	}
	m_pDiseaseIcon = m_pGUIDialog->FindNamedChild("CurrDiseaseIcon");
	m_pLivePanel = m_pGUIDialog->FindNamedChild("LivePanel");
	m_pDeadPanel = m_pGUIDialog->FindNamedChild("DeadPanel");
	for (int cause = 0; cause < static_cast<int>(AUnitDinosaur::KILL_CAUSE_COUNT); ++cause)
		if (CAUSE_OF_DEATH_ICONS[cause] != nullptr)
			m_apCauseOfDeathIcons[cause] =
			    jpog::FindTextureSection(Toshi::TSystem::GetCStringPool()->Get(CAUSE_OF_DEATH_ICONS[cause]));
	SetVisible(*m_pDiseaseIcon, false);
}

AUnitDinosaurDialog::~AUnitDinosaurDialog() = default;

void AUnitDinosaurDialog::UpdateFields()
{
	AUnitDialog::UpdateFields();
	AUnit* unit = GetAttachedUnit();
	if (unit == nullptr || !unit->IsDinosaur())
		return;
	const auto& dinosaur = static_cast<const AUnitDinosaur&>(*unit);
	for (int i = 0; i < static_cast<int>(std::size(m_apVaccineIcons)); ++i)
		for (TGUIWidget* widget : {m_apVaccineIcons[i], m_apVaccineNames[i]})
			widget->SetState(TGUIWidget::STATE_ENABLED, dinosaur.IsVaccinated(GetVaccineDisease(i)));

	const bool isDead = dinosaur.IsUnitDead();
	if (dinosaur.IsSick())
		m_pDiseaseIcon->SetParameter(
		    0, GetDiseaseManager().GetDiseaseIconTexture(static_cast<DISEASE_TYPES>(dinosaur.GetDisease())));
	else if (isDead)
		m_pDiseaseIcon->SetParameter(0, m_apCauseOfDeathIcons[dinosaur.GetKillCause()]);
	SetVisible(*m_pDiseaseIcon, dinosaur.IsSick() || isDead);
	SetVisible(*m_pLivePanel, !isDead);
	SetVisible(*m_pDeadPanel, isDead);
}

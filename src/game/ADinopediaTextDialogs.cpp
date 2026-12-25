#include "game/ADinopediaTextDialogs.h"

#include "game/ASoundManager.h"
#include "game/UnitLink.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <iterator>

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADinopediaTextDialog, ADinopediaDialog)
JPOG_DEFINE_CLASS(ADinopediaDNADialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaCompanionsDialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaDietDialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaDiseasesDialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaEnvironmentDialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaErasDialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaExperienceDialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaSecurityDialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaSecurityMeasuresDialog, ADinopediaTextDialog)
JPOG_DEFINE_CLASS(ADinopediaVisitorDialog, ADinopediaTextDialog)

namespace
{

constexpr int SOUND_LAST_PAGE = 0xB;

struct DinopediaPage
{
	const char* heading;
	const char* text;
	const char* picture = nullptr; // instead of the dialog's second one
};

Toshi::TLString Text(const char* name)
{
	return Toshi::TSystem::GetLocale()->Get(name);
}

Toshi::TGUITextureSection* FindPicture(const char* name)
{
	return jpog::FindTextureSection(Toshi::TSystem::GetCStringPool()->Get(name));
}

} // namespace

struct jpog::DinopediaText
{
	ADinopediaTextDialog& dialog;

	void Show(const char* heading, const DinopediaPage& page) const
	{
		dialog.m_pHeading->SetParameter(0, Text(heading));
		if (page.picture)
			dialog.m_pPicture2 = FindPicture(page.picture);
		dialog.m_pPageHeading->SetParameter(0, Text(page.heading));
		dialog.m_pText->SetParameter(0, Text(page.text));
	}
	static void ShowPicture(TGUIWidget& icon, Toshi::TGUITextureSection* picture)
	{
		icon.SetState(TGUIWidget::STATE_VISIBLE, picture != nullptr);
		if (picture)
			icon.SetParameter(0, picture);
	}
};

ADinopediaTextDialog::ADinopediaTextDialog() : ADinopediaDialog("ADinopediaTextDialog")
{
	m_pHeading = m_pGUIDialog->FindNamedChild("Heading");
	m_pPageHeading = m_pGUIDialog->FindNamedChild("Heading1");
	m_pText = m_pGUIDialog->FindNamedChild("Text1");
	m_pIcon1 = m_pGUIDialog->FindNamedChild("Icon1");
	m_pIcon2 = m_pGUIDialog->FindNamedChild("Icon2");
	m_pScrollUp = m_pGUIDialog->FindNamedChild("ScrollUp");
	m_pScrollUp->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pScrollDown = m_pGUIDialog->FindNamedChild("ScrollDown");
}

ADinopediaTextDialog::ADinopediaTextDialog(const char* name) : ADinopediaDialog(name)
{
}

ADinopediaTextDialog::~ADinopediaTextDialog() = default;

bool ADinopediaTextDialog::OnActivate()
{
	jpog::ListenToPushButton(m_oScrollUpListener, *m_pGUIDialog, "ScrollUp", this, OnScrollUp);
	jpog::ListenToPushButton(m_oScrollDownListener, *m_pGUIDialog, "ScrollDown", this, OnScrollDown);
	m_pScrollUp->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pScrollDown->SetState(TGUIWidget::STATE_VISIBLE, m_iPageCount > 1);
	UpdatePage();
	return true;
}

bool ADinopediaTextDialog::OnDeactivate()
{
	m_iPage = 0;
	m_oScrollUpListener.Disconnect();
	m_oScrollDownListener.Disconnect();
	return true;
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaTextDialog::GetType() const
{
	return DINOPEDIA_OTHER;
}

void ADinopediaTextDialog::HandleUp()
{
	PrevPage();
}

void ADinopediaTextDialog::HandleDown()
{
	NextPage();
}

void ADinopediaTextDialog::NextPage()
{
	if (m_iPage < m_iPageCount - 1)
		++m_iPage;
	else
		ASoundManager::GetInstance()->PlaySound(SOUND_LAST_PAGE);
	m_pScrollDown->SetState(TGUIWidget::STATE_VISIBLE, m_iPage != m_iPageCount - 1);
	m_pScrollUp->SetState(TGUIWidget::STATE_VISIBLE, true); // also if there is only one page, as in the original
	UpdatePage();
}

void ADinopediaTextDialog::PrevPage()
{
	if (m_iPage > 0)
		--m_iPage;
	else
		ASoundManager::GetInstance()->PlaySound(SOUND_LAST_PAGE);
	m_pScrollUp->SetState(TGUIWidget::STATE_VISIBLE, m_iPage != 0);
	m_pScrollDown->SetState(TGUIWidget::STATE_VISIBLE, true);
	UpdatePage();
}

void ADinopediaTextDialog::UpdatePage()
{
	if (m_pPageHeading)
		m_pPageHeading->SetState(TGUIWidget::STATE_VISIBLE, true);
	if (m_pText)
		m_pText->SetState(TGUIWidget::STATE_VISIBLE, true);
	jpog::DinopediaText::ShowPicture(*m_pIcon1, m_pPicture1);
	jpog::DinopediaText::ShowPicture(*m_pIcon2, m_pPicture2);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
}

bool TSTDCALL ADinopediaTextDialog::OnScrollDown(ADinopediaTextDialog* dialog, PGUIPushButton*, Toshi::TGUIActionEvent*)
{
	dialog->HandleDown();
	return true;
}

bool TSTDCALL ADinopediaTextDialog::OnScrollUp(ADinopediaTextDialog* dialog, PGUIPushButton*, Toshi::TGUIActionEvent*)
{
	dialog->HandleUp();
	return true;
}

// The subjects

constexpr DinopediaPage DNA_PAGES[] = {
    {"Dinopedia_DNAIntroH", "Dinopedia_DNAIntro1"},
    {"Dinopedia_DNAIntroH", "Dinopedia_DNAIntro2"},
    {"Dinopedia_FossilsH", "Dinopedia_FossilsInfo"},
    {"Dinopedia_FossilsH", "Dinopedia_AmberInfo"},
    {"Dinopedia_DigsH", "Dinopedia_DigsInfo"},
    {"Dinopedia_DigsMorrisonH", "Dinopedia_DigsMorrison1"},
    {"Dinopedia_DigsMorrisonH", "Dinopedia_DigsMorrison2"},
    {"Dinopedia_DigsHellCreekH", "Dinopedia_DigsHellCreek1"},
    {"Dinopedia_DigsHellCreekH", "Dinopedia_DigsHellCreek2"},
    {"Dinopedia_DigsJudithH", "Dinopedia_DigsJudith1"},
    {"Dinopedia_DigsJudithH", "Dinopedia_DigsJudith2"},
    {"Dinopedia_DigsTendegaruH", "Dinopedia_DigsTendegaru1"},
    {"Dinopedia_DigsTendegaruH", "Dinopedia_DigsTendegaru2"},
    {"Dinopedia_DigsCheniniH", "Dinopedia_DigsChenini1"},
    {"Dinopedia_DigsCheniniH", "Dinopedia_DigsChenini2"},
    {"Dinopedia_DigsCliffsH", "Dinopedia_DigsCliffs1"},
    {"Dinopedia_DigsCliffsH", "Dinopedia_DigsCliffs2"},
    {"Dinopedia_MappingH", "Dinopedia_MappingInfo"},
    {"Dinopedia_MappingH", "Dinopedia_MappingInfo2"},
};

ADinopediaDNADialog::ADinopediaDNADialog()
{
	m_iPageCount = static_cast<int>(std::size(DNA_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_ambermos");
	m_pPicture2 = FindPicture("Dinopedia_acroskel");
}

ADinopediaDNADialog::~ADinopediaDNADialog() = default;

bool ADinopediaDNADialog::OnActivate()
{
	return ADinopediaTextDialog::OnActivate();
}

bool ADinopediaDNADialog::OnDeactivate()
{
	return ADinopediaTextDialog::OnDeactivate();
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaDNADialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaDNADialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_DNAH", DNA_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

constexpr DinopediaPage COMPANIONS_PAGES[] = {
    {"Dinopedia_CompanionsIntroH", "Dinopedia_CompanionsIntro1"},
    {"Dinopedia_CompanionsIntroH", "Dinopedia_CompanionsIntro2"},
    {"Dinopedia_CompanionsIntroH", "Dinopedia_CompanionsIntro3"},
    {"Dinopedia_CompanionsIntroH", "Dinopedia_CompanionsIntro4"},
    {"Dinopedia_CompanionsIntroH", "Dinopedia_CompanionsIntro5"},
    {"Dinopedia_VisitorWantH", "Dinopedia_CompanionsIntro6"},
};

ADinopediaCompanionsDialog::ADinopediaCompanionsDialog()
{
	m_iPageCount = static_cast<int>(std::size(COMPANIONS_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_hatchery");
	m_pPicture2 = FindPicture("Dinopedia_viewplat");
}

ADinopediaCompanionsDialog::~ADinopediaCompanionsDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaCompanionsDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaCompanionsDialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_CompanionsH", COMPANIONS_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

constexpr DinopediaPage DIET_PAGES[] = {
    {"Dinopedia_DietBasicH", "Dinopedia_DietBasicInfo"},   {"Dinopedia_DietVetsH", "Dinopedia_DietVetsInfo"},
    {"Dinopedia_DietFeedCH", "Dinopedia_DietFeedCInfo"},   {"Dinopedia_DietGMH", "Dinopedia_DietGMInfo"},
    {"Dinopedia_DietMeatH", "Dinopedia_DietMeatInfo"},     {"Dinopedia_ScavengeH", "Dinopedia_ScavengeInfo"},
    {"Dinopedia_DietFeedHH", "Dinopedia_DietFeedHInfo"},   {"Dinopedia_DietFeedH", "Dinopedia_DietFeedInfo"},
    {"Dinopedia_DietFloraH", "Dinopedia_DietFloraInfo"},   {"Dinopedia_LargeCarnivores", "Dinopedia_DietLCInfo"},
    {"Dinopedia_SmallCarnivores", "Dinopedia_DietSCInfo"}, {"Dinopedia_LargeHerbivores", "Dinopedia_DietLHInfo"},
    {"Dinopedia_SmallHerbivores", "Dinopedia_DietSHInfo"},
};

ADinopediaDietDialog::ADinopediaDietDialog()
{
	m_iPageCount = static_cast<int>(std::size(DIET_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_carnfeed");
	m_pPicture2 = FindPicture("Dinopedia_herbfeed");
}

ADinopediaDietDialog::~ADinopediaDietDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaDietDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaDietDialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_DietH", DIET_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

constexpr DinopediaPage DISEASES_PAGES[] = {
    {"Dinopedia_DiseasesIntroH", "Dinopedia_DiseasesIntro1", "Dinopedia_diseaseint3"},
    {"Dinopedia_CompanionsIntroH", "Dinopedia_DiseasesIntro2", "Dinopedia_diseaseint3"},
    {"Dinopedia_CompanionsIntroH", "Dinopedia_DiseasesIntro3", "Dinopedia_diseaseint3"},
    {"Dinopedia_DiseasesDirectoryH", "Dinopedia_DiseasesDirectoryIntro", "Dinopedia_diseaseint3"},
    {"Dinopedia_DiseasesBumbleH", "Dinopedia_DiseasesBumble", "Dinopedia_diseasebumble"},
    {"Dinopedia_DiseasesBellyH", "Dinopedia_DiseasesBelly", "Dinopedia_diseasebelly"},
    {"Dinopedia_DiseasesFluH", "Dinopedia_DiseasesFlu", "Dinopedia_diseaseflu"},
    {"Dinopedia_DiseasesTickH", "Dinopedia_DiseasesTick", "Dinopedia_diseasetick"},
    {"Dinopedia_DiseasesGastroH", "Dinopedia_DiseasesGastro", "Dinopedia_diseasegastro"},
    {"Dinopedia_DiseasesRabiesH", "Dinopedia_DiseasesRabies", "Dinopedia_diseaserabies"},
    {"Dinopedia_DiseasesTreatH", "Dinopedia_DiseasesTreatIntro", "Dinopedia_diseaseint3"},
    {"Dinopedia_DiseasesTreatH", "Dinopedia_DiseasesTreat1", "Dinopedia_diseaseint3"},
    {"Dinopedia_DiseasesTreatH", "Dinopedia_DiseasesTreat2", "Dinopedia_diseaseint3"},
    {"Dinopedia_DiseasesTreatH", "Dinopedia_DiseasesTreat3", "Dinopedia_diseaseint3"},
    {"Dinopedia_DiseasesTreatH", "Dinopedia_DiseasesTreat4", "Dinopedia_diseaseint3"},
    {"Dinopedia_DiseasesTreatH", "Dinopedia_DiseasesTreat5", "Dinopedia_diseaseint3"},
    {"Dinopedia_DiseasesTreatH", "Dinopedia_DiseasesTreatOutro", "Dinopedia_diseaseint3"},
};

ADinopediaDiseasesDialog::ADinopediaDiseasesDialog()
{
	m_iPageCount = static_cast<int>(std::size(DISEASES_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_diseaseint1");
	m_pPicture2 = FindPicture("Dinopedia_diseaseint3");
}

ADinopediaDiseasesDialog::~ADinopediaDiseasesDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaDiseasesDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaDiseasesDialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_DiseasesH", DISEASES_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

constexpr DinopediaPage ENVIRONMENT_PAGES[] = {
    {"Dinopedia_EnvironIntroH", "Dinopedia_EnvironIntro1"},
    {"Dinopedia_EnvironIntroH", "Dinopedia_EnvironIntro2"},
    {"Dinopedia_EnvironSeasonH", "Dinopedia_EnvironSeason"},
    {"Dinopedia_EnvironWetH", "Dinopedia_EnvironWet"},
    {"Dinopedia_EnvironDryH", "Dinopedia_EnvironDry"},
    {"Dinopedia_EnvironDryH", "Dinopedia_EnvironOutro"},
    {"Dinopedia_EnvironMaintH", "Dinopedia_EnvironMaintIntro"},
    {"Dinopedia_EnvironMaintCleanH", "Dinopedia_EnvironMaintClean"},
    {"Dinopedia_EnvironMaintCrowdH", "Dinopedia_EnvironMaintCrowd"},
    {"Dinopedia_EnvironMaintMaintH", "Dinopedia_EnvironMaintMaint"},
    {"Dinopedia_EnvironMaintH", "Dinopedia_EnvironMaintOutro"},
    {"Dinopedia_EnvironTerraH", "Dinopedia_EnvironTerraIntro1"},
    {"Dinopedia_EnvironTerraH", "Dinopedia_EnvironTerraIntro2"},
};

ADinopediaEnvironmentDialog::ADinopediaEnvironmentDialog()
{
	m_iPageCount = static_cast<int>(std::size(ENVIRONMENT_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_cleaner");
	m_pPicture2 = FindPicture("Dinopedia_cycad");
}

ADinopediaEnvironmentDialog::~ADinopediaEnvironmentDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaEnvironmentDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaEnvironmentDialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_EnvironH", ENVIRONMENT_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

constexpr DinopediaPage ERAS_PAGES[] = {
    {"Dinopedia_Eras1H", "Dinopedia_Eras1"},
    {"Dinopedia_Eras2H", "Dinopedia_Eras2"},
    {"Dinopedia_Eras3H", "Dinopedia_Eras3"},
    {"Dinopedia_Eras4H", "Dinopedia_Eras4"},
};

ADinopediaErasDialog::ADinopediaErasDialog()
{
	m_iPageCount = static_cast<int>(std::size(ERAS_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_benne");
	m_pPicture2 = FindPicture("Dinopedia_spheno");
}

ADinopediaErasDialog::~ADinopediaErasDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaErasDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaErasDialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_ErasH", ERAS_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

constexpr DinopediaPage EXPERIENCE_PAGES[] = {
    {"Dinopedia_ExperIntroH", "Dinopedia_ExperIntro"},       {"Dinopedia_ExperIntroH", "Dinopedia_ExperIntro2"},
    {"Dinopedia_ExperViolentH", "Dinopedia_ExperViolent"},   {"Dinopedia_ExperAuthenticH", "Dinopedia_ExperAuthentic"},
    {"Dinopedia_ExperNViolentH", "Dinopedia_ExperNViolent"}, {"Dinopedia_ExperOutroH", "Dinopedia_ExperOutro"},
    {"Dinopedia_ExperCrueltyH", "Dinopedia_ExperCruelty1"},  {"Dinopedia_ExperCrueltyH", "Dinopedia_ExperCruelty2"},
};

ADinopediaExperienceDialog::ADinopediaExperienceDialog()
{
	m_iPageCount = static_cast<int>(std::size(EXPERIENCE_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_viewplat");
	m_pPicture2 = FindPicture("Dinopedia_viewvent");
}

ADinopediaExperienceDialog::~ADinopediaExperienceDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaExperienceDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaExperienceDialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_ExperH", EXPERIENCE_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

ADinopediaSecurityDialog::ADinopediaSecurityDialog()
{
	m_iPageCount = 1;
}

ADinopediaSecurityDialog::~ADinopediaSecurityDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaSecurityDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaSecurityDialog::UpdatePage()
{
	ADinopediaTextDialog::UpdatePage();
	m_pHeading->SetParameter(0, Text("Dinopedia_SecurityH"));
}

constexpr DinopediaPage MEASURES_PAGES[] = {
    {"Dinopedia_MeasuresIntroH", "Dinopedia_MeasuresIntro1"},
    {"Dinopedia_MeasuresIntroH", "Dinopedia_MeasuresIntro2"},
    {"Dinopedia_MeasuresIntroH", "Dinopedia_MeasuresIntro3"},
    {"Dinopedia_MeasuresOutbreakH", "Dinopedia_MeasuresOutbreakIntro"},
    {"Dinopedia_MeasuresOutbreakH", "Dinopedia_MeasuresOutbreak1"},
    {"Dinopedia_MeasuresOutbreakH", "Dinopedia_MeasuresOutbreak2"},
    {"Dinopedia_MeasuresOutbreakH", "Dinopedia_MeasuresOutbreak3"},
    {"Dinopedia_MeasuresOutbreakH", "Dinopedia_MeasuresOutbreak4"},
    {"Dinopedia_MeasuresOutbreakH", "Dinopedia_MeasuresOutbreakOutro"},
    {"Dinopedia_MeasuresDisaterH", "Dinopedia_MeasuresDisater1"},
    {"Dinopedia_MeasuresDisaterH", "Dinopedia_MeasuresDisater2"},
    {"Dinopedia_MeasuresDisaterH", "Dinopedia_MeasuresDisater3"},
};

ADinopediaSecurityMeasuresDialog::ADinopediaSecurityMeasuresDialog()
{
	m_iPageCount = static_cast<int>(std::size(MEASURES_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_hatchery");
	m_pPicture2 = FindPicture("Dinopedia_medfence");
}

ADinopediaSecurityMeasuresDialog::~ADinopediaSecurityMeasuresDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaSecurityMeasuresDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaSecurityMeasuresDialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_MeasuresH", MEASURES_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

constexpr DinopediaPage VISITOR_PAGES[] = {
    {"Dinopedia_VisitorIntroH", "Dinopedia_VisitorIntro1"}, {"Dinopedia_VisitorIntroH", "Dinopedia_VisitorIntro2"},
    {"Dinopedia_VisitorIntroH", "Dinopedia_VisitorIntro3"}, {"Dinopedia_VisitorWantH", "Dinopedia_VisitorWant1"},
    {"Dinopedia_VisitorWantH", "Dinopedia_VisitorWant2"},   {"Dinopedia_VisitorWantH", "Dinopedia_VisitorWant3"},
    {"Dinopedia_VisitorWantH", "Dinopedia_VisitorWant4"},   {"Dinopedia_VisitorNeedH", "Dinopedia_VisitorNeed"},
    {"Dinopedia_VisitorFoodH", "Dinopedia_VisitorFood"},    {"Dinopedia_VisitorToiletH", "Dinopedia_VisitorToilet"},
    {"Dinopedia_VisitorRestH", "Dinopedia_VisitorRest"},    {"Dinopedia_VisitorEnvironH", "Dinopedia_VisitorEnviron"},
};

ADinopediaVisitorDialog::ADinopediaVisitorDialog()
{
	m_iPageCount = static_cast<int>(std::size(VISITOR_PAGES));
	m_pPicture1 = FindPicture("Dinopedia_gates");
	m_pPicture2 = FindPicture("Dinopedia_vismale1");
}

ADinopediaVisitorDialog::~ADinopediaVisitorDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaVisitorDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaVisitorDialog::UpdatePage()
{
	jpog::DinopediaText{*this}.Show("Dinopedia_VisitorH", VISITOR_PAGES[m_iPage]);
	ADinopediaTextDialog::UpdatePage();
}

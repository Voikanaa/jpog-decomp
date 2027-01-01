#include "game/ADinopediaPopularityDialog.h"

#include "game/ASoundManager.h"
#include "game/UnitLink.h"
#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

#include <iterator>
#include <string>

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADinopediaPopularityDialog, ADinopediaDialog)

int ADinopediaPopularityDialog::s_iCurHerb = 0;
int ADinopediaPopularityDialog::s_iCurCarn = 0;
float ADinopediaPopularityDialog::s_fRoationCount = 0.0f;
const float ADinopediaPopularityDialog::s_cfRotationChange = 1.0f;

namespace
{

constexpr int SOUND_LAST_PAGE = 0xB;
constexpr int NO_SPECIES = -1;
constexpr int CARNIVORE_NAMES = 3; // that the dialog has

// The species, as the pages number them.
constexpr const char* SPECIES[] = {"spino",  "trex",   "raptor",  "brach",  "tricera", "acro",   "carcha",
                                   "allo",   "anky",   "alberto", "camara", "cory",    "edmont", "galli",
                                   "homalo", "para",   "steg",    "cerato", "dilopho", "kentro", "ourano",
                                   "pachy",  "styrac", "toro",    "dryo"};

struct PageData
{
	const char* description;
	bool stars[5];
};

constexpr PageData PAGES[] = {
    {"Dinopedia_Popularity5Star", {true, true, true, true, true}},
    {"Dinopedia_Popularity4Star", {false, true, true, true, true}},
    {"Dinopedia_Popularity3Star", {false, true, true, true, false}},
    {"Dinopedia_Popularity2Star", {false, false, true, true, false}},
    {"Dinopedia_Popularity1Star", {false, false, true, false, false}},
};

int GetNext(const int (&species)[7], int current)
{
	const int next = current + 1;
	return next == static_cast<int>(std::size(species)) || species[next] == NO_SPECIES ? 0 : next;
}

} // namespace

const int ADinopediaPopularityDialog::s_aRotationLoop[][2][MAX_SPECIES] = {
    {{0, 1, 2, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES},
     {3, 4, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES}},
    {{5, 6, 7, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES},
     {8, 16, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES}},
    {{9, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES}, {10, 11, 12, 13, 14, 15, NO_SPECIES}},
    {{17, 18, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES},
     {19, 20, 21, 22, 23, NO_SPECIES, NO_SPECIES}},
    {{NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES},
     {24, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES, NO_SPECIES}},
};

struct jpog::PopularityPage
{
	ADinopediaPopularityDialog& dialog;

	void ShowPicture(TGUIWidget& widget, int species) const
	{
		widget.SetState(TGUIWidget::STATE_VISIBLE, species != NO_SPECIES);
		if (species != NO_SPECIES)
			widget.SetParameter(0, dialog.m_apPictures[species]);
	}
	void ShowPictures() const
	{
		const auto& species = ADinopediaPopularityDialog::s_aRotationLoop[dialog.m_iPage];
		ShowPicture(*dialog.m_pCarnivorePicture,
		            species[ADinopediaPopularityDialog::CARNIVORES][ADinopediaPopularityDialog::s_iCurCarn]);
		ShowPicture(*dialog.m_pHerbivorePicture,
		            species[ADinopediaPopularityDialog::HERBIVORES][ADinopediaPopularityDialog::s_iCurHerb]);
	}
	static void ShowName(TGUIWidget& widget, int species)
	{
		// Those that aren't there have a name too, which makes the layout wider.
		const std::string name = std::string("Unit_") + (species == NO_SPECIES ? "allo" : SPECIES[species]);
		widget.SetParameter(0, Toshi::TSystem::GetLocale()->Get(name.c_str()));
		widget.SetState(TGUIWidget::STATE_VISIBLE, species != NO_SPECIES);
	}
	static void ResetPictures()
	{
		ADinopediaPopularityDialog::s_fRoationCount = 0.0f;
		ADinopediaPopularityDialog::s_iCurCarn = 0;
		ADinopediaPopularityDialog::s_iCurHerb = 0;
	}
};

ADinopediaPopularityDialog::ADinopediaPopularityDialog()
    : ADinopediaDialog("ADinopediaPopularityDialog"), m_iPageCount(static_cast<int>(std::size(PAGES)))
{
	static_assert(std::size(SPECIES) == PICTURE_COUNT);
	for (int i = 0; i < PICTURE_COUNT; ++i)
	{
		const std::string name = std::string("Dinopedia_") + SPECIES[i];
		m_apPictures[i] = jpog::FindTextureSection(Toshi::TSystem::GetCStringPool()->Get(name.c_str()));
	}
	m_pScrollUp = m_pGUIDialog->FindNamedChild("ScrollUp");
	m_pScrollDown = m_pGUIDialog->FindNamedChild("ScrollDown");
	for (int i = 0; i < CARNIVORE_NAMES; ++i)
		m_apCarnivores[i] = jpog::FindNumberedChild(*m_pGUIDialog, "Carn%i", i + 1);
	for (int i = 0; i < MAX_SPECIES; ++i)
		m_apHerbivores[i] = jpog::FindNumberedChild(*m_pGUIDialog, "Herb%i", i + 1);
	m_pDescription = m_pGUIDialog->FindNamedChild("Description");
	for (int i = 0; i < STAR_COUNT; ++i)
		m_apStars[i] = jpog::FindNumberedChild(*m_pGUIDialog, "Star%i", i + 1);
	m_pCarnivoreHeading = m_pGUIDialog->FindNamedChild("CarnivoreHeading");
	m_pHerbivoreHeading = m_pGUIDialog->FindNamedChild("HerbivoreHeading");
	m_pCarnivorePicture = m_pGUIDialog->FindNamedChild("Icon1");
	m_pHerbivorePicture = m_pGUIDialog->FindNamedChild("Icon2");
	ADinopediaPopularityDialog::NextPage(); // to the first
}

ADinopediaPopularityDialog::~ADinopediaPopularityDialog() = default;

bool ADinopediaPopularityDialog::OnActivate()
{
	jpog::ListenToPushButton(m_oScrollUpListener, *m_pGUIDialog, "ScrollUp", this, OnScrollUp);
	jpog::ListenToPushButton(m_oScrollDownListener, *m_pGUIDialog, "ScrollDown", this, OnScrollDown);
	m_pScrollUp->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pScrollDown->SetState(TGUIWidget::STATE_VISIBLE, true);
	const jpog::PopularityPage page{*this};
	page.ShowPicture(*m_pCarnivorePicture, s_aRotationLoop[0][CARNIVORES][0]);
	page.ShowPicture(*m_pHerbivorePicture, s_aRotationLoop[0][HERBIVORES][0]);
	page.ResetPictures();
	UpdatePage();
	return true;
}

bool ADinopediaPopularityDialog::OnDeactivate()
{
	m_iPage = 0;
	jpog::PopularityPage::ResetPictures();
	m_oScrollUpListener.Disconnect();
	m_oScrollDownListener.Disconnect();
	return true;
}

bool ADinopediaPopularityDialog::OnUpdate(float deltaTime)
{
	s_fRoationCount += deltaTime;
	if (s_fRoationCount <= s_cfRotationChange)
		return true;
	s_iCurCarn = GetNext(s_aRotationLoop[m_iPage][CARNIVORES], s_iCurCarn);
	s_iCurHerb = GetNext(s_aRotationLoop[m_iPage][HERBIVORES], s_iCurHerb);
	jpog::PopularityPage{*this}.ShowPictures();
	s_fRoationCount = 0.0f;
	return true;
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaPopularityDialog::GetType() const
{
	return DINOPEDIA_TEXT;
}

void ADinopediaPopularityDialog::HandleUp()
{
	PrevPage();
}

void ADinopediaPopularityDialog::HandleDown()
{
	NextPage();
}

void ADinopediaPopularityDialog::NextPage()
{
	if (m_iPage < m_iPageCount - 1)
		++m_iPage;
	else
		ASoundManager::GetInstance()->PlaySound(SOUND_LAST_PAGE);
	m_pScrollDown->SetState(TGUIWidget::STATE_VISIBLE, m_iPage != m_iPageCount - 1);
	m_pScrollUp->SetState(TGUIWidget::STATE_VISIBLE, true);
	jpog::PopularityPage::ResetPictures();
	jpog::PopularityPage{*this}.ShowPictures();
	UpdatePage();
}

void ADinopediaPopularityDialog::PrevPage()
{
	if (m_iPage > 0)
		--m_iPage;
	else
		ASoundManager::GetInstance()->PlaySound(SOUND_LAST_PAGE);
	m_pScrollUp->SetState(TGUIWidget::STATE_VISIBLE, m_iPage != 0);
	m_pScrollDown->SetState(TGUIWidget::STATE_VISIBLE, true);
	jpog::PopularityPage::ResetPictures();
	jpog::PopularityPage{*this}.ShowPictures();
	UpdatePage();
}

void ADinopediaPopularityDialog::UpdatePage()
{
	const PageData& page = PAGES[m_iPage];
	if (m_iPage == 0)
	{
		m_pDescription->SetState(TGUIWidget::STATE_VISIBLE, true);
		m_pCarnivoreHeading->SetState(TGUIWidget::STATE_VISIBLE, true);
		m_pHerbivoreHeading->SetState(TGUIWidget::STATE_VISIBLE, true);
	}
	m_pDescription->SetParameter(0, Toshi::TSystem::GetLocale()->Get(page.description));
	for (int i = 0; i < CARNIVORE_NAMES; ++i)
		jpog::PopularityPage::ShowName(*m_apCarnivores[i], s_aRotationLoop[m_iPage][CARNIVORES][i]);
	for (int i = 0; i < MAX_SPECIES; ++i)
		jpog::PopularityPage::ShowName(*m_apHerbivores[i], s_aRotationLoop[m_iPage][HERBIVORES][i]);
	for (int i = 0; i < STAR_COUNT; ++i)
	{
		TGUIWidget& star = *m_apStars[i];
		star.SetState(TGUIWidget::STATE_VISIBLE, page.stars[i]);
		star.SetState(TGUIWidget::STATE_ENABLED, page.stars[i]);
		star.SetPlaceMode(page.stars[i] ? TGUIWidget::PLACE_MANAGED : TGUIWidget::PLACE_FIXED);
	}
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
}

bool TSTDCALL ADinopediaPopularityDialog::OnScrollDown(ADinopediaPopularityDialog* dialog, PGUIPushButton*,
                                                       Toshi::TGUIActionEvent*)
{
	dialog->HandleDown();
	return true;
}

bool TSTDCALL ADinopediaPopularityDialog::OnScrollUp(ADinopediaPopularityDialog* dialog, PGUIPushButton*,
                                                     Toshi::TGUIActionEvent*)
{
	dialog->HandleUp();
	return true;
}

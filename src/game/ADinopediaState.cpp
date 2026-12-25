#include "game/ADinopediaState.h"

#include "game/ADinopediaMenuDialogs.h"
#include "game/ADinopediaSpeciesDialogs.h"
#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADinopediaState, AModalDialogState)

ADinopediaState::AContextData ADinopediaState::s_aContextData[] = {
    // The pages of the ADinopediaDNADialog
    {"FossilHunt_MorrisonA_Title", 6},
    {"FossilHunt_MorrisonB_Title", 6},
    {"FossilHunt_HellCreekA_Title", 8},
    {"FossilHunt_HellCreekB_Title", 8},
    {"FossilHunt_JudithRiverA_Title", 10},
    {"FossilHunt_JudithRiverB_Title", 10},
    {"FossilHunt_TendaguruBeds_Title", 12},
    {"FossilHunt_Chenini_Title", 14},
    {"FossilHunt_FlamingCliffs_Title", 16},
    // The species, as in Data/GUI/Dinoped.ini
    {"Unit_acro", 0},
    {"Unit_alberto", 1},
    {"Unit_allo", 2},
    {"Unit_anky", 3},
    {"Unit_brach", 4},
    {"Unit_carcha", 5},
    {"Unit_camara", 6},
    {"Unit_cerato", 7},
    {"Unit_cory", 8},
    {"Unit_dilopho", 9},
    {"Unit_dryo", 10},
    {"Unit_edmont", 11},
    {"Unit_galli", 12},
    {"Unit_homalo", 13},
    {"Unit_kentro", 14},
    {"Unit_ourano", 15},
    {"Unit_pachy", 16},
    {"Unit_para", 17},
    {"Unit_spino", 18},
    {"Unit_steg", 19},
    {"Unit_styrac", 20},
    {"Unit_toro", 21},
    {"Unit_tricera", 22},
    {"Unit_trex", 23},
    {"Unit_raptor", 24},
};
ADinopediaState::ContextPages ADinopediaState::s_oContextPages(10);

namespace
{

constexpr int LIBRARY_GAME = 2; // "gui_ingame"
constexpr int LIBRARY_DINOPEDIA = 4;
constexpr auto HUD_MESSAGES = static_cast<AGUIGameHUD::HUDComponents>(1); // our name

} // namespace

ADinopediaState::ADinopediaState() : ADinopediaState(&ADinopediaMainDialog::m_sClass)
{
}

ADinopediaState::ADinopediaState(const TClass* dialogClass) : AModalDialogState(dialogClass)
{
	if (s_oContextPages.Count() == 0)
		CreateContextPages();
}

ADinopediaState::ADinopediaState(const TClass* dialogClass, const Toshi::TLString& subject)
    : ADinopediaState(dialogClass)
{
	const int index = s_oContextPages.FindFirst(Toshi::TSystem::GetWStringPool()->Get(subject.GetLocalisedString()));
	if (index != -1)
		m_iPage = s_oContextPages[index].second;
	if (dialogClass == &ADinopediaSpeciesDialog::m_sClass)
	{
		ADinopediaSpeciesListDialog::SetCurrentNotes(m_iPage);
		m_iPage = 0;
	}
}

// The next one makes the table again. The original keeps it until the program ends, when the pool that owns the texts
// may be gone already.
ADinopediaState::~ADinopediaState()
{
	s_oContextPages.Clear();
}

bool ADinopediaState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (AModalDialogState::ProcessCommand(command, widget))
		return true;
	auto& dialog = static_cast<ADinopediaDialog&>(*m_pDialog);
	switch (command)
	{
	case AGUICommands::COMMAND_INDEX: // the first page, in place of all pages
	{
		ARootState* state = this;
		while (state->IsExactly(m_sClass))
			state = state->GetParent();
		state->TransferControl(new ADinopediaState(&ADinopediaMainDialog::m_sClass));
		break;
	}
	case AGUICommands::COMMAND_NEXT_PAGE: // never comes here, as AGameDialog takes it
		dialog.NextPage();
		SetHUDCommands(-1);
		break;
	case AGUICommands::COMMAND_NEXT_SELECTION:
	case AGUICommands::COMMAND_DOWN:
		dialog.HandleDown();
		break;
	case AGUICommands::COMMAND_PREV_SELECTION:
	case AGUICommands::COMMAND_UP:
		dialog.HandleUp();
		break;
	case AGUICommands::COMMAND_LEFT:
		dialog.HandleLeft();
		break;
	case AGUICommands::COMMAND_RIGHT:
		dialog.HandleRight();
		break;
	default:
		break;
	}
	return false;
}

bool ADinopediaState::OnUpdate(float)
{
	return true;
}

void ADinopediaState::OnInsertion()
{
	AParkManager::SafePause(true);
	ASoundManager::Pause(true);
	AModalDialogState::OnInsertion();
	GetHUDState().SetBackgroundMatLib(m_pDialog->IsA(ADinopediaSizeDialog::m_sClass) ? "Data/Matlibs/bkg_dinosize.tml"
	                                                                                 : "Data/Matlibs/bkg_dinoped.tml");
	m_bUnloadedGameLibrary = jpog::IsLoadedMaterialLibrary(LIBRARY_GAME);
	if (m_bUnloadedGameLibrary)
		jpog::UnloadMaterialLibrary(LIBRARY_GAME);
	jpog::LoadMaterialLibrary(LIBRARY_DINOPEDIA);
}

void ADinopediaState::OnRemoval()
{
	AParkManager::SafePause(false);
	ASoundManager::UnPause(true);
	jpog::UnloadMaterialLibrary(LIBRARY_DINOPEDIA);
	if (m_bUnloadedGameLibrary)
		jpog::LoadMaterialLibrary(LIBRARY_GAME);
	AModalDialogState::OnRemoval();
}

void ADinopediaState::OnActivate()
{
	SetHUDCommands(-1);
	GetHUDState().RemoveFromHUD(HUD_MESSAGES);
	for (int i = 0; i < m_iPage; ++i)
		static_cast<ADinopediaDialog*>(m_pDialog)->HandleDown();
	AModalDialogState::OnActivate();
}

void ADinopediaState::OnDeactivate()
{
	GetHUDState().AddToHUD(HUD_MESSAGES);
	m_iPage = 0;
	AModalDialogState::OnDeactivate();
}

bool ADinopediaState::ParentAllowed(ARootState&)
{
	return true;
}

void ADinopediaState::SetHUDCommands(int type)
{
	if (type == -1)
		type = static_cast<ADinopediaDialog*>(m_pDialog)->GetType();
	const bool isPage = type == ADinopediaDialog::DINOPEDIA_PICTURE || type == ADinopediaDialog::DINOPEDIA_TEXT;
	GetHUDState().SetContextCommands(isPage ? AGUICommands::COMMAND_BACK : AGUICommands::COMMAND_CLOSE,
	                                 AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 type == ADinopediaDialog::DINOPEDIA_MAIN ? AGUICommands::COMMAND_NONE
	                                                                          : AGUICommands::COMMAND_INDEX);
}

void ADinopediaState::CreateContextPages()
{
	for (const AContextData& data : s_aContextData)
	{
		const Toshi::TLString subject = Toshi::TSystem::GetLocale()->Get(data.szSubject);
		s_oContextPages.Insert(Toshi::TSystem::GetWStringPool()->Get(subject.GetLocalisedString()), data.iPage);
	}
}

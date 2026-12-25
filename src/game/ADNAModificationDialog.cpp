#include "game/ADNAModificationDialog.h"

#include "game/ADNAManager.h"
#include "game/AParkManager.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "game/WidgetText.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUIInputContext.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(ADNAModificationDialog, AFullScreenDialog)

const ADinoInfo* ADNAModificationDialog::m_pSpeciesInfo = nullptr;
PGUISliderBar* ADNAModificationDialog::m_pSliders[AGeneticMod::GENE_COUNT] = {};

namespace
{

constexpr int TEXT_GENE = 0x102B; // the first of six
constexpr int DOODAD_ACCEPT = 0x10009;
constexpr int DOODAD_SELECT = 0x1000B;
constexpr int GENE_LIMIT = 4; // the sliders go from -1 to 1
constexpr signed char STEPS[AGeneticMod::GENE_COUNT] = {2, 2, 2, 2, 2, 1};
constexpr int FULL_DNA = 100;

} // namespace

ADNAModificationDialog::ADNAModificationDialog() : AFullScreenDialog("ADNAModificationDialog")
{
	m_pSpecies = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("Species"));
	m_pInfo = m_pGUIDialog->FindNamedChild("Info");
	m_pSpeciesInfo = nullptr;
	for (int i = 0; i < AGeneticMod::GENE_COUNT; ++i)
	{
		m_pSliders[i] = static_cast<PGUISliderBar*>(jpog::FindNumberedChild(*m_pGUIDialog, "Slider%d", i));
		Toshi::TGUIWidgetAction* action = m_pSliders[i]->AddAction(
		    DOODAD_ACCEPT, AGUICommands::GetCommandString(AGUICommands::COMMAND_OK), AGUICommands::COMMAND_NONE);
		m_aoAcceptListeners[i].Connect(action->GetEmitter(), this, OnAcceptChanges, 0);
	}
	m_pSpecies->SetRange(-1.0f, 1.0f);
	m_pSpecies->SetCurrentValue(0.0f);
	m_pSpecies->SetStepValue(1.0f);
	m_oSpeciesListener.Connect(m_pSpecies->GetValueEmitter(), this, OnSpeciesChange, 0);
	Toshi::TGUIWidgetAction* select = m_pSpecies->AddAction(
	    DOODAD_SELECT, AGUICommands::GetCommandString(AGUICommands::COMMAND_SELECT), AGUICommands::COMMAND_NONE);
	m_oSelectListener.Connect(select->GetEmitter(), this, OnSpeciesSelect, 0);
}

ADNAModificationDialog::~ADNAModificationDialog() = default;

bool ADNAModificationDialog::OnActivate()
{
	AFullScreenDialog::OnActivate();
	m_iSpecies = -1;
	m_pSpeciesInfo = nullptr;
	EnableSliders(false);
	SelectNextSpecies();
	UpdateSliders();
	m_pInfo->SetParameter(0, TLString());
	m_oFocusListener.Connect(m_pGUIDialog->GetScreen()->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	return true;
}

bool ADNAModificationDialog::OnDeactivate()
{
	m_oFocusListener.Disconnect();
	return AFullScreenDialog::OnDeactivate();
}

void ADNAModificationDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

void ADNAModificationDialog::EnableSliders(bool isEnabled)
{
	for (PGUISliderBar* slider : m_pSliders)
		slider->SetState(TGUIWidget::STATE_ENABLED, isEnabled);
	m_pSpecies->SetState(TGUIWidget::STATE_ENABLED, !isEnabled);
	jpog::GetRootStateController().GetCurrentGameState().SetAllowExit(!isEnabled);
	(isEnabled ? m_pSliders[0] : m_pSpecies)->RequestFocus();
	m_pGUIDialog->GetScreen()->GetInputContext()->UpdateStatusDisplay();
}

// Without a species they stand anywhere.
void ADNAModificationDialog::UpdateSliders()
{
	Toshi::TRandom random;
	random.SetSeed(0); // the original takes the address of the species, but then there are no random numbers
	for (int i = 0; i < AGeneticMod::GENE_COUNT; ++i)
	{
		PGUISliderBar& slider = *m_pSliders[i];
		slider.SetRange(-1.0f, 1.0f);
		slider.SetStepValue(2.0f / static_cast<float>(STEPS[i]));
		if (m_pSpeciesInfo != nullptr)
			slider.SetCurrentValue(static_cast<float>(m_pSpeciesInfo->GetDNAMod().m_aGenes[i]) *
			                       (1.0f / static_cast<float>(GENE_LIMIT)));
		else
		{
			const float value = random.GetFloat();
			slider.SetCurrentValue(value + value - 1.0f);
		}
		slider.Pack();
	}
	TLString title;
	if (m_pSpeciesInfo != nullptr)
	{
		Toshi::TWString text;
		text.Format(Toshi::TWString("%s v%d").GetString(0),
		            m_pSpeciesInfo->GetScreenName().GetLocalisedString().GetString(0),
		            static_cast<int>(m_pSpeciesInfo->GetDNAMod().m_uiVersion));
		title = TSystem::GetLocale()->GetTemporary(text);
	}
	m_pSpecies->SetParameter(0, title);
	m_pSpecies->Pack();
}

bool ADNAModificationDialog::SelectPrevSpecies()
{
	for (int i = m_iSpecies - 1; i >= 0; --i)
	{
		if (IsValidDinoType(i))
		{
			m_iSpecies = i;
			m_pSpeciesInfo = AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(i);
			return true;
		}
	}
	return false;
}

bool ADNAModificationDialog::SelectNextSpecies()
{
	const ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	for (int i = m_iSpecies + 1; i < dinos.GetNumDinoTypes(); ++i)
	{
		if (IsValidDinoType(i))
		{
			m_iSpecies = i;
			m_pSpeciesInfo = dinos.GetDinoInfo(i);
			return true;
		}
	}
	return false;
}

bool ADNAModificationDialog::IsValidDinoType(int dino) const
{
	const ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	if (dino < 0 || dino >= dinos.GetNumDinoTypes())
		return false;
	const ADinoInfo& info = *dinos.GetDinoInfo(dino);
	return !info.IsSpecial() && info.GetDNALevel() == FULL_DNA;
}

bool TSTDCALL ADNAModificationDialog::OnSpeciesChange(ADNAModificationDialog* dialog, PGUISliderBar* slider,
                                                      Toshi::TGUIValueChangeEvent* event)
{
	if (event->GetFloat() < 0.0f)
		dialog->SelectPrevSpecies();
	else if (event->GetFloat() > 0.0f)
		dialog->SelectNextSpecies();
	dialog->UpdateSliders();
	slider->SetCurrentValue(0.0f);
	return true;
}

bool TSTDCALL ADNAModificationDialog::OnSpeciesSelect(ADNAModificationDialog* dialog, Toshi::TGUIWidgetAction*,
                                                      Toshi::TGUIWidgetAction::Event*)
{
	dialog->EnableSliders(true);
	return true;
}

bool TSTDCALL ADNAModificationDialog::OnAcceptChanges(ADNAModificationDialog* dialog, Toshi::TGUIWidgetAction*,
                                                      Toshi::TGUIWidgetAction::Event*)
{
	if (m_pSpeciesInfo != nullptr)
	{
		AGeneticMod& genes = const_cast<ADinoInfo*>(m_pSpeciesInfo)->GetDNAMod();
		for (int i = 0; i < AGeneticMod::GENE_COUNT; ++i)
			genes.m_aGenes[i] =
			    static_cast<signed char>(m_pSliders[i]->GetCurrentValue() * static_cast<float>(GENE_LIMIT));
		++genes.m_uiVersion;
	}
	dialog->UpdateSliders();
	dialog->EnableSliders(false);
	return true;
}

bool TSTDCALL ADNAModificationDialog::OnFocusChange(ADNAModificationDialog* dialog, Toshi::TGUIScreen*,
                                                    Toshi::TGUIFocusChangeEvent* event)
{
	const auto* slider = std::find(std::begin(m_pSliders), std::end(m_pSliders), event->m_pTo);
	const int gene = static_cast<int>(slider - std::begin(m_pSliders));
	dialog->m_pInfo->SetParameter(0, gene < AGeneticMod::GENE_COUNT ? TSystem::GetLocale()->Get(TEXT_GENE + gene)
	                                                                : TLString());
	return true;
}

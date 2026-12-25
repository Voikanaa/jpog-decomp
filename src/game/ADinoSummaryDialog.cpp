#include "game/ADinoSummaryDialog.h"

#include "game/AConstants.h"
#include "game/ADefaultState.h"
#include "game/ADinopediaSpeciesDialogs.h"
#include "game/ADinopediaState.h"
#include "game/AGUIInputContext.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASelectState.h"
#include "game/AUnitManager.h"
#include "game/DNAItemPanel.h"
#include "game/ParkState.h"
#include "pguicore/PGUIRowData.h"
#include "pguicore/PGUIRowEvents.h"
#include "pguicore/PGUITableBox.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/render/DefineClass.h"

#include <iterator>

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADinoSummaryDialog, AGameDialog)

namespace
{

constexpr auto HUD_SUMMARY = static_cast<AGUIGameHUD::HUDComponents>(0x4604B);
constexpr int TEXT_HINTS[] = {0x1055, 0x1056, 0x1057};
constexpr int TEXT_NOT_ENOUGH_DNA = 0x1019;
constexpr int DOODAD_FIRST = 0x1000A; // the buttons for the commands of the table
constexpr int DOODAD_SECOND = 0x1000B;
constexpr int MIN_DNA = 50; // for a dinosaur; not the constant DinoMinimumHatchableDNA

int s_iNextHint = 0;

enum Column : int
{
	COLUMN_NAME,
	COLUMN_POPULATION,
	COLUMN_DNA,
	COLUMN_LIFESPAN,
	COLUMN_COUNT
};
constexpr int COLUMN_VALUES[COLUMN_COUNT] = {1, 1, 1, 1};

class SpeciesRow : public PGUIRowData
{
public:
	SpeciesRow(int columnCount, const ADinoInfo& species)
	    : PGUIRowData(columnCount, COLUMN_VALUES, TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE),
	      m_pSpecies(&species)
	{
	}
	PGUIRowData* Clone() const override { return new SpeciesRow(*this); }

	const ADinoInfo* m_pSpecies;
};

const ADinoInfo* GetSelectedSpecies(PGUITableBox& table)
{
	const auto* row = static_cast<SpeciesRow*>(table.GetSelectedItem());
	return row != nullptr ? row->m_pSpecies : nullptr;
}

Toshi::TLString FormatNumber(const char* format, int number)
{
	Toshi::TWString text;
	text.Format(Toshi::TWString(format).GetString(0), number);
	return Toshi::TSystem::GetLocale()->GetTemporary(text);
}

} // namespace

ADinoSummaryDialog::ADinoSummaryDialog() : AGameDialog("ADinoSummaryDialog", AGUISystem::DIALOG_CENTER, HUD_SUMMARY)
{
	m_pTable = static_cast<PGUITableBox*>(m_pGUIDialog->FindNamedChild("Table"));
	m_oRowChangeListener.Connect(m_pTable->GetRowChangeEmitter(), this, OnRowChange, 0);
	m_oRowSelectListener.Connect(m_pTable->GetRowSelectEmitter(), this, OnRowSelect, 0);
	m_pGotoAction = AGUIInputContext::AddWidgetAction(m_pTable, DOODAD_SECOND, AGUICommands::COMMAND_GOTO);
	m_pInfoAction = AGUIInputContext::AddWidgetAction(m_pTable, DOODAD_FIRST, AGUICommands::COMMAND_INFO);
	m_pTable->SetHoverSelectMode(true);
	m_pTable->Initialise();
}

ADinoSummaryDialog::~ADinoSummaryDialog()
{
	m_pTable->Flush();
	m_pTable->RemoveAllItems();
	jpog::DeleteWidgetAction(*m_pTable, m_pGotoAction);
	jpog::DeleteWidgetAction(*m_pTable, m_pInfoAction);
}

bool ADinoSummaryDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_GOTO)
		return OnGotoAction();
	if (command == AGUICommands::COMMAND_INFO)
		return OnInfoAction();
	return AGameDialog::ProcessCommand(command, widget);
}

bool ADinoSummaryDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	RefreshTable();
	jpog::SetDialogHint(TEXT_HINTS[s_iNextHint]);
	s_iNextHint = (s_iNextHint + 1) % static_cast<int>(std::size(TEXT_HINTS));
	m_oSequencingListener.Connect(AParkManager::GetDNAManager()->GetSequencingCompletedEmitter(), this,
	                              OnSequencingCompleted, 0);
	return result;
}

bool ADinoSummaryDialog::OnDeactivate()
{
	jpog::SetDialogHint(0);
	m_oSequencingListener.Disconnect();
	return AGameDialog::OnDeactivate();
}

bool ADinoSummaryDialog::OnUpdate(float deltaTime)
{
	m_fRefreshTime += deltaTime;
	if (m_fRefreshTime > AConstants::GetFloatConstant(AConstantTypes::ParkDialogRefreshPeriod))
	{
		m_fRefreshTime = 0.0f;
		RefreshTable();
	}
	return AGameDialog::OnUpdate(deltaTime);
}

void ADinoSummaryDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

void ADinoSummaryDialog::SelectSpecies(const ADinoInfo* species)
{
	Toshi::TNodeList<PGUIRowData>& rows = *m_pTable->GetItemData();
	for (PGUIRowData* row = rows.Begin(); row != rows.End(); row = row->Next())
	{
		if (static_cast<SpeciesRow*>(row)->m_pSpecies == species)
		{
			m_pTable->SelectItem(row);
			return;
		}
	}
}

void ADinoSummaryDialog::RefreshTable()
{
	const ADinoInfo* selected = GetSelectedSpecies(*m_pTable);
	m_pTable->RemoveAllItems();
	ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	Toshi::TArray<int> indices(10, 0);
	for (int i = 0; i < dinos.GetNumDinoTypes(); ++i)
	{
		const ADinoInfo& dino = *dinos.GetDinoInfo(i);
		if (!dino.IsSpecial() && (dino.GetPopulation() > 0 || dino.GetDNALevel() > 0))
			indices.Push(i);
	}
	dinos.SortDinoArray(indices, ADinoList::DinoCompareName, nullptr);
	for (int i = 0; i < indices.GetNumElements(); ++i)
	{
		const ADinoInfo& dino = *dinos.GetDinoInfo(indices[i]);
		auto* row = new SpeciesRow(m_pTable->GetColumnCount(), dino);
		const bool canLive = !dino.IsSpecial() && dino.GetDNALevel() >= MIN_DNA;
		*row->GetParameterValues(COLUMN_NAME) = dino.GetScreenName();
		*row->GetParameterValues(COLUMN_POPULATION) = FormatNumber("%d", dino.GetPopulation());
		*row->GetParameterValues(COLUMN_DNA) = FormatNumber("%d%%", dino.GetDNALevel());
		*row->GetParameterValues(COLUMN_LIFESPAN) =
		    canLive ? ALocale::FormatTime(dino.GetLifeSpan()) : Toshi::TSystem::GetLocale()->Get(TEXT_NOT_ENOUGH_DNA);
		m_pTable->AddItem(row);
	}
	m_pTable->RefreshItemList();
	if (selected != nullptr)
		SelectSpecies(selected);
}

bool ADinoSummaryDialog::OnInfoAction()
{
	if (PGUIRowData* row = m_pTable->GetSelectedItem())
		jpog::GetRootStateController().GetCurrentGameState().TransferControl(new ADinopediaState(
		    &ADinopediaSpeciesDialog::m_sClass, row->GetParameterValues(COLUMN_NAME)->GetTLString()));
	return true;
}

bool ADinoSummaryDialog::OnGotoAction()
{
	const ADinoInfo* species = GetSelectedSpecies(*m_pTable);
	if (species == nullptr)
		return true;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsDinosaur() || unit->GetTypeInfo() != species->GetUnitTypeInfo())
			continue;
		const Toshi::TManagedPtr<AUnitProxy> proxy = jpog::GetUnitProxy(*unit);
		jpog::GetRootStateController().GetCurrentGameState().ReturnToState(ADefaultState::m_sClass);
		jpog::GetRootStateController().GetCurrentGameState().TransferControl(new ASelectState(proxy));
		break;
	}
	return true;
}

bool TSTDCALL ADinoSummaryDialog::OnRowChange(ADinoSummaryDialog* dialog, PGUITableBox* table,
                                              Toshi::PGUIRowChangeEvent*)
{
	const ADinoInfo* species = GetSelectedSpecies(*table);
	dialog->m_pGotoAction->SetEnabled(species != nullptr && species->GetPopulation() > 0);
	dialog->m_pInfoAction->SetEnabled(species != nullptr);
	return true;
}

bool TSTDCALL ADinoSummaryDialog::OnRowSelect(ADinoSummaryDialog*, PGUITableBox* table,
                                              Toshi::PGUIRowSelectEvent* event)
{
	if (event->m_pRow != nullptr)
		AGUISystem::GetGUISystem()->GetInputContext()->PopupContextMenu(table);
	return true;
}

bool TSTDCALL ADinoSummaryDialog::OnSequencingCompleted(ADinoSummaryDialog*, ADNAManager*,
                                                        ADNAManager::SequencingCompletedEvent*)
{
	return true;
}

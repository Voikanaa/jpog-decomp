#include "game/AStructureSummaryDialog.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/ADefaultState.h"
#include "game/AGUIInputContext.h"
#include "game/ALocale.h"
#include "game/ARootStateController.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/DNAItemPanel.h"
#include "game/ParkState.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIRowData.h"
#include "pguicore/PGUIRowEvents.h"
#include "pguicore/PGUITableBox.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/kernel/containers/TSortedArray.h"
#include "toshi/render/DefineClass.h"

#include <iterator>

using namespace Toshi;

JPOG_DEFINE_CLASS(AStructureSummaryDialog, AGameDialog)

namespace
{

constexpr int TEXT_HINTS[] = {0x1051, 0x1052};
constexpr int DOODAD_BUTTON = 0x1000B; // of the pointer's menu
constexpr int DOODAD_KEY = 0x20020;
constexpr float HEALTHY = 0.99f;

int s_iNextHint = 0;

enum Column : int
{
	COLUMN_NAME,
	COLUMN_PROFIT,
	COLUMN_VISITORS,
	COLUMN_STATUS,
	COLUMN_COUNT
};
constexpr int COLUMN_VALUES[COLUMN_COUNT] = {1, 1, 1, 1};

// By the name of the type, then by when they were built.
struct BuildingOrder
{
	static int Compare(AUnitBuilding* const& a, AUnitBuilding* const& b)
	{
		if (a->GetTypeInfo() != b->GetTypeInfo())
		{
			const TWString& name = a->GetTypeInfo()->GetScreenName().GetLocalisedString();
			const int order = name.Compare(b->GetTypeInfo()->GetScreenName().GetLocalisedString().GetString(0), -1);
			if (order != 0)
				return order;
		}
		return static_cast<int>(a->GetUnitCountIdentifier() - b->GetUnitCountIdentifier());
	}
};

} // namespace

class AStructureSummaryDialog::RowData : public PGUIRowData
{
public:
	RowData(int columnCount, AUnitBuilding& building)
	    : PGUIRowData(columnCount, COLUMN_VALUES, TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE),
	      m_pProxy(jpog::GetUnitProxy(building))
	{
	}
	PGUIRowData* Clone() const override { return new RowData(*this); }
	AUnitBuilding* GetBuilding() const // null if it has gone
	{
		return m_pProxy ? static_cast<AUnitBuilding*>(m_pProxy->GetUnit()) : nullptr;
	}

	static AUnitBuilding* GetSelected(PGUITableBox& table) // or null
	{
		const auto* row = static_cast<RowData*>(table.GetSelectedItem());
		return row != nullptr ? row->GetBuilding() : nullptr;
	}

	TManagedPtr<AUnitProxy> m_pProxy;
};

AStructureSummaryDialog::AStructureSummaryDialog() : AStructureSummaryDialog("AStructureSummaryDialog")
{
}

AStructureSummaryDialog::AStructureSummaryDialog(const char* name)
    : AGameDialog(name, AGUISystem::DIALOG_CENTER, jpog::DEFAULT_DIALOG_HUD)
{
	Initialise();
}

void AStructureSummaryDialog::Initialise()
{
	m_fRefreshTime = 0.0f;
	m_pTable = static_cast<PGUITableBox*>(m_pGUIDialog->FindNamedChild("Table"));
	m_oRowChangeListener.Connect(m_pTable->GetRowChangeEmitter(), this, OnRowChange, 0);
	m_oRowSelectListener.Connect(m_pTable->GetRowSelectEmitter(), this, OnRowSelect, 0);
	m_pTable->SetHoverSelectMode(true);
	m_pGotoAction = AGUIInputContext::AddWidgetAction(m_pTable, DOODAD_KEY, AGUICommands::COMMAND_GOTO);
	m_pInfoAction = AGUIInputContext::AddWidgetAction(m_pTable, DOODAD_BUTTON, AGUICommands::COMMAND_GOTO);
	m_pTable->Initialise();
}

AStructureSummaryDialog::~AStructureSummaryDialog()
{
	m_pTable->Flush();
	m_pTable->RemoveAllItems();
	m_pTable->RefreshItemList();
	jpog::DeleteWidgetAction(*m_pTable, m_pGotoAction);
	jpog::DeleteWidgetAction(*m_pTable, m_pInfoAction);
}

bool AStructureSummaryDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command != AGUICommands::COMMAND_GOTO)
		return AGameDialog::ProcessCommand(command, widget);
	OnGotoAction();
	return true;
}

bool AStructureSummaryDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	jpog::SetDialogHint(TEXT_HINTS[s_iNextHint]);
	s_iNextHint = (s_iNextHint + 1) % static_cast<int>(std::size(TEXT_HINTS));
	RefreshTable();
	return result;
}

bool AStructureSummaryDialog::OnDeactivate()
{
	jpog::SetDialogHint(0);
	return AGameDialog::OnDeactivate();
}

bool AStructureSummaryDialog::OnUpdate(float deltaTime)
{
	m_fRefreshTime += deltaTime;
	if (m_fRefreshTime > AConstants::GetFloatConstant(AConstantTypes::ParkDialogRefreshPeriod))
	{
		m_fRefreshTime = 0.0f;
		RefreshTable();
	}
	return AGameDialog::OnUpdate(deltaTime);
}

void AStructureSummaryDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

void AStructureSummaryDialog::SelectStructure(const AUnit* structure)
{
	TNodeList<PGUIRowData>& rows = *m_pTable->GetItemData();
	for (PGUIRowData* row = rows.Begin(); row != rows.End(); row = row->Next())
	{
		if (static_cast<RowData*>(row)->GetBuilding() == structure)
		{
			m_pTable->SelectItem(row);
			return;
		}
	}
}

void AStructureSummaryDialog::RefreshTable()
{
	const AUnitBuilding* selected = RowData::GetSelected(*m_pTable);
	m_pTable->RemoveAllItems();
	m_pTable->RefreshItemList();

	TSortedArray<AUnitBuilding*, BuildingOrder> buildings(10);
	TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && unit->IsBuilding() && ShowBuilding(static_cast<AUnitBuilding*>(unit)))
			buildings.Insert(static_cast<AUnitBuilding*>(unit));
	}

	RowData* selectedRow = nullptr;
	for (int i = 0; i < buildings.GetNumElements(); ++i)
	{
		RowData* row = CreateRowData(buildings[i]);
		m_pTable->AddItem(row);
		if (buildings[i] == selected)
			selectedRow = row;
	}
	m_pTable->RefreshItemList();
	if (selectedRow != nullptr)
		m_pTable->SelectItem(selectedRow);
	m_pInfoAction->SetEnabled(buildings.GetNumElements() > 0);
}

AStructureSummaryDialog::RowData* AStructureSummaryDialog::CreateRowData(AUnitBuilding* building)
{
	auto* row = new RowData(GetNumColumns(), *building);
	PPropertyValue* columns[COLUMN_COUNT];
	for (int i = 0; i < COLUMN_COUNT; ++i)
		columns[i] = row->GetParameterValues(i);
	SetRowData(building, columns);
	return row;
}

bool AStructureSummaryDialog::ShowBuilding(AUnitBuilding* building)
{
	return !building->IsWall() && building->GetBuildingType() != AUnitBuilding::BUILDING_SLAVE;
}

int AStructureSummaryDialog::GetNumColumns()
{
	return COLUMN_COUNT;
}

void AStructureSummaryDialog::SetRowData(AUnitBuilding* building, PPropertyValue** columns)
{
	SetBuildingName(building, *columns[COLUMN_NAME]);
	ACommonBuildingComponent& data = *building->GetCommonBuildingComponent();
	// Quirk `summary-linked`: the original adds those of the first building again instead of the linked one's.
	const int count = building->GetLinkedBuilding() != nullptr ? 2 : 1;
	*columns[COLUMN_PROFIT] = ALocale::FormatMoney(data.GetQuarterProfit() * count);
	TWString visitors;
	visitors.Format(TWString("%d").GetString(0), data.GetQuarterThroughput() * count);
	*columns[COLUMN_VISITORS] = TSystem::GetLocale()->GetTemporary(visitors);
	SetBuildingStatusIcon(building, *columns[COLUMN_STATUS]);
}

void AStructureSummaryDialog::SetBuildingName(AUnitBuilding* building, PPropertyValue& value)
{
	value = building->GetScreenName();
}

void AStructureSummaryDialog::SetBuildingStatusIcon(AUnitBuilding* building, PPropertyValue& value)
{
	const char* icon = "status_good";
	if (building->IsBuildingClosed())
		icon = "status_bad";
	else if (building->GetCommonBuildingComponent()->GetHealthRatio() < HEALTHY)
		icon = "status_warning";
	const TManagedPtr<TGUIInterface> gui = AGUISystem::GetGUISystem()->GetGUIInterface();
	value = PPropertyValue(gui->FindTextureSection(TSystem::GetCStringPool()->Get(icon)));
}

bool AStructureSummaryDialog::OnInfoAction()
{
	return true;
}

bool AStructureSummaryDialog::OnGotoAction()
{
	if (RowData::GetSelected(*m_pTable) == nullptr)
		return true;
	const TManagedPtr<AUnitProxy> proxy = static_cast<RowData*>(m_pTable->GetSelectedItem())->m_pProxy;
	jpog::GetRootStateController().GetCurrentGameState().ReturnToState(ADefaultState::m_sClass);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(new AUnitInfoState(proxy));
	return true;
}

bool TSTDCALL AStructureSummaryDialog::OnRowChange(AStructureSummaryDialog* dialog, PGUITableBox* table,
                                                   PGUIRowChangeEvent*)
{
	dialog->m_pInfoAction->SetEnabled(table->GetSelectedItem() != nullptr);
	return true;
}

bool TSTDCALL AStructureSummaryDialog::OnRowSelect(AStructureSummaryDialog*, PGUITableBox* table,
                                                   PGUIRowSelectEvent* event)
{
	if (event->m_pRow != nullptr)
		AGUISystem::GetGUISystem()->GetInputContext()->PopupContextMenu(table);
	return true;
}

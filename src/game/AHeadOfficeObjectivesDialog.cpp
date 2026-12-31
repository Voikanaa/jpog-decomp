#include "game/AHeadOfficeObjectivesDialog.h"

#include "game/AMissionController.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIRowData.h"
#include "pguicore/PGUITableBox.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AHeadOfficeObjectivesDialog, AFullScreenDialog)

namespace
{

enum Column : int
{
	COLUMN_TICK,
	COLUMN_NAME,
	COLUMN_COUNT
};
constexpr int COLUMN_VALUES[COLUMN_COUNT] = {1, 1};

class ObjectiveRow : public PGUIRowData
{
public:
	explicit ObjectiveRow(int objective)
	    : PGUIRowData(COLUMN_COUNT, COLUMN_VALUES, TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE),
	      m_iObjective(objective)
	{
	}
	PGUIRowData* Clone() const override { return new ObjectiveRow(*this); }

	int m_iObjective;
};

} // namespace

AHeadOfficeObjectivesDialog::AHeadOfficeObjectivesDialog() : AFullScreenDialog("AHeadOfficeObjectivesDialog")
{
	SetBackgroundPicture("Data/Matlibs/bkg_boardrm.tml");
	m_pTable = static_cast<PGUITableBox*>(m_pGUIDialog->FindNamedChild("Table"));
	m_pTable->Initialise();
	m_pTable->SetSelectionMode(PGUITableBox::SELECTION_NONE);
	m_pTick = jpog::FindTextureSection(TSystem::GetCStringPool()->Get("TickYes"));
	m_pNoTick = jpog::FindTextureSection(TSystem::GetCStringPool()->Get("TickNothing"));
	m_oRowListener.Connect(m_pTable->GetRowChangeEmitter(), this, OnRowChange, 0);
}

AHeadOfficeObjectivesDialog::~AHeadOfficeObjectivesDialog()
{
	m_pTable->Flush();
	m_pTable->RemoveAllItems();
}

bool AHeadOfficeObjectivesDialog::OnActivate()
{
	RegenerateObjectives();
	m_pTable->RequestFocus();
	return AFullScreenDialog::OnActivate();
}

bool AHeadOfficeObjectivesDialog::OnDeactivate()
{
	return AFullScreenDialog::OnDeactivate();
}

bool AHeadOfficeObjectivesDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AHeadOfficeObjectivesDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

void AHeadOfficeObjectivesDialog::RegenerateObjectives()
{
	m_pTable->RemoveAllItems();
	AMissionController& missions = *AMissionController::GetInstance();
	const int count = missions.GetObjectiveCount();
	for (int i = 0; i < count; ++i)
	{
		auto* row = new ObjectiveRow(i);
		row->GetParameterValues(COLUMN_TICK)->SetTObject(missions.IsObjectiveComplete(i) ? m_pTick : m_pNoTick);
		row->GetParameterValues(COLUMN_NAME)->SetTLString(missions.GetObjectiveName(i));
		m_pTable->AddItem(row);
	}
	m_pTable->RefreshItemList();
}

bool TSTDCALL AHeadOfficeObjectivesDialog::OnRowChange(AHeadOfficeObjectivesDialog*, PGUITableBox*,
                                                       Toshi::PGUIRowChangeEvent*)
{
	return true;
}

#include "game/AParkFinanceDialog.h"

#include "game/ADialogFields.h"
#include "game/DNAItemPanel.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AParkFinanceDialog, AGameDialog)

namespace
{

constexpr int TEXT_HINT = 0x1053;

const char* const FIELDS[] = {"ParkGateIncomeNewQuarter",
                              "ParkGateIncomeLastQuarter",
                              "StructureIncomeNewQuarter",
                              "StructureIncomeLastQuarter",
                              "StructureExpenseNewQuarter",
                              "StructureExpenseLastQuarter",
                              "InfrastructureExpenseNewQuarter",
                              "InfrastructureExpenseLastQuarter",
                              "TotalProfitNewQuarter",
                              "TotalProfitLastQuarter",
                              "DinosaurIncomeNewQuarter",
                              "DinosaurIncomeLastQuarter",
                              "DinosaurAndFatalityExpenseNewQuarter",
                              "DinosaurAndFatalityExpenseLastQuarter",
                              "ResearchExpenseNewQuarter",
                              "ResearchExpenseLastQuarter"};

} // namespace

AParkFinanceDialog::AParkFinanceDialog()
    : AGameDialog("AParkFinanceDialog", AGUISystem::DIALOG_CENTER, jpog::DEFAULT_DIALOG_HUD)
{
	const Toshi::TLString format = Toshi::TSystem::GetLocale()->Get("FieldFormat_Money");
	for (const char* field : FIELDS)
		m_oFields.InsertTail(new ADialogLabelField(field, format));
}

AParkFinanceDialog::~AParkFinanceDialog() = default;

bool AParkFinanceDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	jpog::SetDialogHint(TEXT_HINT);
	return result;
}

bool AParkFinanceDialog::OnDeactivate()
{
	jpog::SetDialogHint(0);
	return AGameDialog::OnDeactivate();
}

bool AParkFinanceDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AParkFinanceDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

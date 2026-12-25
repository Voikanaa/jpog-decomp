#include "game/AUnitRepairPopup.h"

#include "game/ADialogFields.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitRepairPopup, AUnitDialog)
JPOG_DEFINE_CLASS(AUnitCleanPopup, AUnitRepairPopup)

namespace
{

ADialogField* CreateCostField()
{
	return new ADialogLabelField("RepairCost", Toshi::TSystem::GetLocale()->Get("FieldFormat_Money"));
}

} // namespace

AUnitRepairPopup::AUnitRepairPopup() : AUnitRepairPopup("AUnitRepairPopup")
{
	m_oFields.InsertTail(CreateCostField());
}

AUnitRepairPopup::AUnitRepairPopup(const char* name) : AUnitDialog(name, AGUISystem::DIALOG_POPUP)
{
}

AUnitRepairPopup::~AUnitRepairPopup() = default;

AUnitCleanPopup::AUnitCleanPopup() : AUnitRepairPopup("AUnitCleanPopup")
{
	m_oFields.InsertTail(CreateCostField());
	m_oFields.InsertTail(new ADialogSliderField("CleanPriority", 0.0f, 1.0f, 0.2f, nullptr));
}

AUnitCleanPopup::~AUnitCleanPopup() = default;

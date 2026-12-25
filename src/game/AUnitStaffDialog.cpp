#include "game/AUnitStaffDialog.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AUnitStaffDialog)
JPOG_DEFINE_CLASS_COMMON(AUnitStaffDialog, AUnitDialog)

// It needs a unit type or the name of a dialog.
TObject* TSTDCALL AUnitStaffDialog::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AUnitStaffDialog::CreateObjectInPlace(void*)
{
	return nullptr;
}

AUnitStaffDialog::AUnitStaffDialog(const char* name) : AUnitDialog(name, AGUISystem::DIALOG_RIGHT)
{
}

AUnitStaffDialog::AUnitStaffDialog(AUnitFactoryUnitType* type) : AUnitDialog(type, AGUISystem::DIALOG_RIGHT)
{
}

AUnitStaffDialog::~AUnitStaffDialog() = default;

void AUnitStaffDialog::UpdateFields()
{
	AUnitDialog::UpdateFields();
}

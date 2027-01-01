#include "game/units/AUnitCleanerDialog.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitCleanerDialog, AUnitStaffDialog)

AUnitCleanerDialog::AUnitCleanerDialog() : AUnitStaffDialog("AUnitCleanerDialog")
{
}

AUnitCleanerDialog::~AUnitCleanerDialog() = default;

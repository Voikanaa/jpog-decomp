#include "game/ATacMapDialog.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ATacMapDialog, AFullScreenDialog)

ATacMapDialog::ATacMapDialog() : AFullScreenDialog("ATacMapDialog")
{
}

ATacMapDialog::~ATacMapDialog() = default;

bool ATacMapDialog::OnActivate()
{
	return AFullScreenDialog::OnActivate();
}

bool ATacMapDialog::OnDeactivate()
{
	return AFullScreenDialog::OnDeactivate();
}

bool ATacMapDialog::OnUpdate(float)
{
	return true;
}

void ATacMapDialog::UpdateFields()
{
}

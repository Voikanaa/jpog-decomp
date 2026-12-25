#include "game/AHeadOfficeMainDialog.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AHeadOfficeMainDialog, AFullScreenDialog)

AHeadOfficeMainDialog::AHeadOfficeMainDialog() : AFullScreenDialog("AHeadOfficeMainDialog")
{
	SetBackgroundPicture("Data/Matlibs/bkg_boardrm.tml");
}

AHeadOfficeMainDialog::~AHeadOfficeMainDialog() = default;

bool AHeadOfficeMainDialog::OnActivate()
{
	return AFullScreenDialog::OnActivate();
}

bool AHeadOfficeMainDialog::OnDeactivate()
{
	return AFullScreenDialog::OnDeactivate();
}

bool AHeadOfficeMainDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AHeadOfficeMainDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

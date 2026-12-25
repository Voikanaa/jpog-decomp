#include "game/AParkSafetyDialog.h"

#include "game/ADialogFields.h"
#include "game/DNAItemPanel.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AParkSafetyDialog, AGameDialog)

namespace
{

constexpr int TEXT_HINT = 0x1059;

const char* const LABELS[] = {"BreakoutsTotal",    "BreakoutsRecent",    "VisFatalityTotal",
                              "VisFatalityRecent", "StaffFatalityTotal", "StaffFatalityRecent"};

} // namespace

AParkSafetyDialog::AParkSafetyDialog()
    : AGameDialog("AParkSafetyDialog", AGUISystem::DIALOG_CENTER, jpog::DEFAULT_DIALOG_HUD)
{
	const Toshi::TLString format = Toshi::TSystem::GetLocale()->Get("FieldFormat_Number");
	for (const char* field : LABELS)
		m_oFields.InsertTail(new ADialogLabelField(field, format));
	m_oFields.InsertTail(new ADialogSliderField("SecurityRating", 0.0f, 1.0f, 0.1f, nullptr));
}

AParkSafetyDialog::~AParkSafetyDialog() = default;

bool AParkSafetyDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	jpog::SetDialogHint(TEXT_HINT);
	return result;
}

bool AParkSafetyDialog::OnDeactivate()
{
	jpog::SetDialogHint(0);
	return AGameDialog::OnDeactivate();
}

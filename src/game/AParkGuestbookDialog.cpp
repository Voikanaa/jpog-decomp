#include "game/AParkGuestbookDialog.h"

#include "game/ADialogFields.h"
#include "game/DNAItemPanel.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AParkGuestbookDialog, AGameDialog)

namespace
{

constexpr int TEXT_HINT = 0x1058;

const char* const LABELS[] = {"VisitorNeutralPopulation",     "VisitorViolentPopulation",
                              "VisitorNonViolentPopulation",  "VisitorEnvironmentalPopulation",
                              "VisitorNeutralThoughtDesc",    "VisitorViolentThoughtDesc",
                              "VisitorNonViolentThoughtDesc", "VisitorEnvironmentalThoughtDesc"};
// Their satisfaction and what they saw of dinosaurs.
const char* const SLIDERS[] = {"VisitorNeutralSat",       "VisitorViolentSat",       "VisitorNonViolentSat",
                               "VisitorEnvironmentalSat", "VisitorNeutralDExp",      "VisitorViolentDExp",
                               "VisitorNonViolentDExp",   "VisitorEnvironmentalDExp"};

} // namespace

AParkGuestbookDialog::AParkGuestbookDialog()
    : AGameDialog("AParkGuestbookDialog", AGUISystem::DIALOG_CENTER, jpog::DEFAULT_DIALOG_HUD)
{
	for (const char* field : LABELS)
		m_oFields.InsertTail(new ADialogLabelField(field));
	for (const char* field : SLIDERS)
		m_oFields.InsertTail(new ADialogSliderField(field, 0.0f, 1.0f, 0.1f, nullptr));
}

AParkGuestbookDialog::~AParkGuestbookDialog() = default;

bool AParkGuestbookDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	jpog::SetDialogHint(TEXT_HINT);
	return result;
}

bool AParkGuestbookDialog::OnDeactivate()
{
	jpog::SetDialogHint(0);
	return AGameDialog::OnDeactivate();
}

#include "game/AParkManagerDialogState.h"

#include "game/AGUIMenu.h"
#include "game/AGUIMenuItem.h"
#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AParkManagerDialogState)
JPOG_DEFINE_CLASS_COMMON(AParkManagerDialogState, AModalDialogState)

namespace
{

constexpr int SOUND_CHANGE = 6;

} // namespace

// It needs a dialog.
TObject* TSTDCALL AParkManagerDialogState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AParkManagerDialogState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AParkManagerDialogState::AParkManagerDialogState(const char* dialogClass)
    : AModalDialogState(TClass::Find(dialogClass, &AGameDialog::m_sClass))
{
}

AParkManagerDialogState::~AParkManagerDialogState() = default;

bool AParkManagerDialogState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_NEXT_SELECTION || command == AGUICommands::COMMAND_PREV_SELECTION)
		return true;
	return AModalDialogState::ProcessCommand(command, widget);
}

void AParkManagerDialogState::SetDialog(const TClass* dialogClass)
{
	AGUISystem& gui = *AGUISystem::GetGUISystem();
	gui.DeactivateDialog(m_pDialog);
	m_pDialog = gui.GetCachedGameDialog(dialogClass);
	SetAllowExit(true);
	GetHUDState().SetHUD(m_pDialog->GetHUDComponents());
	GetHUDState().SetBackgroundMatLib(m_pDialog->GetBackgroundPicture().GetCString().GetString(0));
	gui.ActivateDialog(m_pDialog, m_pDialog->GetLocation());
	m_pDialog->GetGUIDialog()->RequestFocus();
}

void AParkManagerDialogState::ChangeDialog(int direction)
{
	const char* command = m_pDialog->GetClass().GetName();
	const PGUIItemData* item =
	    AGUISystem::GetGUISystem()->GetMenu()->FindItemByCommand(Toshi::TSystem::GetCStringPool()->Get(command), true);
	if (!item) // a crash in the original
		return;
	const Toshi::TNodeList<PGUIItemData>& items = *item->List();
	item = direction < 0 ? item->Prev() : item->Next();
	if (item == items.End()) // round to the other end
		item = direction < 0 ? items.Last() : items.Begin();
	const Toshi::TPCString name = static_cast<const AGUIMenuItem*>(item)->GetCommand();
	const TClass* dialogClass = TClass::Find(name.GetCString().GetString(0), &AGameDialog::m_sClass);
	if (!dialogClass || dialogClass == &m_pDialog->GetClass())
		return;
	PlayTransitionSound(SOUND_CHANGE);
	SetDialog(dialogClass);
}

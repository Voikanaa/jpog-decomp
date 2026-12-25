#include "game/AWindowsControlsOptionsDialog.h"

#include "game/AGUICommands.h"
#include "game/AInputMap.h"
#include "game/AOptions.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/Keyboard.h"
#include "game/StateLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIRowData.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIActionMap.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIActionEvent;
using Toshi::TGUIWidget;
using Toshi::TInputInterface;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AWindowsControlsOptionsDialog, AGameDialog)

namespace
{

constexpr auto HUD_OPTIONS = static_cast<AGUIGameHUD::HUDComponents>(0x4008);
constexpr int KEYS = 2;                         // of a command
constexpr unsigned int STATE_WAITING = 0x40;    // of a cell, which looks like a pressed button
constexpr unsigned int ACTION_POINTER = 0x2000; // of TGUIActionMap: the mouse's button
constexpr int SELECTED_BY_POINTER = 0;          // of PGUIRowSelectEvent
constexpr int SELECTED_BY_BUTTON = 2;
constexpr int COLUMN_VALUES[1 + KEYS] = {1, 1, 1}; // the command and its keys

// Those whose keys the player can change. The original also has a case for COMMAND_SELECT, which is not among them.
constexpr AGUICommands::eSimJPCommandEnum COMMANDS[] = {
    AGUICommands::COMMAND_MODIFIER_ZOOM_ROTATE,
    AGUICommands::COMMAND_MODIFIER_TRANSLATE,
    AGUICommands::COMMAND_UP,
    AGUICommands::COMMAND_DOWN,
    AGUICommands::COMMAND_LEFT,
    AGUICommands::COMMAND_RIGHT,
    AGUICommands::COMMAND_ROTATE_LEFT,
    AGUICommands::COMMAND_ROTATE_RIGHT,
    AGUICommands::COMMAND_ZOOM_IN,
    AGUICommands::COMMAND_ZOOM_OUT,
    AGUICommands::COMMAND_PREV_SELECTION,
    AGUICommands::COMMAND_NEXT_SELECTION,
    AGUICommands::COMMAND_NEXT_PAGE,
    AGUICommands::COMMAND_BUILD,
    AGUICommands::COMMAND_PATH_MODE,
    AGUICommands::COMMAND_OBJECTIVES,
    AGUICommands::COMMAND_GOTO_RESEARCH,
    AGUICommands::COMMAND_GOTO_FSL_HUNT,
    AGUICommands::COMMAND_GOTO_DNA_LAB,
    AGUICommands::COMMAND_GOTO_FSL_MARKET,
    AGUICommands::COMMAND_MAIL,
    AGUICommands::COMMAND_MAIL_DELETE,
    AGUICommands::COMMAND_TAC_MAP_ACTIVATE,
    AGUICommands::COMMAND_SELECTION_HELP,
    AGUICommands::COMMAND_LAND,
    AGUICommands::COMMAND_RGR_MODE_RESCUE_VISITOR,
    AGUICommands::COMMAND_RGR_MODE_MUSTER,
    AGUICommands::COMMAND_RGR_MODE_DINO_LURE_HERB,
    AGUICommands::COMMAND_RGR_MODE_DINO_LURE_CARN,
    AGUICommands::COMMAND_RGR_MODE_SEDATE,
    AGUICommands::COMMAND_RGR_MODE_VACCINATE,
    AGUICommands::COMMAND_RGR_MODE_RETIRE,
    AGUICommands::COMMAND_RGR_MODE_HEAL,
    AGUICommands::COMMAND_RGR_MODE_PREV,
    AGUICommands::COMMAND_RGR_MODE_NEXT,
};

} // namespace

class AWindowsControlsOptionsDialog::RowData : public PGUIRowData
{
public:
	explicit RowData(AGUICommands::eSimJPCommandEnum command)
	    : PGUIRowData(1 + KEYS, COLUMN_VALUES, TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE),
	      m_eCommand(command)
	{
		*GetParameterValues(0) = AGUICommands::GetCommandString(command);
	}
	PGUIRowData* Clone() const override { return new RowData(*this); }

	void SetKey(int key, int doodad)
	{
		m_aiDoodads[key] = doodad;
		*GetParameterValues(1 + key) =
		    doodad == 0 ? Toshi::TLString() : AInputMap::GetInputMap()->GetDoodadLabel(doodad);
	}
	void SetWaiting(int key, bool isWaiting)
	{
		if (isWaiting)
			AddState(1 + key, STATE_WAITING);
		else
			RemoveState(1 + key, STATE_WAITING);
	}

	AGUICommands::eSimJPCommandEnum m_eCommand;
	int m_aiDoodads[KEYS] = {}; // 0 for none
};

AWindowsControlsOptionsDialog::AWindowsControlsOptionsDialog()
    : AGameDialog("AWindowsControlsOptionsDialog", AGUISystem::DIALOG_POPUP, HUD_OPTIONS)
{
	m_pBindingTable = static_cast<PGUITableBox*>(m_pGUIDialog->FindNamedChild("BindingTable"));
	m_pEdgeScroll = static_cast<PGUIToggleButton*>(m_pGUIDialog->FindNamedChild("EdgeScroll"));
	m_pInvertMouse = static_cast<PGUIToggleButton*>(m_pGUIDialog->FindNamedChild("InvertMouse"));
	m_pMouseSensitivity = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("MouseSensitivity"));
	auto* accept = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("AcceptChanges"));
	m_oAcceptListener.Connect(accept->GetActionEmitter(), this, OnAcceptButtonAction, 0);
	auto* cancel = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("Cancel"));
	m_oCancelListener.Connect(cancel->GetActionEmitter(), this, OnCancelButtonAction, 0);
	m_oRowListener.Connect(m_pBindingTable->GetRowSelectEmitter(), this, OnRowSelect, 0);
	m_pMouseSensitivity->SetRange(0.25f, 4.0f);
	m_pBindingTable->SetHoverSelectMode(false);
	m_pBindingTable->Initialise();
}

AWindowsControlsOptionsDialog::~AWindowsControlsOptionsDialog() = default;

bool AWindowsControlsOptionsDialog::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (!m_bWaitingForKey)
		return false;
	if (event->GetEventType() != TInputInterface::EVENT_BUTTON_DOWN)
	{
		// The table shouldn't get the button that chose the key.
		const unsigned int action =
		    jpog::GetGUIInterface()->GetActionMap()->TranslateDoodadToAction(event->GetDoodad());
		return (action & ACTION_POINTER) != 0;
	}
	auto* row = static_cast<RowData*>(m_pBindingTable->GetSelectedItem());
	if (!map->IsInput(event->GetDoodad(), AGUICommands::COMMAND_BACK) &&
	    !map->IsInput(event->GetDoodad(), AGUICommands::COMMAND_SELECT))
	{
		if (map->GetDoodadName(event->GetDoodad())->IsEmpty())
			return true; // the options file couldn't name it
		RemoveControl(event->GetDoodad());
		row->SetKey(m_iKey, event->GetDoodad());
	}
	m_bWaitingForKey = false;
	row->SetWaiting(m_iKey, false);
	return true;
}

bool AWindowsControlsOptionsDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	AInputMap& map = *AInputMap::GetInputMap();
	for (const AGUICommands::eSimJPCommandEnum command : COMMANDS)
	{
		auto* row = new RowData(command);
		AInputMap::Doodads::Iterator position = map.FindInputMapping(command);
		for (int key = 0; key < KEYS; ++key)
		{
			const int doodad = map.GetNextInputMapping(command, position);
			if (doodad == 0)
				break;
			row->SetKey(key, doodad);
		}
		m_pBindingTable->AddItem(row);
	}
	m_pBindingTable->RefreshItemList();
	m_pEdgeScroll->SetToggled(map.IsFlagSet(AInputMap::FLAG_EDGE_SCROLL));
	m_pInvertMouse->SetToggled(map.IsFlagSet(AInputMap::FLAG_INVERT_MOUSE_FP));
	m_pMouseSensitivity->SetCurrentValue(map.GetProperty(AInputMap::PROPERTY_MOUSE_SENSITIVITY_FP).GetFloat());
	return result;
}

bool AWindowsControlsOptionsDialog::OnDeactivate()
{
	// The original does this after removing the rows.
	if (m_bWaitingForKey)
	{
		static_cast<RowData*>(m_pBindingTable->GetSelectedItem())->SetWaiting(m_iKey, false);
		m_bWaitingForKey = false;
	}
	m_pBindingTable->RemoveAllItems();
	return AGameDialog::OnDeactivate();
}

bool TSTDCALL AWindowsControlsOptionsDialog::OnAcceptButtonAction(AWindowsControlsOptionsDialog* dialog, PGUIButton*,
                                                                  TGUIActionEvent*)
{
	AInputMap& map = *AInputMap::GetInputMap();
	const auto setFlag = [&map](AInputMap::Flag flag, bool isSet)
	{
		if (isSet)
			map.SetFlag(flag);
		else
			map.ClearFlag(flag);
	};
	setFlag(AInputMap::FLAG_EDGE_SCROLL, dialog->m_pEdgeScroll->IsToggled());
	setFlag(AInputMap::FLAG_INVERT_MOUSE_FP, dialog->m_pInvertMouse->IsToggled());
	map.SetProperty(AInputMap::PROPERTY_MOUSE_SENSITIVITY_FP,
	                PPropertyValue(dialog->m_pMouseSensitivity->GetCurrentValue()));

	// The keys that move the cursor: up, down, left and right.
	constexpr int DIRECTIONS = 4;
	int cursorKeys[KEYS][DIRECTIONS] = {};
	Toshi::TNodeList<PGUIRowData>& rows = *dialog->m_pBindingTable->GetItemData();
	for (PGUIRowData* item = rows.Begin(); item != rows.End(); item = item->Next())
	{
		const RowData& row = static_cast<const RowData&>(*item);
		map.ClearInputMapping(row.m_eCommand);
		for (int key = 0; key < KEYS; ++key)
		{
			const int doodad = row.m_aiDoodads[key];
			if (doodad == 0)
				continue;
			map.AddInputMapping(row.m_eCommand, doodad, TInputInterface::EVENT_BUTTON_DOWN);
			const int direction = row.m_eCommand - AGUICommands::COMMAND_UP;
			if (direction >= 0 && direction < DIRECTIONS)
				cursorKeys[key][direction] = doodad;
		}
	}
	for (int set = 0; set < KEYS; ++set)
	{
		const int* keys = cursorKeys[set];
		jpog::SetCursorKeys(set, keys[0], keys[1], keys[2], keys[3]);
	}
	map.SerialiseOptions(*AOptions::GetOptions());
	map.DeserialiseOptions(*AOptions::GetOptions());
	ARootStateController::GetRootStateController()->GetCurrentGameState().RemoveSelf();
	return true;
}

bool TSTDCALL AWindowsControlsOptionsDialog::OnRowSelect(AWindowsControlsOptionsDialog* dialog, PGUITableBox*,
                                                         Toshi::PGUIRowSelectEvent* event)
{
	auto* row = static_cast<RowData*>(event->m_pRow);
	if (row == nullptr)
		return true;
	int key;
	if (event->m_iAction == SELECTED_BY_BUTTON)
		key = row->m_aiDoodads[0] != 0 && row->m_aiDoodads[1] == 0 ? 1 : 0; // the first one that is free
	else if (event->m_iAction == SELECTED_BY_POINTER)
		key = event->m_iColumn - 1;
	else
		return true;
	if (key < 0)
		return true;
	dialog->m_bWaitingForKey = true;
	dialog->m_iKey = key;
	row->SetWaiting(key, true);
	return true;
}

AWindowsControlsOptionsDialog::RowData* AWindowsControlsOptionsDialog::FindControl(int doodad)
{
	Toshi::TNodeList<PGUIRowData>& rows = *m_pBindingTable->GetItemData();
	for (PGUIRowData* item = rows.Begin(); item != rows.End(); item = item->Next())
	{
		auto& row = static_cast<RowData&>(*item);
		if (row.m_aiDoodads[0] == doodad || row.m_aiDoodads[1] == doodad)
			return &row;
	}
	return nullptr;
}

void AWindowsControlsOptionsDialog::RemoveControl(int doodad)
{
	Toshi::TNodeList<PGUIRowData>& rows = *m_pBindingTable->GetItemData();
	for (PGUIRowData* item = rows.Begin(); item != rows.End(); item = item->Next())
	{
		auto& row = static_cast<RowData&>(*item);
		for (int key = 0; key < KEYS; ++key)
		{
			if (row.m_aiDoodads[key] == doodad)
				row.SetKey(key, 0);
		}
	}
}

bool TSTDCALL AWindowsControlsOptionsDialog::OnCancelButtonAction(AWindowsControlsOptionsDialog*, PGUIButton*,
                                                                  TGUIActionEvent*)
{
	ARootStateController::GetRootStateController()->GetCurrentGameState().RemoveSelf();
	return true;
}

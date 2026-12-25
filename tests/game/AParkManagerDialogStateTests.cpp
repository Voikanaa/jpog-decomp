#include "game/AParkManagerDialogState.h"
#include "game/GuiSystem.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>

using Commands = AGUICommands;
using jpog::test::GuiSystem;
using Toshi::TClass;
using Toshi::TObject;

namespace
{

// The dialogs of the menu.
template <int Number> class MenuDialog : public AGameDialog
{
public:
	MenuDialog() : AGameDialog(NAMES[Number], AGUISystem::DIALOG_CENTER, AGUIGameHUD::HUD_NONE) {}

	TClass& GetClass() const override { return m_sClass; }

	static constexpr const char* NAMES[] = {"First", "Second", "Third"};
	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject() { return new MenuDialog; }
	static TObject* TSTDCALL CreateObjectInPlace(void*) { return nullptr; }
	static void TSTDCALL DoNothing() {}
};
template <int Number>
TClass MenuDialog<Number>::m_sClass(NAMES[Number], &AGameDialog::m_sClass, CreateObject, CreateObjectInPlace, DoNothing,
                                    DoNothing, 0x10000);

class DialogState : public AParkManagerDialogState
{
public:
	using AParkManagerDialogState::AParkManagerDialogState;
	using AParkManagerDialogState::ChangeDialog;

	const TClass* GetDialogClass() { return &m_pDialog->GetClass(); }
};

} // namespace

TEST_SUITE("AParkManagerDialogState")
{
	TEST_CASE("goes through the dialogs of the menu")
	{
		const TClass* const classes[] = {&MenuDialog<0>::m_sClass, &MenuDialog<1>::m_sClass, &MenuDialog<2>::m_sClass};
		GuiSystem fixture("menu[Manager] {\ncommand = First;\ncommand = Second;\ncommand = Third;\n}\n");
		auto* state = new DialogState("Second");
		fixture.m_pState->TransferControl(state);
		CHECK(state->GetDialogClass() == classes[1]);
		CHECK(state->ProcessCommand(Commands::COMMAND_NEXT_SELECTION, nullptr));
		CHECK(state->ProcessCommand(Commands::COMMAND_PREV_SELECTION, nullptr));

		const auto change = [&](int direction)
		{
			state->ChangeDialog(direction);
			return state->GetDialogClass();
		};
		CHECK(change(1) == classes[2]);
		CHECK(change(1) == classes[0]);
		CHECK(change(-1) == classes[2]);
		CHECK(change(-1) == classes[1]);
		CHECK(AParkManagerDialogState::m_sClass.CreateObject() == nullptr);
	}
}

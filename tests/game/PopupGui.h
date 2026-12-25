#pragma once

// The GUI with a message pop-up, and the states that show it.

#include "game/AMessagePopup.h"
#include "game/AMessagePopupState.h"
#include "game/ParkState.h"
#include "game/StateFixture.h"
#include "game/TestParkState.h"
#include "gui/TestGui.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

namespace jpog::test
{

// The states must be there already, and `folder` be the game's.
class PopupGui
{
public:
	// `dialogs` is more for the `.gui` file, with the styles Label, Button and tIcon.
	explicit PopupGui(const TemporaryFolder& folder, const std::string& dialogs = "") : m_oGui(folder)
	{
		// Uses the class that the text only names, or the linker drops it.
		REQUIRE(Toshi::TClass::Find("PGUIPushButton", nullptr) == &PGUIPushButton::m_sClass);
		std::string text = "[texturesections]\nBox\tPictures\t0\t0\t40\t20\t0\tfalse\tfalse\tfalse;\n\n" +
		                   Style("Label", "PGUIDialog") + Style("Button", "PGUIPushButton") +
		                   Style("tIcon", "PGUIPanel") + Dialog("BackgroundMask") + Dialog("AMessagePopup") +
		                   Widget("PGUIDialog", "Heading", "Label") + Widget("PGUIDialog", "Message", "Label") +
		                   Widget("PGUIDialog", "ButtonBox", "Label");
		for (const char* name : {"Button1", "Button2", "Button3", "Button4"})
			text += Widget("PGUIPushButton", name, "Button");
		REQUIRE(m_oGui.Load(text + dialogs));
		REQUIRE(m_oGui.m_oLastError == "");
		g_pGuiInterface = m_oGui.m_pInterface;
		g_pGuiScreen = m_oGui.m_pScreen;
		g_oStates.getDialog = [this](const char* name) { return FindDialog(name); };
		m_pPopup = std::make_unique<AMessagePopup>();
		m_pPopup->Create();
		m_oGui.m_pScreen->AddWidget(m_pPopup->GetGUIDialog(), false);
		g_oStates.getGameDialog = [this](const Toshi::TClass* dialogClass)
		{
			CHECK(dialogClass == &AMessagePopup::m_sClass);
			return m_pPopup.get();
		};
	}
	~PopupGui()
	{
		while (GetRootStateController().GetCurrentGameState().IsA(AMessagePopupState::m_sClass))
			GetRootStateController().GetCurrentGameState().RemoveSelf();
		m_oGui.m_pScreen->RemoveWidget(m_pPopup->GetGUIDialog());
		m_pPopup.reset();
		g_pGuiInterface = nullptr;
		g_pGuiScreen = nullptr;
	}

	static std::string Style(const char* name, const char* widget)
	{
		return std::string("[style]\ntype = TGUIStyle;\nname = ") + name + ";\nwidget = " + widget +
		       ";\nparam = {text,other};\n\n";
	}
	static std::string Dialog(const char* name)
	{
		return std::string("\n[dialog]\ntype = PGUIDialog;\nname = ") + name + ";\nstyle = Label;\n";
	}
	static std::string Widget(const char* type, const char* name, const char* style)
	{
		return std::string("widget {\ntype = ") + type + ";\nname = " + name + ";\nstyle = " + style +
		       ";\nEnabled = true;\nVisible = true;\n}\n";
	}

	PGUIDialog* FindDialog(const char* name)
	{
		return static_cast<PGUIDialog*>(m_oGui.m_pInterface->FindTopLevelInstance(Name(name), 0));
	}
	Toshi::TGUIWidget& Find(const char* name) { return *m_pPopup->GetGUIDialog()->FindNamedChild(name); }
	static std::string GetText(Toshi::TGUIWidget& widget)
	{
		const PPropertyValue& text = widget.GetParameter(0);
		return Toshi::TCString(text.GetTLString().GetLocalisedString()).GetString(0);
	}
	void Press(const char* name)
	{
		Toshi::TGUIActionEvent event{};
		static_cast<PGUIButton&>(Find(name)).GetActionEmitter()->Throw(&event);
	}

	TestGui m_oGui;
	std::unique_ptr<AMessagePopup> m_pPopup;
};

} // namespace jpog::test

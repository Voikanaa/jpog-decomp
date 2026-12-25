#pragma once

// The GUI system in a park, which is a fixture with a `folder`. For the dialogs about the park.

#include "game/AModalDialogState.h"
#include "game/GuiSystem.h"

#include <fstream>
#include <map>
#include <memory>
#include <string>

namespace jpog::test
{

template <class Park> struct ParkGui : Park
{
	using Park::folder;
	using Texts = std::map<std::string, std::string>; // by name, or by number

	// `dialogs` is more for the `.gui` file. A text that isn't there is empty.
	template <class... ParkArguments>
	ParkGui(const std::string& dialogs, const Texts& texts, ParkArguments... park) : Park(park...), m_oGui(folder)
	{
		GuiSystem::LoadFiles(m_oGui, folder, "", dialogs);
		LoadTexts(texts);
		g_pGuiInterface = m_oGui.m_pInterface;
		g_pGuiScreen = m_oGui.m_pScreen;
		m_pAccess = std::make_unique<GuiSystemAccess>(m_oGui);
		m_pStates = std::make_unique<StateStack>();
		g_oStates.guiSystem = &GetSystem();
		g_oStates.getDialog = [this](const char* name) { return GetSystem().GetSkuDialog(name); };
		g_oStates.getGameDialog = [this](const Toshi::TClass* dialogClass)
		{ return GetSystem().GetCachedGameDialog(dialogClass); };
		GetSystem().SetupGUIMenus();
		m_pState = new HudState();
		(*m_pStates)->TransferControl(m_pState);
	}
	~ParkGui()
	{
		while (&GetState() != m_pState)
			GetState().RemoveSelf();
		AGUISystem* system = g_oStates.guiSystem;
		system->FlushDialogCaches();
		m_pStates.reset();
		g_oStates.guiSystem = system;
		m_pAccess.reset();
		g_oStates = {};
		g_pGuiInterface = nullptr;
		g_pGuiScreen = nullptr;
	}

	void LoadTexts(Texts texts)
	{
		for (const char* name : {"Menu_Start", "Menu_ParkManager", "Menu_ParkManager_Toolbar", "Menu_Fences",
		                         "Unit_steg", "Unit_brach", "Unit_raptor", "Unit_trex"})
			texts.emplace(name, name);
		std::ofstream file(folder.Get() / "english.txt", std::ios::binary);
		file << "\xFF\xFE";
		for (const auto& [name, text] : texts)
		{
			for (const char letter : name + " \"" + text + "\";\n")
				file << letter << '\0';
		}
		file.close();
		Toshi::TSystem::GetLocale()->ChangeLocale("English");
	}

	AGUISystem& GetSystem() const { return m_pAccess->m_oSystem; }
	ARootState& GetState() const { return (*m_pStates)->GetCurrentGameState(); }
	template <class Dialog> Dialog& GetDialog() const
	{
		return static_cast<Dialog&>(*GetSystem().GetCachedGameDialog(&Dialog::m_sClass));
	}
	template <class Dialog> Dialog& Open() const
	{
		GetState().TransferControl(new AModalDialogState(&Dialog::m_sClass));
		return GetDialog<Dialog>();
	}
	template <class Dialog> bool IsShown() const
	{
		return g_oStates.gameDialogs.back() == GetSystem().GetCachedGameDialog(&Dialog::m_sClass);
	}
	Toshi::TGUIWidget& Find(const char* dialog, const char* widget) const
	{
		Toshi::TGUIWidget* found = GetSystem().GetSkuDialog(dialog)->FindNamedChild(widget);
		REQUIRE(found != nullptr);
		return *found;
	}
	std::string GetText(const char* dialog, const char* widget) const
	{
		return GuiSystem::GetText(Find(dialog, widget));
	}
	bool IsVisible(const char* dialog, const char* widget) const { return GuiSystem::IsVisible(Find(dialog, widget)); }
	void Press(const char* dialog, const char* button) const
	{
		Toshi::TGUIActionEvent event = {};
		static_cast<PGUIButton&>(Find(dialog, button)).GetActionEmitter()->Throw(&event);
	}
	void Do(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget = nullptr) const
	{
		GetState().ProcessCommand(command, widget);
	}
	int GetButton(int button) const { return HudView{GetState().GetHUDState()}.GetCommand(button); }

	TestGui m_oGui;
	std::unique_ptr<GuiSystemAccess> m_pAccess;
	std::unique_ptr<StateStack> m_pStates;
	HudState* m_pState = nullptr;
};

} // namespace jpog::test

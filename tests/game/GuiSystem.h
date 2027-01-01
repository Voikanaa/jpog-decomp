#pragma once

// AGUISystem on a screen that logs what is painted, with small dialogs in place of the game's.

#include "game/AGUIInputContext.h"
#include "game/AGUIMatLibPicture.h"
#include "game/AGUIMenu.h"
#include "game/AGUISystem.h"
#include "game/AGUITextureFactory.h"
#include "game/AGameDialog.h"
#include "game/AGameState.h"
#include "game/AHudElement.h"
#include "game/StateFixture.h"
#include "game/TestParkState.h"
#include "game/UnitFiles.h"
#include "gui/TestGui.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIMenuBar.h"
#include "pguicore/PGUIMenuDialog.h"
#include "pguicore/PGUIPanel.h"
#include "pguicore/PGUIPushButton.h"
#include "pguicore/PGUIStackLayout.h"
#include "pguirenderer/PGUITRDisplayContext.h"
#include "pguirenderer/PGUITRFontFactory.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSpriteShader.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace jpog::test
{

struct GuiSystemAccess
{
	explicit GuiSystemAccess(TestGui& gui) : m_oSystem(*new AGUISystem())
	{
		// The factories of the system need the game's materials.
		std::unique_ptr<AGUITextureFactory>(m_oSystem.m_pTextureFactory).reset();
		std::unique_ptr<PGUITRFontFactory>(m_oSystem.m_pFontFactory).reset();
		m_oSystem.m_pTextureFactory = nullptr;
		m_oSystem.m_pFontFactory = nullptr;
		m_oSystem.m_oErrorListener.Disconnect();
		gui.m_pInterface->IncRefCount(nullptr); // the TestGui keeps it
		m_oSystem.m_pInterface = gui.m_pInterface;
		m_oSystem.m_pScreen = gui.m_pScreen;
		m_oSystem.m_pDisplayContext = new PGUITRDisplayContext();
		m_oSystem.m_pInputContext = std::make_unique<AGUIInputContext>();
		m_oSystem.m_pInputContext->SetScreen(gui.m_pScreen);
		m_oSystem.m_pPicture = std::make_unique<AGUIMatLibPicture>();
		m_oSystem.m_pMenu = std::make_unique<AGUIMenu>();
		m_oSystem.m_pMenu->SetInterface(gui.m_pInterface);
		m_oSystem.m_pMenu->SetScreen(gui.m_pScreen);
		m_oSystem.m_oPaintListener.Connect(gui.m_pScreen->GetPaintEmitter(), &m_oSystem, AGUISystem::OnScreenPaint, 0);
	}
	~GuiSystemAccess()
	{
		m_oSystem.m_oPaintListener.Disconnect();
		m_oSystem.OnDestroy();
		delete &m_oSystem;
	}

	// The system's own textures, with materials of the renderer's shader "SHSPRITE". The renderer must outlive the
	// system.
	void CreateTextures(Toshi::TRenderInterface& renderer)
	{
		m_oSystem.m_pTextureFactory = new AGUITextureFactory();
		m_oSystem.m_pDisplayContext->Create(Toshi::TManagedPtr<Toshi::TRenderInterface>(&renderer),
		                                    m_oSystem.m_pTextureFactory, new PGUITRFontFactory());
		m_oSystem.m_pSpriteShader = static_cast<Toshi::TSpriteShader*>(renderer.FindResource(
		    "SHSPRITE", renderer.GetSystemResource(Toshi::TRenderInterface::SYSRESOURCE_SHADERS)));
	}
	// Before CreateTextures.
	void SetDisplayContext(PGUITRDisplayContext* display)
	{
		delete m_oSystem.m_pDisplayContext;
		m_oSystem.m_pDisplayContext = display;
	}
	Toshi::TGUIWidget& GetStatusDialog() { return *m_oSystem.m_pStatusDialog; }
	int CountDialogs() { return m_oSystem.m_oDialogs.Count(); }

	AGUISystem& m_oSystem;
};

// A state of the park that remembers its commands.
class HudState : public AGameState
{
public:
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget*) override
	{
		m_aCommands.push_back(command);
		return true;
	}

	std::vector<int> m_aCommands;
};

class GuiSystem : public StatePark
{
public:
	// `dialogs` is more for the `.gui` file.
	explicit GuiSystem(const std::string& menus = "", const std::string& dialogs = "")
	    : m_oFolder("jpog_gui_system"), m_oGui((SetGameFolder(m_oFolder.Get()), m_oFolder))
	{
		LoadFiles(m_oGui, m_oFolder, menus, dialogs);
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
	~GuiSystem()
	{
		// The states give their menus back before the system goes.
		while (&GetStates().GetCurrentGameState() != m_pState)
			GetStates().GetCurrentGameState().RemoveSelf();
		AGUISystem* system = g_oStates.guiSystem;
		system->FlushDialogCaches();
		m_pStates.reset();
		g_oStates.guiSystem = system;
		m_pAccess.reset();
		g_oStates = {};
		g_pGuiInterface = nullptr;
		g_pGuiScreen = nullptr;
		g_iPauses = 0;
	}

	// The dialogs, menus and texts that the system needs; `dialogs` is more for the `.gui` file.
	static void LoadFiles(TestGui& gui, const TemporaryFolder& folder, const std::string& menus = "",
	                      const std::string& dialogs = "")
	{
		// Uses the classes that the text only names, or the linker drops them.
		for (const Toshi::TClass* used : {&PGUIPushButton::m_sClass, &PGUIMenuDialog::m_sClass, &PGUIPanel::m_sClass,
		                                  &PGUIStackLayout::m_sClass, &PGUIMenuBar::m_sClass})
			REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
		std::string text = "[texturesections]\ncursor_default\tPictures\t0\t0\t40\t20\t0\tfalse\tfalse\tfalse;\n"
		                   "Face\tPictures\t40\t0\t40\t20\t0\tfalse\tfalse\tfalse;\n\n" +
		                   Style("Label", "PGUIDialog");
		for (const char* name : {"CurrentItem", "CurrentItemSelected", "NextItem", "CurrentDiscItem",
		                         "CurrentDiscItemSelected", "CurrentDiscItemNoIcon", "CurrentDiscItemNoIconSelected"})
			text += Style(name, "PGUIPushButton");
		for (const char* name : {"CurrentMenu", "CurrentDiscMenu", "CurrentPopupMenu", "NextMenuTemplate"})
			text += std::string("[dialog]\ntype = PGUIMenuDialog;\nname = ") + name +
			        ";\nEnabled = true;\nVisible = true;\nlayout {\ntype = PGUIStackLayout;\nflow = vertical;\n}\n"
			        "widget {\ntype = PGUIPanel;\nname = \"_MenuBucket\";\nEnabled = true;\nVisible = true;\n"
			        "layout {\ntype = PGUIStackLayout;\nflow = vertical;\n}\n}\n\n";
		text += Dialog("BackHUD") + Widget("PGUIPushButton", "Back", "CurrentItem") +
		        "widget {\ntype = PGUIMenuBar;\nname = MenuPanel;\nEnabled = true;\nVisible = true;\n}\n" +
		        Widget("PGUIDialog", "MenuTooltip", "Label") + Dialog("ContextButtonHUD");
		for (const char* name : {"CONTEXT1", "CONTEXT2", "CONTEXT3", "CONTEXT4"})
			text += Widget("PGUIPushButton", name, "CurrentItem");
		for (const char* name : {"ErrorMessageHUD", "LoadStatusDialog", "MessageHUD"})
			text += Dialog(name) + Widget("PGUIDialog", "Message", "Label");
		text += Dialog("DefaultPopupHUD") + Widget("PGUIDialog", "PopupFace", "Label") +
		        Widget("PGUIDialog", "PopupLabel", "Label") + Dialog("Plain") + Dialog("Skinned") +
		        Dialog("Skinned_WIN") + Dialog("BackgroundMask");
		for (const char* name : {"First", "Second", "Third"})
			text += Dialog(name);
		text += dialogs;
		REQUIRE(gui.Load(text));
		REQUIRE(gui.m_oLastError == "");

		std::filesystem::create_directories(folder.Get() / "Data/GUI");
		std::ofstream(folder.Get() / "Data/GUI/StrtMenu.ini")
		    << "menu[Start] {\ncommand = LoadGame;\ncommand = SaveGame;\ncommand = Options;\ncommand = LeavePark;\n}\n";
		std::ofstream(folder.Get() / "Data/GUI/MngrMenu.ini")
		    << "menu[ParkManager] {\nsubmenu[Toolbar] {\ncommand = Build;\ncommand = StartMenu;\n}\n}\n";
		std::ofstream(folder.Get() / "Data/GUI/BldMenu.ini")
		    << (menus.empty() ? "menu[Fences] {\ncommand = Fence;\ncommand = Gate;\n}\n" : menus);
		LoadTexts(folder);
	}

	static std::string Style(const char* name, const char* widget)
	{
		return std::string("[style]\ntype = TGUIStyle;\nname = ") + name + ";\nwidget = " + widget +
		       ";\nparam = {text,other};\n\n";
	}
	static std::string Dialog(const char* name)
	{
		return std::string("\n[dialog]\ntype = PGUIDialog;\nname = ") + name + ";\nstyle = Label;\nEnabled = true;\n";
	}
	static std::string Widget(const char* type, const char* name, const char* style)
	{
		return std::string("widget {\ntype = ") + type + ";\nname = " + name + ";\nstyle = " + style +
		       ";\nEnabled = true;\nVisible = true;\n}\n";
	}
	static Toshi::TLString Text(const char* text)
	{
		return Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(text));
	}
	static std::string GetText(Toshi::TGUIWidget& widget)
	{
		return Toshi::TCString(widget.GetParameter(0).GetTLString().GetLocalisedString()).GetString(0);
	}
	static bool IsVisible(Toshi::TGUIWidget& widget) { return widget.IsState(Toshi::TGUIWidget::STATE_VISIBLE); }

	AGUISystem& GetSystem() const { return m_pAccess->m_oSystem; }
	ARootStateController& GetStates() const { return *(*m_pStates).operator->(); }

	// Menus with the same text would be the same menu.
	static void LoadTexts(const TemporaryFolder& folder)
	{
		std::ofstream(folder.Get() / "locales.txt", std::ios::binary) << "English \"english.txt\";\n";
		std::ofstream file(folder.Get() / "english.txt", std::ios::binary);
		file << "\xFF\xFE";
		for (const char* name : {"Start", "ParkManager", "ParkManager_Toolbar", "Fences"})
		{
			for (const char letter : std::string("Menu_") + name + " \"" + name + "\";\n")
				file << letter << '\0';
		}
		file.close();
		Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
		REQUIRE(locale->LoadInfo("local:locales.txt"));
		locale->ChangeLocale("English");
	}

	TemporaryFolder m_oFolder;
	TestGui m_oGui;
	std::unique_ptr<GuiSystemAccess> m_pAccess;
	std::unique_ptr<StateStack> m_pStates;
	HudState* m_pState = nullptr;
};

} // namespace jpog::test

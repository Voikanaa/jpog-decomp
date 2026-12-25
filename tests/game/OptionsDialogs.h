#pragma once

// The dialogs of the options, with the widgets that their classes look for.

#include "game/GuiSystem.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIListItem.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUITableBox.h"
#include "pguicore/PGUIToggleButton.h"

namespace jpog::test
{

struct OptionsGui : GuiSystem
{
	OptionsGui()
	{
		for (const Toshi::TClass* used : {&PGUIListBox::m_sClass, &PGUISliderBar::m_sClass, &PGUITableBox::m_sClass,
		                                  &PGUIToggleButton::m_sClass, &PGUIListItem::m_sClass})
			REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
		std::string text = Style("List", "PGUIListBox") + Style("Item", "PGUIListItem") +
		                   Style("Slider", "PGUISliderBar") + Style("Table", "PGUITableBox") +
		                   Style("Toggle", "PGUIToggleButton") + Dialog("AWindowsOptionsDialog");
		for (const char* name : {"Sound", "Video", "Controls", "Credits"})
			text += Widget("PGUIPushButton", name, "CurrentItem");
		text += Dialog("AWindowsSoundOptionsDialog");
		for (const char* name : {"MusicVolume", "SFXVolume", "VoiceVolume", "AmbientVolume"})
		{
			text += Slider(name, 1);
			text += Widget("PGUIPushButton", (std::string(name) + "Label").c_str(), "CurrentItem");
		}
		text += List("HardwareList") + Dialog("AWindowsVideoOptionsDialog");
		for (const char* name : {"TextureQuality", "TerrainDetail", "TerrainQuality", "ModelQuality", "Effects",
		                         "Grass", "DrawDistance", "ReflectiveWater"})
			text += List(name);
		for (const char* name : {"Contrast", "Brightness", "Gamma"})
			text += Slider(name, 10);
		text +=
		    Widget("PGUIPushButton", "ScreenResolution", "CurrentItem") + Buttons() +
		    Dialog("AWindowsScreenResDialog") + List("ModeList") + Buttons() + Dialog("AWindowsControlsOptionsDialog") +
		    "widget {\ntype = PGUITableBox;\nname = BindingTable;\nstyle = Table;\nEnabled = true;\nVisible = true;\n"
		    "sizemode_vert = fixed;\nheight = 100;\ncolumns = 3;\n";
		for (int i = 0; i < 6; ++i) // the headers, and what draws the rows
			text += "widget {\ntype = PGUIDialog;\nname = Cell;\nstyle = Label;\nsizemode_vert = fixed;\nheight = 20;\n"
			        "Enabled = true;\nVisible = true;\n}\n";
		text += "}\n" + Widget("PGUIToggleButton", "EdgeScroll", "Toggle") +
		        Widget("PGUIToggleButton", "InvertMouse", "Toggle") + Slider("MouseSensitivity", 10) + Buttons();
		for (const char* name : {"FrontEndCredits1", "FrontEndCredits2"})
		{
			text += Dialog(name);
			for (const char* widget : {"Title1", "Title2", "Title3", "Title4", "Person1", "Person2", "Person3"})
				text += Widget("PGUIDialog", widget, "Label");
		}
		text += Dialog("AMessagePopup");
		for (const char* name : {"Heading", "Message", "ButtonBox"})
			text += Widget("PGUIDialog", name, "Label");
		for (const char* name : {"Button1", "Button2", "Button3", "Button4"})
			text += Widget("PGUIPushButton", name, "CurrentItem");
		REQUIRE(m_oGui.Load("[texturesections]\n\n" + text));
		REQUIRE(m_oGui.m_oLastError == "");
	}

	static std::string Slider(const char* name, int maximum)
	{
		return std::string("widget {\ntype = PGUISliderBar;\nname = ") + name +
		       ";\nstyle = Slider;\nEnabled = true;\nVisible = true;\nvaluemin = 0.0;\nvaluemax = " +
		       std::to_string(maximum) + ".0;\n}\n";
	}
	static std::string List(const char* name)
	{
		return std::string("widget {\ntype = PGUIListBox;\nname = ") + name +
		       ";\nstyle = List;\nEnabled = true;\nVisible = true;\nlistitemstyle = Item;\n}\n";
	}
	static std::string Buttons()
	{
		return Widget("PGUIPushButton", "AcceptChanges", "CurrentItem") +
		       Widget("PGUIPushButton", "Cancel", "CurrentItem");
	}

	template <class Type> Type& Find(const char* dialog, const char* widget) const
	{
		auto* found = GetSystem().GetSkuDialog(dialog)->FindNamedChild(widget);
		REQUIRE(found != nullptr);
		REQUIRE(found->IsA(Type::m_sClass));
		return static_cast<Type&>(*found);
	}
	void Press(const char* dialog, const char* button) const
	{
		Toshi::TGUIActionEvent event = {};
		Find<PGUIButton>(dialog, button).GetActionEmitter()->Throw(&event);
	}
	void Move(const char* dialog, const char* slider, float value) const
	{
		Toshi::TGUIValueChangeEvent event(value);
		Find<PGUISliderBar>(dialog, slider).GetValueEmitter()->Throw(&event);
	}
	ARootState& GetState() const { return GetStates().GetCurrentGameState(); }
};

} // namespace jpog::test

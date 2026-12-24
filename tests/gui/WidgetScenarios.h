#pragma once

// What GuiComparison.cpp does with the widgets of PGUICore.dll besides showing the game's dialogs.

#include "gui/GuiStandIns.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIStyle.h"

#include <vector>

namespace jpog::test
{

using Widgets = std::vector<Toshi::TGUIWidget*>;

inline bool TSTDCALL AddWidget(Toshi::TGUIWidget* widget, void* widgets)
{
	static_cast<Widgets*>(widgets)->push_back(widget);
	return true;
}

inline Widgets GetTree(Toshi::TGUIWidget& root)
{
	Widgets widgets;
	root.RecurseTree(AddWidget, nullptr, nullptr, &widgets);
	return widgets;
}

inline const char* GetName(const Toshi::TGUIWidget& widget)
{
	return widget.GetName().GetCString().GetString(0);
}

inline void LogWidget(const char* what, const Toshi::TGUIWidget* widget)
{
	if (widget == nullptr)
		Log("%s: none\n", what);
	else
		Log("%s: %s '%s'\n", what, widget->GetClass().GetName(), GetName(*widget));
}

inline void LogTree(const char* what, Toshi::TGUIWidget& root)
{
	Log("== %s\n", what);
	for (Toshi::TGUIWidget* widget : GetTree(root))
	{
		const Toshi::TGUIStyle* style = widget->GetStyle();
		Log("%s '%s' %d %d %d %d enabled %d visible %d focus %d %d children %d style '%s'\n",
		    widget->GetClass().GetName(), GetName(*widget), widget->GetXPos(), widget->GetYPos(), widget->GetWidth(),
		    widget->GetHeight(), widget->IsEnabled(), widget->IsVisible(), widget->AcceptsFocus(), widget->CanFocus(),
		    widget->GetChildCount(), style != nullptr ? style->GetName().GetCString().GetString(0) : "");
	}
}

// Fills the lists and tables of a dialog and uses them and its sliders.
void UseWidgets(Toshi::TGUIScreen& screen, DisplayContext& context, const Toshi::TGUIWidget& original);
// Opens menus with the dialogs and styles the game has for that.
void UseMenus(Toshi::TGUIInterface& gui, Toshi::TGUIScreen& screen, DisplayContext& context);

} // namespace jpog::test

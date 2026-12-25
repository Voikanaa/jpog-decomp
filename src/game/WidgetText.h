#pragma once

#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"

// Widgets that show a changing text, and widgets with a number in their names (our helpers).
namespace jpog
{

// A text of its own for a widget, which FormatText changes in place.
inline void GiveText(Toshi::TGUIWidget& widget)
{
	widget.SetParameter(0, Toshi::TSystem::GetLocale()->GetVolatile(Toshi::TWString("")));
}

inline Toshi::TWString& GetOwnText(const Toshi::TGUIWidget& widget)
{
	return widget.GetParameter(0).GetTLString().GetVolatileString();
}

template <class Value> void FormatText(const Toshi::TGUIWidget& widget, const Toshi::TWString& format, Value value)
{
	GetOwnText(widget).Format(format.GetString(0), value);
}

inline Toshi::TGUIWidget* FindNumberedChild(const Toshi::TGUIWidget& widget, const char* format, int number)
{
	Toshi::TCString name;
	name.Format(format, number);
	return widget.FindNamedChild(Toshi::TSystem::GetCStringPool()->Get(name));
}

} // namespace jpog

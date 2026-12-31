#include "game/AGUIMenu.h"

#include "game/AMissionController.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AGUIMenu, PGUIMenuTree)

namespace
{

constexpr unsigned int STATE_USABLE = TGUIWidget::STATE_VISIBLE | TGUIWidget::STATE_ENABLED;

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

const char* GetCharacters(const TPCString& name)
{
	return name.GetCString().GetString(0);
}

// What an item is called: "ParkManager", or "ParkManager_Build" in that menu.
TCString MakeFullName(const TPCString& menuName, const TPCString& name)
{
	TCString fullName;
	fullName.Format("%s_%s", GetCharacters(menuName), GetCharacters(name));
	return fullName;
}

// The texts of an item in the language file.
struct ItemTexts
{
	explicit ItemTexts(const TCString& fullName)
	{
		const auto getHint = [&](const char* format)
		{
			TCString identifier;
			identifier.Format(format, fullName.GetString(0));
			return TSystem::GetLocale()->GetOptional(identifier.GetString(0));
		};
		m_aHints[AGUIMenuItem::HINT_SITE_B] = getHint("Menu_%s_Tip_SiteB");
		m_aHints[AGUIMenuItem::HINT_PARK] = getHint("Menu_%s_Tip");
		if (m_aHints[AGUIMenuItem::HINT_SITE_B] == TLString())
			m_aHints[AGUIMenuItem::HINT_SITE_B] = m_aHints[AGUIMenuItem::HINT_PARK];
	}
	TLString m_aHints[AGUIMenuItem::HINT_COUNT];
};

TCString GetTextName(const TCString& fullName)
{
	TCString name;
	name.Format("Menu_%s", fullName.GetString(0));
	return name;
}

TLString GetText(const TCString& fullName)
{
	return TSystem::GetLocale()->Get(GetTextName(fullName).GetString(0));
}

template <class Function> void ForEachChild(const PGUIMenuTreeItem& parent, Function function)
{
	const auto& children = parent.GetChildren();
	for (PGUIItemData* child = children.Begin(); child != children.End(); child = child->Next())
		function(static_cast<AGUIMenuItem&>(*child));
}

void ResolveUnitsBelow(const PGUIMenuTreeItem& parent)
{
	ForEachChild(parent,
	             [](AGUIMenuItem& item)
	             {
		             PPropertyValue& text = item.GetParameterValues()[0];
		             if (item.GetType() == AGUIMenuItem::ITEM_UNIT && text.GetTLString().GetLocalisedString().IsEmpty())
		             {
			             const AUnitFactoryUnitType* type =
			                 AUnitManager::GetUnitManager()->GetUnitType(item.GetCommand());
			             item.AddState(STATE_USABLE);
			             text = PPropertyValue(type ? type->GetScreenName() : TLString());
		             }
		             ResolveUnitsBelow(item);
	             });
}

void RefreshHintsBelow(const PGUIMenuTreeItem& parent, AGUIMenuItem::HintTypes type)
{
	ForEachChild(parent,
	             [type](AGUIMenuItem& item)
	             {
		             item.SetHintType(type);
		             RefreshHintsBelow(item, type);
	             });
}

} // namespace

AGUIMenu::AGUIMenu() = default;
AGUIMenu::~AGUIMenu() = default;

bool AGUIMenu::Load(const char* file, PGUIMenuTreeItemStyle* style, PGUIMenuTreeItemStyle* styleWithoutIcon)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString(file), properties))
		return false;
	const TPCString menuBlock = Name("menu");
	for (auto property = properties.Begin(); property != properties.End(); ++property)
	{
		const TPCString& menuName = property->GetName().GetSubName();
		if (property->GetName().GetName() != menuBlock || !property->GetValue()->IsType(PPropertyValue::TYPE_PROPS))
			return false;
		const TLString text = GetText(menuName.GetCString());
		PGUIMenuTreeItem* menu = GetRootItem()->FindChildItem(text, false);
		if (!menu)
		{
			menu = new AGUIMenuItem(style, menuName, ItemTexts(menuName.GetCString()).m_aHints, PPropertyValue(text),
			                        PPropertyValue(), AGUIMenuItem::ITEM_MENU, STATE_USABLE);
			GetRootItem()->AddItem(menu);
		}
		LoadMenu(property->GetValue()->GetProperties(), menuName, menu, style, styleWithoutIcon);
	}
	return true;
}

bool AGUIMenu::LoadMenu(PProperties* properties, const TPCString& menuName, PGUIMenuTreeItem* parent,
                        PGUIMenuTreeItemStyle* style, PGUIMenuTreeItemStyle* styleWithoutIcon)
{
	const TPCString submenuBlock = Name("submenu");
	const TPCString command = Name("command");
	const TPCString dialog = Name("dialog");
	const TPCString unit = Name("unit");
	const TPCString label = Name("label");
	for (auto property = properties->Begin(); property != properties->End(); ++property)
	{
		const TPCString& kind = property->GetName().GetName();
		const PPropertyValue& value = *property->GetValue();
		const bool isSubmenu = kind == submenuBlock;
		if (!value.IsType(isSubmenu ? PPropertyValue::TYPE_PROPS : PPropertyValue::TYPE_TPCSTRING))
			return false;
		// A label has its text as the value, and a name only for its picture.
		const TPCString name = isSubmenu || kind == label ? property->GetName().GetSubName() : value.GetTPCString();
		const TCString fullName = MakeFullName(menuName, name);
		Toshi::TGUITextureSection* icon = jpog::FindTextureSection(Name(GetTextName(fullName).GetString(0)));
		PGUIMenuTreeItemStyle* itemStyle = icon ? style : styleWithoutIcon;
		if (kind == label)
		{
			const TLString text =
			    TSystem::GetLocale()->GetTemporary(Toshi::TWString(GetCharacters(value.GetTPCString())));
			parent->AddItem(new AGUIMenuItem(itemStyle, TPCString(), TLString(), PPropertyValue(text),
			                                 PPropertyValue(icon), AGUIMenuItem::ITEM_LABEL,
			                                 TGUIWidget::STATE_VISIBLE));
			continue;
		}

		ItemTexts texts(fullName);
		const auto addItem =
		    [&](const TPCString& itemCommand, const TLString& text, AGUIMenuItem::ItemType type, unsigned int state)
		{
			auto* item = new AGUIMenuItem(itemStyle, itemCommand, texts.m_aHints, PPropertyValue(text),
			                              PPropertyValue(icon), type, state);
			parent->AddItem(item);
			return item;
		};
		if (isSubmenu)
		{
			const TLString text = GetText(fullName);
			PGUIMenuTreeItem* submenu = parent->FindChildItem(text, false);
			if (!submenu)
				submenu = addItem(Name(fullName.GetString(0)), text, AGUIMenuItem::ITEM_MENU, STATE_USABLE);
			LoadMenu(value.GetProperties(), menuName, submenu, style, styleWithoutIcon);
		}
		else if (kind == command)
		{
			addItem(name, GetText(fullName), AGUIMenuItem::ITEM_COMMAND, STATE_USABLE);
		}
		else if (kind == dialog)
		{
			// It is called like the dialog's title.
			TGUIWidget* widget = jpog::GetGUIInterface()->FindTopLevelInstance(name, 0);
			TGUIWidget* heading = widget ? widget->FindNamedChild("Heading") : nullptr;
			if (!heading)
				return false;
			addItem(name, heading->GetParameter(0).GetTLString(), AGUIMenuItem::ITEM_DIALOG, STATE_USABLE);
		}
		else if (kind == unit)
		{
			AUnitManager* units = AUnitManager::GetUnitManager();
			const AUnitFactoryUnitType* type = units ? units->GetUnitType(name) : nullptr;
			addItem(name, type ? type->GetScreenName() : TLString(), AGUIMenuItem::ITEM_UNIT,
			        TGUIWidget::STATE_VISIBLE | (type ? TGUIWidget::STATE_ENABLED : 0u));
		}
		else
		{
			return false;
		}
	}
	return true;
}

// The original treats the root item as an AGUIMenuItem, which it isn't. Only its children are used.

void AGUIMenu::ResolveUnits()
{
	ResolveUnitsBelow(*GetRootItem());
}

void AGUIMenu::ResolveUnits(AGUIMenuItem* parent)
{
	ResolveUnitsBelow(*parent);
}

void AGUIMenu::RefreshHints()
{
	const bool isSiteB = AMissionController::GetInstance()->IsMissionSiteB(-1);
	RefreshHintsBelow(*GetRootItem(), isSiteB ? AGUIMenuItem::HINT_SITE_B : AGUIMenuItem::HINT_PARK);
}

void AGUIMenu::RefreshHints(AGUIMenuItem* parent, AGUIMenuItem::HintTypes type)
{
	RefreshHintsBelow(*parent, type);
}

AGUIMenuItem* AGUIMenu::FindItemByCommand(const TPCString& command, bool isRecursive)
{
	AGUIMenuItem* found = nullptr;
	ForEachChild(*GetRootItem(),
	             [&](AGUIMenuItem& menu)
	             {
		             if (!found && menu.GetCommand() == command)
			             found = &menu;
		             if (!found && isRecursive)
			             found = menu.FindChildItem(command, true);
	             });
	return found;
}

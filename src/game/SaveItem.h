#pragma once

#include "pguicore/PGUIItemData.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TLocale.h"

namespace jpog
{

constexpr int TEXT_NEW_SAVE = 0x4C8D; // the first item, for a new file

// An item of the list of ALoadSaveState.
class SaveItem : public PGUIItemData
{
public:
	SaveItem(const Toshi::TLString& name, int number)
	    : PGUIItemData(1, Toshi::TGUIWidget::STATE_ENABLED | Toshi::TGUIWidget::STATE_VISIBLE), m_oName(name),
	      m_iNumber(number)
	{
		GetParameterValues()[0] = PPropertyValue(name);
	}

	Toshi::TLString m_oName;
	int m_iNumber; // unused
};

} // namespace jpog

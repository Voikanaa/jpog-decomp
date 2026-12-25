#include "game/DNAItemPanel.h"

#include "game/ADNAManager.h"
#include "game/ALocale.h"
#include "game/AMessagePopupState.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "game/WidgetText.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWidgetAction.h"

using Toshi::TGUIWidget;
using Toshi::TLString;

namespace
{

constexpr int TEXT_QUALITY = 0x1089;
constexpr float POPUP_TIME = 60.0f; // unused, as they aren't timed
constexpr float RATING_MAX = 5.0f;  // the slider covers the stars from the right

const ADinoInfo& GetSpecies(const ADNAItem& item)
{
	return *AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(item.GetDinoIndex());
}

} // namespace

jpog::DNAItemData::DNAItemData(ADNAItem* item, const TLString& text, Toshi::TGUITextureSection* icon,
                               unsigned int state)
    : PGUIItemData(2, state), m_pItem(item)
{
	GetParameterValues()[0].SetTLString(text);
	GetParameterValues()[1].SetTObject(icon);
}

ADNAItem* jpog::GetSelectedDNAItem(PGUIListBox& list)
{
	const auto* data = static_cast<DNAItemData*>(list.GetSelectedItem());
	return data != nullptr ? data->m_pItem : nullptr;
}

int jpog::GetNeighbourUID(const ADNAItem& item, int uid)
{
	const Toshi::TNodeList<ADNAItem>* items = item.List();
	if (items == nullptr)
		return uid;
	if (item.Next() != items->End())
		return item.Next()->GetUID();
	return item.Prev() != items->End() ? item.Prev()->GetUID() : uid;
}

jpog::DNAItemPanel::DNAItemPanel(const PGUIDialog& dialog)
    : pEra(dialog.FindNamedChild("ItemEra")), pLocation(dialog.FindNamedChild("ItemLocation")),
      pQuality(dialog.FindNamedChild("ItemQuality")), pQualityLabel(dialog.FindNamedChild("ItemQualityLabel")),
      pDiet(dialog.FindNamedChild("ItemDiet")), pName(dialog.FindNamedChild("ItemName")),
      pValue(dialog.FindNamedChild("ItemValue")),
      pRating(static_cast<PGUISliderBar*>(dialog.FindNamedChild("ItemRating"))),
      pHeading(dialog.FindNamedChild("CurrentHeading")), pDNA(dialog.FindNamedChild("CurrentDNA")),
      pLifespan(dialog.FindNamedChild("CurrentLifespan"))
{
	GiveText(*pValue);
	GiveText(*pDNA);
	GiveText(*pLifespan);
}

void jpog::DNAItemPanel::Clear()
{
	for (TGUIWidget* widget : {pEra, pLocation, pQuality, pQualityLabel, pDiet, pName, pValue, pDNA, pLifespan})
		widget->SetParameter(0, TLString());
}

void jpog::DNAItemPanel::ShowOrigin(const ADNAItem& item)
{
	pEra->SetParameter(0, GetSpecies(item).GetPeriodName());
	pLocation->SetParameter(0, item.GetLocationName());
	pQuality->SetParameter(0, ADinoConstants::GetItemScoreName(item.GetQuality()));
	pQualityLabel->SetParameter(0, Toshi::TSystem::GetLocale()->Get(TEXT_QUALITY));
}

void jpog::DNAItemPanel::ShowSpecies(const ADNAItem& item)
{
	const ADinoInfo& dino = GetSpecies(item);
	pDiet->SetParameter(0, dino.GetDietName());
	pName->SetParameter(0, dino.GetScreenName());
	FormatText(*pDNA, Toshi::TWString("%d%%"), static_cast<int>(dino.GetDNALevel()));
	ALocale::FormatTime(dino.GetLifeSpan(), GetOwnText(*pLifespan));
	pHeading->SetState(TGUIWidget::STATE_VISIBLE, true);
	pRating->SetCurrentValue(RATING_MAX - static_cast<float>(dino.GetWorth()));
}

void jpog::DNAItemPanel::ShowNoSpecies(const TLString& name)
{
	pDiet->SetParameter(0, TLString());
	pName->SetParameter(0, name);
	pHeading->SetState(TGUIWidget::STATE_VISIBLE, false);
	pRating->SetCurrentValue(RATING_MAX);
}

void jpog::DeleteWidgetAction(TGUIWidget& widget, Toshi::TGUIWidgetAction* action)
{
	widget.GetActionList().Remove(action);
	delete action;
}

void jpog::ShowPopup(int heading, int message)
{
	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	GetRootStateController().GetCurrentGameState().TransferControl(new AMessagePopupState(
	    locale->Get(heading), locale->Get(message), true, AGUICommands::COMMAND_OK, AGUICommands::COMMAND_NONE,
	    AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, POPUP_TIME));
}

void jpog::SetDialogHint(int textID)
{
	const TLString hint = textID != 0 ? ALocale::FormatTags(Toshi::TSystem::GetLocale()->Get(textID)) : TLString();
	GetRootStateController().GetCurrentGameState().GetHUDState().SetHintMessage(hint, 0.0f);
}

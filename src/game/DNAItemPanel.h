#pragma once

#include "game/ADNAItem.h"
#include "game/AGUICommands.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUISliderBar.h"

namespace Toshi
{
class TGUIWidgetAction;
} // namespace Toshi

// What the dialogs of the fossils that the park has and can buy share (our helpers).
namespace jpog
{

// An item of the list "ItemList".
class DNAItemData : public PGUIItemData
{
public:
	DNAItemData(ADNAItem* item, const Toshi::TLString& text, Toshi::TGUITextureSection* icon, unsigned int state);

	ADNAItem* m_pItem; // null in the item that says how large the others are
};

ADNAItem* GetSelectedDNAItem(PGUIListBox& list); // or null
// The item that is selected when this one has gone: the next, or the one before it. `uid` if there is none.
int GetNeighbourUID(const ADNAItem& item, int uid);

// The widgets that describe an item.
struct DNAItemPanel
{
	explicit DNAItemPanel(const PGUIDialog& dialog);

	void Clear();
	void ShowOrigin(const ADNAItem& item); // the period, the place and the quality
	void ShowSpecies(const ADNAItem& item);
	void ShowNoSpecies(const Toshi::TLString& name); // for all but fossils

	Toshi::TGUIWidget* pEra;
	Toshi::TGUIWidget* pLocation;
	Toshi::TGUIWidget* pQuality;
	Toshi::TGUIWidget* pQualityLabel;
	Toshi::TGUIWidget* pDiet;
	Toshi::TGUIWidget* pName;
	Toshi::TGUIWidget* pValue;
	PGUISliderBar* pRating;
	Toshi::TGUIWidget* pHeading; // of the next two
	Toshi::TGUIWidget* pDNA;
	Toshi::TGUIWidget* pLifespan;
};

void DeleteWidgetAction(Toshi::TGUIWidget& widget, Toshi::TGUIWidgetAction* action);
void ShowPopup(int heading, int message); // of the locale; with "OK"
// Shows a hint while a dialog is open; 0 for none.
void SetDialogHint(int textID);

} // namespace jpog

#pragma once

#include "game/ADinopediaDialog.h"
#include "game/PushButtonListener.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCStringPool.h"

class PGUIButton;
class PGUIListBox;

namespace Toshi
{
class PGUIItemChangeEvent;
class TGUITextureSection;
class TGUIWidget;
} // namespace Toshi

namespace jpog
{
struct SpeciesList;
}

// The pages of the Dinopedia about the species (SimJP.exe).

// A list of the four kinds of dinosaurs (small and large, herbivores and carnivores), and pictures of the species of
// the chosen one, four at a time.
class ADinopediaSpeciesListDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

	friend struct jpog::SpeciesList;

public:
	// What Data/GUI/Dinoped.ini says about a species.
	struct ADinoNotes
	{
		signed char cPopularity = 0; // stars
		signed char cLength = 0;     // in metres
		Toshi::TPCString type;       // "Unit_acro", also the name of the text with its name
		Toshi::TLString era;
		Toshi::TLString diet;
		Toshi::TLString digs1; // where its fossils are
		Toshi::TLString digs2; // or empty
		Toshi::TLString rarity;
		Toshi::TLString prey; // or friends, for a herbivore
		Toshi::TLString security;
		Toshi::TLString facts;
		Toshi::TLString meaning; // of its name
	};

	ADinopediaSpeciesListDialog();
	~ADinopediaSpeciesListDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	DINOPEDIA_TYPE GetType() const override;
	const Toshi::TClass& GetNextDialog() const override;
	void HandleUp() override;   // to the list
	void HandleDown() override; // to the pictures
	void HandleLeft() override; // to another kind or species
	void HandleRight() override;

	// The chosen species.
	static Toshi::TGUITextureSection* TSTDCALL GetCurrentTexture();
	static const ADinoNotes& TSTDCALL GetCurrentNotes();
	static void TSTDCALL SetCurrentNotes(int index);

	static void TSTDCALL LoadNotes(); // only if no other page has them
	static void TSTDCALL UnloadNotes();

	static bool TSTDCALL OnScrollLeft(ADinopediaSpeciesListDialog* dialog, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnScrollRight(ADinopediaSpeciesListDialog* dialog, PGUIPushButton* button,
	                                   Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnDinoSelect(ADinopediaSpeciesListDialog* dialog, PGUIButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnMoreAction(ADinopediaSpeciesListDialog* dialog, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnRowChange(ADinopediaSpeciesListDialog* dialog, PGUIListBox* list,
	                                 Toshi::PGUIItemChangeEvent* event);

private:
	static constexpr int SPECIES_COUNT = 25;
	static constexpr int TYPE_COUNT = 4;
	static constexpr int MAX_TYPE_SPECIES = 10;
	static constexpr int VIEW_COUNT = 4;

	static int TSTDCALL LoadDinoNotes(const char* file); // how many species there are
	void UpdateDinos(bool isLeft);                       // the original doesn't use the parameter

	static const int s_aDinoTypes[TYPE_COUNT][MAX_TYPE_SPECIES]; // the numbers of the species, up to -1
	static const int s_aDinoInTypes[TYPE_COUNT];                 // how many
	static Toshi::TGUITextureSection* s_aDinoTextures[SPECIES_COUNT];
	static ADinoNotes s_aDinoNotes[SPECIES_COUNT];
	static int s_iCurNotes;     // the chosen species
	static int s_iCurSlot;      // the row of the list
	static int s_iCurType;      // the kind that the pictures show
	static int s_iCurPos;       // the chosen one of the kind
	static int s_iCurHighlight; // and its picture
	static int s_iLoadCount;

	jpog::PushButtonListener<ADinopediaSpeciesListDialog> m_oScrollLeftListener;
	jpog::PushButtonListener<ADinopediaSpeciesListDialog> m_oScrollRightListener;
	// The original makes them when the page opens.
	Toshi::TListener<ADinopediaSpeciesListDialog, PGUIButton, Toshi::TGUIActionEvent> m_aSelectListeners[VIEW_COUNT];
	jpog::PushButtonListener<ADinopediaSpeciesListDialog> m_oMoreListener;
	Toshi::TListener<ADinopediaSpeciesListDialog, PGUIListBox, Toshi::PGUIItemChangeEvent> m_oRowListener;
	Toshi::TGUIWidget* m_apViews[VIEW_COUNT] = {}; // the pictures, which are buttons
	Toshi::TGUIWidget* m_apButtons[VIEW_COUNT] = {};
	Toshi::TGUIWidget* m_apPanels[VIEW_COUNT] = {}; // around them; one is selected
	Toshi::TGUIWidget* m_pName = nullptr;           // of the chosen species, and more about it
	Toshi::TGUIWidget* m_pPopulation = nullptr;
	Toshi::TGUIWidget* m_pDNA = nullptr;
	Toshi::TGUIWidget* m_pDigs1 = nullptr;
	Toshi::TGUIWidget* m_pDigs2 = nullptr;
	PGUIListBox* m_pTypeList = nullptr;
	Toshi::TGUIWidget* m_pPicture = nullptr;
	Toshi::TGUIWidget* m_pScrollLeft = nullptr;
	Toshi::TGUIWidget* m_pScrollRight = nullptr;
	bool m_bChoosingDino = false; // rather than the kind
};

// About the species that was chosen in the list.
class ADinopediaSpeciesDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaSpeciesDialog();
	~ADinopediaSpeciesDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;
	DINOPEDIA_TYPE GetType() const override;

private:
	Toshi::TGUIWidget* m_pPicture = nullptr;
};

// How large they are: only the picture behind the dialog.
class ADinopediaSizeDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaSizeDialog();
	~ADinopediaSizeDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	DINOPEDIA_TYPE GetType() const override;
};

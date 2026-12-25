#pragma once

#include "game/AModalDialogState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TMap.h"

// Pooled texts are equal only if they are the same.
template <> struct Toshi::TComparator<Toshi::TPWString>
{
	static int Compare(const TPWString& a, const TPWString& b) { return a.Compare(b); }
};

// Shows a page of the Dinopedia (SimJP.exe). A state for each page that the player came through is below it.
class ADinopediaState : public AModalDialogState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaState(); // the first page
	explicit ADinopediaState(const Toshi::TClass* dialogClass);
	// What it says about a species or a place with fossils, by its name.
	ADinopediaState(const Toshi::TClass* dialogClass, const Toshi::TLString& subject);
	~ADinopediaState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool ParentAllowed(ARootState& parent) override; // all

private:
	struct AContextData
	{
		const char* szSubject; // the name of its text
		int iPage;             // or the number of the species
	};
	using ContextPages = Toshi::TMap<Toshi::TPWString, int, Toshi::TComparator<Toshi::TPWString>>;

	void SetHUDCommands(int type); // an ADinopediaDialog::DINOPEDIA_TYPE, or -1 for that of the dialog
	void CreateContextPages();

	static AContextData s_aContextData[];
	static ContextPages s_oContextPages;

	int m_iPage = 0;                     // to turn to
	bool m_bUnloadedGameLibrary = false; // to load it again
};

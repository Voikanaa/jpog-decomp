#pragma once

#include "game/ARootState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TSortedArray.h"

#include <cstdint>
#include <memory>

class AMessagePopup;
class PGUIDialog;
class PGUIItemData;
class PGUIListBox;
class PGUISliderBar;

namespace jpog::test
{
struct LoadSaveAccess;
} // namespace jpog::test

// What the dialogs for saved games share (SimJP.exe): the list of the games, questions, and a progress bar that nothing
// uses. ALoadSaveStateWin is the only kind, and the one that CreateState returns.
class ALoadSaveState : public ARootState
{
	friend struct jpog::test::LoadSaveAccess;

public:
	enum Mode : unsigned int // our names
	{
		MODE_LOAD = 1,
		MODE_SAVE = 2,
		MODE_NO_LIST = 4,
		MODE_IN_PARK = 8, // the game goes on below the state
		MODE_LOADING = 0x20,
		MODE_QUESTION = 0x80, // a popup waits for the answer
		MODE_POPUP = 0x100,
		MODE_OVERWRITE = 0x200, // what the question is about
		MODE_DELETE = 0x400,
		MODE_LOADED = 0x8000
	};

	ALoadSaveState();
	explicit ALoadSaveState(unsigned int mode);
	~ALoadSaveState() override;

	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static ALoadSaveState* TSTDCALL CreateState(unsigned int mode);

	// Each draws a frame at once.
	static void TSTDCALL StartProgress(float maximum);
	static void TSTDCALL UpdateProgress(float amount);
	static void TSTDCALL FinishProgress();

protected:
	// A file with a saved game. The names of the members are ours.
	struct ASaveHeader
	{
		bool m_b0 = false; // unused
		bool m_b1 = false;
		Toshi::TLString m_oName; // of the file, without its extension
		Toshi::TLString m_oType; // the mission
		PGUIItemData* m_pItem = nullptr;
		int m_i10 = 0; // unused
		int m_iYear = 0;
		int m_iMonth = 0;
		int m_iMoney = 0;
		int m_i20 = 0;          // unused
		float m_fRating = 0.0f; // of the park, up to 5 stars
		int m_i28 = 0;
		std::uint64_t m_uiDate = 0; // when the file was written
	};
	// The newest game comes first.
	struct ASaveSortFunctor
	{
		static int Compare(ASaveHeader* const& a, ASaveHeader* const& b)
		{
			return a->m_uiDate < b->m_uiDate ? 1 : (a->m_uiDate == b->m_uiDate ? 0 : -1);
		}
	};

	// `message` with up to four buttons. With `drawsNow` the next frame is drawn at once.
	virtual void DisplayPopup(Toshi::TLString& heading, Toshi::TLString message,
	                          AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
	                          AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4,
	                          bool showsProgress, bool drawsNow);
	virtual void RemovePopup(bool drawsNow);
	virtual int RefreshGameList(); // finds the files; returns their number
	virtual void UpdateInfoPanel(const Toshi::TLString& name);
	virtual void FillGameList();

	void ClearMode(unsigned int mode);
	void SetMode(unsigned int mode);
	unsigned int GetMode();
	ASaveHeader* FindSaveHeader(const Toshi::TLString& name);
	bool DeleteSaveHeader(const Toshi::TLString& name);
	Toshi::TWString CreateSaveName(); // the kind of game with the date and time, and a number if there is one already
	static void DeleteSaveHeaders();  // our name

	static const char* const s_csSaveName; // unused
	static PGUISliderBar* s_pProgress;
	static float s_fLastUpdate;
	static float s_fProgress;
	static int s_iSaveSize; // nothing sets it, so UpdateProgress does nothing
	static Toshi::TSortedArray<ASaveHeader*, ASaveSortFunctor> s_oSaveHeaders;

	JPOG_DECLARE_GAME_CLASS()

protected:
	// Our names. The GUI interface owns the widgets.
	PGUIDialog* m_pDialog = nullptr;
	std::unique_ptr<AMessagePopup> m_pPopup;
	PGUIListBox* m_pList = nullptr;
	Toshi::TGUIWidget* m_pInfoPanel = nullptr;
	Toshi::TGUIWidget* m_pMoney = nullptr;
	Toshi::TGUIWidget* m_pYear = nullptr;
	Toshi::TGUIWidget* m_pMonth = nullptr;
	PGUISliderBar* m_pStars = nullptr;
	Toshi::TGUIWidget* m_pGameType = nullptr;
	Toshi::TGUIWidget* m_pHeading = nullptr;
	Toshi::TLString m_oSelectedName;
	AGUICommands::eSimJPCommandEnum m_eAnswer = AGUICommands::COMMAND_NOT_FOUND;
	unsigned int m_uiMode = MODE_LOAD;
};

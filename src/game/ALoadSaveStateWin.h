#pragma once

#include "game/ALoadSaveState.h"
#include "toshi/kernel/TEvent.h"

class PGUIPushButton;

namespace Toshi
{
class PGUIItemChangeEvent;
class TFileSystem;
class TGUIActionEvent;
} // namespace Toshi

// The dialog "LoadSaveGame" (SimJP.exe): the games in the folder "Data\SaveGame", to load one, save the current one or
// delete one.
class ALoadSaveStateWin : public ALoadSaveState
{
	friend struct jpog::test::LoadSaveAccess;

public:
	ALoadSaveStateWin();
	explicit ALoadSaveStateWin(unsigned int mode);
	~ALoadSaveStateWin() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static void TSTDCALL SaveAsText(bool isText);
	static bool TSTDCALL OnRowChange(ALoadSaveStateWin* state, PGUIListBox* list, Toshi::PGUIItemChangeEvent* event);
	static bool TSTDCALL OnDeleteButton(ALoadSaveStateWin* state, PGUIPushButton* button,
	                                    Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnSelectButton(ALoadSaveStateWin* state, PGUIPushButton* button,
	                                    Toshi::TGUIActionEvent* event);

protected:
	int RefreshGameList() override;

	JPOG_DECLARE_GAME_CLASS()

	void UpdateInfoPanel(const Toshi::TLString& name) override;
	void UpdateHeaderInfo(const Toshi::TLString& name, ASaveHeader& header); // reads it from the file
	void DeleteGame();
	void SaveGame();
	void HandleSelect();                       // loads or saves, or asks first
	bool LoadGame();                           // our name; whether this state was deleted
	void Ask(int question, unsigned int mode); // our name

	static bool m_bSaveAsText;

	Toshi::TListener<ALoadSaveStateWin, PGUIListBox, Toshi::PGUIItemChangeEvent> m_oRowListener;
	Toshi::TListener<ALoadSaveStateWin, PGUIPushButton, Toshi::TGUIActionEvent> m_oSelectListener;
	Toshi::TListener<ALoadSaveStateWin, PGUIPushButton, Toshi::TGUIActionEvent> m_oDeleteListener;
	Toshi::TGUIWidget* m_pSelectButton = nullptr;
	Toshi::TGUIWidget* m_pDeleteButton = nullptr;
	Toshi::TFileSystem* m_pFileSystem = nullptr;
};

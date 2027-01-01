#pragma once

#include "game/AFrontEndDialogState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

class PGUIButton;
class PGUIListBox;

namespace Toshi
{
class PGUIItemChangeEvent;
class TGUIActionEvent;
} // namespace Toshi

// The dialog "FrontEndScenario" with the missions or the exercises (SimJP.exe).
class AFrontEndScenarioState : public AFrontEndDialogState
{
public:
	AFrontEndScenarioState();
	~AFrontEndScenarioState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override;

	static void TSTDCALL SetMissionMode(bool isMissionMode); // for all: the missions instead of the exercises
	static bool TSTDCALL OnRowChange(AFrontEndScenarioState* state, PGUIListBox* list,
	                                 Toshi::PGUIItemChangeEvent* event);

	JPOG_DECLARE_GAME_CLASS()

	static bool TSTDCALL OnStartEvent(AFrontEndScenarioState* state, PGUIButton* button, Toshi::TGUIActionEvent* event);
	void Start();
	void UpdatePreview(int mission);

	// Our names.
	int GetSelectedMission() const;
	void StartOrBeep();
	int FillList(); // returns the mission to show
	void ShowCompleted(int mission);
	void ShowKind(int mission);
	void ShowInfo(int mission);

	static bool s_bMissionMode;

	Toshi::TListener<AFrontEndScenarioState, PGUIListBox, Toshi::PGUIItemChangeEvent> m_oRowListener;
	Toshi::TListener<AFrontEndScenarioState, PGUIButton, Toshi::TGUIActionEvent> m_oStartListener;
	PGUIListBox* m_pList = nullptr;
	Toshi::TGUIWidget* m_pInfo = nullptr;
	Toshi::TGUIWidget* m_pCompleted = nullptr; // the original leaves these two undefined
	Toshi::TGUIWidget* m_pKind = nullptr;
	int m_iFirstMission = -1; // the first one in the list of the missions
};

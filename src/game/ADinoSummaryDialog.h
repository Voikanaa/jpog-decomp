#pragma once

#include "game/ADNAManager.h"
#include "game/AGameDialog.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

class PGUITableBox;

namespace Toshi
{
class PGUIRowChangeEvent;
class PGUIRowSelectEvent;
class TGUIWidgetAction;
} // namespace Toshi

// The species that the park has dinosaurs or DNA of (SimJP.exe).
class ADinoSummaryDialog : public AGameDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinoSummaryDialog();
	~ADinoSummaryDialog() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	void SelectSpecies(const ADinoInfo* species);

protected:
	void UpdateFields() override;
	void RefreshTable();

	// These always give true.
	bool OnInfoAction();
	bool OnGotoAction(); // selects a dinosaur of the species
	static bool TSTDCALL OnRowChange(ADinoSummaryDialog* dialog, PGUITableBox* table, Toshi::PGUIRowChangeEvent* event);
	static bool TSTDCALL OnRowSelect(ADinoSummaryDialog* dialog, PGUITableBox* table, Toshi::PGUIRowSelectEvent* event);
	static bool TSTDCALL OnSequencingCompleted(ADinoSummaryDialog* dialog, ADNAManager* manager,
	                                           ADNAManager::SequencingCompletedEvent* event); // does nothing

private:
	PGUITableBox* m_pTable;
	Toshi::TGUIWidgetAction* m_pInfoAction;
	Toshi::TGUIWidgetAction* m_pGotoAction;
	float m_fRefreshTime = 0.0f; // since the table was made
	Toshi::TListener<ADinoSummaryDialog, PGUITableBox, Toshi::PGUIRowChangeEvent> m_oRowChangeListener;
	Toshi::TListener<ADinoSummaryDialog, PGUITableBox, Toshi::PGUIRowSelectEvent> m_oRowSelectListener;
	Toshi::TListener<ADinoSummaryDialog, ADNAManager, ADNAManager::SequencingCompletedEvent> m_oSequencingListener;
};

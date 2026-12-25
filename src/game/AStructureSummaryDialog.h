#pragma once

#include "game/AGameDialog.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

class AUnit;
class AUnitBuilding;
class PGUITableBox;

namespace Toshi
{
class PGUIRowChangeEvent;
class PGUIRowSelectEvent;
class TGUIWidgetAction;
} // namespace Toshi

// The list of all buildings, with their profit and visitors (SimJP.exe).
class AStructureSummaryDialog : public AGameDialog
{
public:
	AStructureSummaryDialog();
	~AStructureSummaryDialog() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	void SelectStructure(const AUnit* structure);

	static bool TSTDCALL OnRowChange(AStructureSummaryDialog* dialog, PGUITableBox* table,
	                                 Toshi::PGUIRowChangeEvent* event);
	static bool TSTDCALL OnRowSelect(AStructureSummaryDialog* dialog, PGUITableBox* table,
	                                 Toshi::PGUIRowSelectEvent* event);

protected:
	class RowData;

	explicit AStructureSummaryDialog(const char* name);

	void UpdateFields() override;
	virtual void SetBuildingName(AUnitBuilding* building, PPropertyValue& value);
	virtual void SetBuildingStatusIcon(AUnitBuilding* building, PPropertyValue& value);
	virtual bool ShowBuilding(AUnitBuilding* building); // whether it is in the list
	virtual int GetNumColumns();
	virtual void SetRowData(AUnitBuilding* building, PPropertyValue** columns);

	RowData* CreateRowData(AUnitBuilding* building);
	void RefreshTable();
	// These always give true.
	bool OnInfoAction(); // does nothing
	bool OnGotoAction(); // shows the building and its dialog

	JPOG_DECLARE_GAME_CLASS()

	void Initialise();
	AUnitBuilding* GetSelected() const; // or null

	PGUITableBox* m_pTable = nullptr;
	Toshi::TGUIWidgetAction* m_pInfoAction = nullptr;
	Toshi::TGUIWidgetAction* m_pGotoAction = nullptr;
	Toshi::TListener<AStructureSummaryDialog, PGUITableBox, Toshi::PGUIRowChangeEvent> m_oRowChangeListener;
	Toshi::TListener<AStructureSummaryDialog, PGUITableBox, Toshi::PGUIRowSelectEvent> m_oRowSelectListener;
	float m_fRefreshTime = 0.0f; // since the table was made
};

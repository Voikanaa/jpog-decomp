#pragma once

#include "game/AFullScreenDialog.h"
#include "toshi/kernel/TEvent.h"

class PGUITableBox;

namespace Toshi
{
class PGUIRowChangeEvent;
class TGUITextureSection;
} // namespace Toshi

// The objectives of the mission, and which of them are done (SimJP.exe).
class AHeadOfficeObjectivesDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AHeadOfficeObjectivesDialog();
	~AHeadOfficeObjectivesDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	void UpdateFields() override;
	void RegenerateObjectives();

	static bool TSTDCALL OnRowChange(AHeadOfficeObjectivesDialog* dialog, PGUITableBox* table,
	                                 Toshi::PGUIRowChangeEvent* event); // does nothing

private:
	PGUITableBox* m_pTable;
	Toshi::TGUITextureSection* m_pTick;
	Toshi::TGUITextureSection* m_pNoTick;
	Toshi::TListener<AHeadOfficeObjectivesDialog, PGUITableBox, Toshi::PGUIRowChangeEvent> m_oRowListener;
};

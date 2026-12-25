#pragma once

#include "game/AFullScreenDialog.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{
class TGUIFocusChangeEvent;
class TGUIScreen;
class TGUIWidget;
} // namespace Toshi

// What the head office says about the last quarter (SimJP.exe).
class AHeadOfficePerformanceDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AHeadOfficePerformanceDialog();
	~AHeadOfficePerformanceDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override; // a new report every quarter

	void RefreshReport();

protected:
	void UpdateFields() override; // only with the report
	void UpdateSummaryType();
	void SetPanel(int panel); // does nothing

	static bool TSTDCALL OnFocusChange(AHeadOfficePerformanceDialog* dialog, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event); // likewise

private:
	Toshi::TGUIWidget* m_pPagePanel; // unused
	Toshi::TGUIWidget* m_pSummary;
	Toshi::TGUIWidget* m_pDateName;
	int m_iQuarter = -1; // of the report
	Toshi::TListener<AHeadOfficePerformanceDialog, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
};

#pragma once

#include "game/AUnitDialog.h"
#include "game/DeclareClass.h"

class ADialogField;
class ADinoInfo;
class PGUIRowData;
class PGUITableBox;

// The dialog of a visitor, with the species of dinosaurs that they have seen (Units.dll).
class AUnitVisitorDialog : public AUnitDialog
{
public:
	AUnitVisitorDialog();
	~AUnitVisitorDialog() override;

	JPOG_DECLARE_GAME_CLASS()

protected:
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;
	void AttachUnit(Toshi::TManagedPtr<AUnitProxy> unit) override;

	ADialogField* FindField(const char* name); // or null
	void RefreshDinoList();
	PGUIRowData* CreateDinoListRow(const ADinoInfo* species);
	PGUIRowData* CreateDinoListStarRatingBreak(int rating); // above the species with the rating

private:
	static const unsigned int sm_uiMaskInvalid;

	void ShowNewUnit(); // our name

	PGUITableBox* m_pDinoList; // our names
	float m_fRefreshTime = 0.0f;
	unsigned int m_uiShownMask = 0;
};

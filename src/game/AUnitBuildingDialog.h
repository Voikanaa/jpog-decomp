#pragma once

#include "game/AMessagePopupState.h"
#include "game/AUnitDialog.h"

class AUnitBuilding;

// The dialog of a building (SimJP.exe). It asks whether to repair the building if it is damaged.
class AUnitBuildingDialog : public AUnitDialog
{
public:
	explicit AUnitBuildingDialog(const char* name);
	explicit AUnitBuildingDialog(AUnitFactoryUnitType* type);
	~AUnitBuildingDialog() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Create() override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;
	void AttachUnit(Toshi::TManagedPtr<AUnitProxy> unit) override;

	// Offers to repair the building if the player has the money. With `onlyIfDamaged` nothing happens if it is fine;
	// else the message says that.
	void ShowMaintenancePopup(bool onlyIfDamaged);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// With the building that is linked to it.
	void GetBuildingHealth(AUnitBuilding* building, int& health, int& maximum);

	static bool TSTDCALL OnMaintenancePopupResponse(AUnitBuildingDialog* dialog, AMessagePopupState* popup,
	                                                AMessagePopupState::ResponseEvent* event);

	bool m_bIsDamageChecked = false;
	bool m_bWasPopupShown = false; // so that the dialog doesn't ask again when the next unit comes
	int m_iRepairCost = 0;
	Toshi::TListener<AUnitBuildingDialog, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oPopupListener;
};

#pragma once

#include "game/AGameDialog.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AResearchItem;
class AUnit;
class AUnitFactoryUnitType;

// A dialog about a unit (SimJP.exe): its fields show the unit's values.
class AUnitDialog : public AGameDialog
{
public:
	AUnitDialog();
	AUnitDialog(const char* name, AGUISystem::DialogLocation location);
	// The dialog that the type names as "GUIDialog" in the section "Unit" of its file, or that of its class
	// ("AUnitDinosaurDialog"), with the fields in the section "Dialog" and one for each upgrade.
	AUnitDialog(AUnitFactoryUnitType* type, AGUISystem::DialogLocation location);
	~AUnitDialog() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Create() override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	virtual void AttachUnit(Toshi::TManagedPtr<AUnitProxy> unit);
	virtual void DetachUnit();

protected:
	void GenerateAccessorCollection(AAccessorCollection& collection) override;
	void UpdateFields() override;

	// For what the research items improve in units of this type.
	void GenerateUpgradeFields(Toshi::TNodeList<AResearchItem>& items);
	// "2/5": the number of the unit, and how many there can be.
	void UpdateIdentifierField(ADialogField* field, AUnit* unit);
	void SetUnitType(AUnitFactoryUnitType* type);
	AUnitFactoryUnitType* GetUnitType();
	AUnit* GetAttachedUnit(); // or null

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AUnitFactoryUnitType* m_pUnitType = nullptr;

protected:
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
};

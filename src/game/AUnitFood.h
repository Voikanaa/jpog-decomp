#pragma once

#include "common/layout.h"
#include "game/AActiveUnit.h"

// Food on the ground, such as a bale of hay or a goat (SimJP.exe).
class AUnitFood : public AActiveUnit
{
public:
	AUnitFood();
	~AUnitFood() override;

	Toshi::TClass& GetClass() const override;

	static AUnitOrders* TSTDCALL StaticGetOrders();
	AUnitOrders* GetOrders() override;
	int GetTraitIndex(const Toshi::TCString& name) override;
	int GetNumTraits() const override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	bool OnCreate() override;
	void OnDestroy() override;

	void RefreshObject(); // after a change of the terrain's height
	void SetDispenserOwner(AUnit* dispenser);

	static Toshi::TClass m_sClass;

protected:
	void Imp_UpdateControl(float time) override;
	Toshi::TClass& GetSteerClass() const override;

	static void TSTDCALL InsertOrders();
	// Destroys the first `count` units of exactly this type that aren't in a building, or kills them.
	static void TSTDCALL DestroyOldestUnits(const Toshi::TClass& type, int count, bool isAtOnce);

	static AUnitOrders* ms_poUnitOrders;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const float scm_fHealthLeech;

	Toshi::TManagedPtr<AUnitProxy> m_pDispenser; // the building it came from, if any
};

JPOG_ASSERT_SIZE(AUnitFood, 0x214);

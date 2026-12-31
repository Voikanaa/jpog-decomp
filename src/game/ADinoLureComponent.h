#pragma once

#include "game/AAccessor.h"
#include "game/AUnitComponent.h"

class ABuildingParticles;

// A building that attracts dinosaurs with gas (SimJP.exe): either herbivores or carnivores, for ten days each time.
class ADinoLureComponent : public AUnitComponent
{
public:
	ADinoLureComponent();
	~ADinoLureComponent() override;

	Toshi::TClass& GetClass() const override;
	void Initialise(AUnit& owner, const PProperties* properties) override;
	void OnPostCreate() override;
	AAccessorTable* GetAccessorTable() override;

	// For the interface.
	virtual void GetEmitState(PPropertyValue& value);
	virtual void CanChangeEmitState(bool& canDecrease, bool& canIncrease);
	virtual void ModifyEmitState(const PPropertyValue& value); // the next, or the previous for 0 or less
	virtual void GetGasState(PPropertyValue& value);
	virtual void CanChangeGasState(bool& canDecrease, bool& canIncrease);
	virtual void ModifyGasState(const PPropertyValue& value); // for carnivores; 1 or more is for herbivores
	virtual void CanChangeDispenseState(bool& canDecrease, bool& canIncrease);
	virtual void ModifyDispenseState(const PPropertyValue& value);
	virtual void GetMonthlyCost(PPropertyValue& value);

	virtual void Command_EmitGas(); // at most once in a month
	virtual void Command_EmitGasNow();

	static AAccessorTable* TSTDCALL StaticGetAccessorTable();

	static Toshi::TClass m_sClass;

protected:
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	void Imp_UpdateControl(float time) override;

	virtual void EmitGas(); // if there is enough money

	// Whether enough months have passed. See the definition for its quirks.
	bool CheckMonth(const unsigned int& lastMonth, const unsigned int& month, const unsigned int& minMonths,
	                unsigned int& months);

private:
	enum EmitState : int // our names
	{
		EMIT_NEVER,
		EMIT_EACH_MONTH,
		EMIT_EACH_SECOND_MONTH,
		EMIT_AUTOMATIC, // when no dinosaurs that like it are near
		EMIT_STATE_COUNT
	};

	enum GasType : int // our names; not in the order of AUnit::LureType
	{
		GAS_HERBIVORES,
		GAS_CARNIVORES
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// Whether there are some that like the gas; while it is on they notice it. Also gives the squares of the distances
	// of the nearest and the farthest dinosaur of any kind.
	bool DinosaursInRange(float& nearest, float& farthest);
	void TurnOffLure();
	void FindParticleSystem();
	void SetParticlesActive(bool forHerbivores, bool forCarnivores); // our name

	int m_iEmitState = EMIT_AUTOMATIC;
	GasType m_eLureType = GAS_HERBIVORES;
	bool m_bLureIsOn = false;
	unsigned int m_uiLastMonthEmitted = 0;
	unsigned int m_uiLastEmittedYear = 0;
	float m_fDayLastEmitted = 0.0f;
	float m_fCheckTime = 0.0f;                           // since the last check; our name
	float m_fWaitTime = 0.0f;                            // without dinosaurs; our name
	ABuildingParticles* m_pHerbivoreParticles = nullptr; // of the building; our names
	ABuildingParticles* m_pCarnivoreParticles = nullptr;

	static AAccessorTable sm_oAccessorTable;
};

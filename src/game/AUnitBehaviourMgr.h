#pragma once

#include "game/AFSM.h"

// Has all state machines of the units and the functions that they can call (SimJP.exe). Names are compared without
// case.
class AUnitBehaviourMgr : public Toshi::TObject
{
public:
	AUnitBehaviourMgr();
	AUnitBehaviourMgr(const AUnitBehaviourMgr&) = delete;
	AUnitBehaviourMgr& operator=(const AUnitBehaviourMgr&) = delete;
	~AUnitBehaviourMgr() override;

	Toshi::TClass& GetClass() const override;

	void Create();

	// Before the machines are loaded. Gives the existing function if the name is known. `getConstant` can be null.
	AFunctionMap* RegisterBehaviourFn(const char* name, const AFnPtrWrapper& function,
	                                  AFunctionMap::GetConstant getConstant);

	// Loads a machine, if none with its name is loaded, for a behaviour of a type of unit; or for none, if `unit` is
	// empty. Does nothing if the file is wrong.
	void LoadBehaviour(const Toshi::TCString& unit, const Toshi::TCString& path, const Toshi::TCString& name,
	                   unsigned int behaviour);
	// Loads a machine that others call.
	void LoadBehaviourCallable(const Toshi::TCString& path, const Toshi::TCString& name);

	// Null if there is none.
	AUnitFSM* GetUnitFSM(const Toshi::TCString& unit);
	AFunctionMap* GetFunctionMap(const char* name);
	AFSM* GetFSM(const char* name);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TNodeList<AFunctionMap>* m_pFunctions;
	Toshi::TNodeList<AFSM>* m_pMachines;
	Toshi::TNodeList<AUnitFSM>* m_pUnits;
};

JPOG_ASSERT_SIZE(AUnitBehaviourMgr, 0x10);

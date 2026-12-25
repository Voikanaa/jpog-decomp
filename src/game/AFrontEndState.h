#pragma once

#include "common/abi.h"
#include "game/ARootState.h"

// A state outside a park: the splash screens and the menus (SimJP.exe). The front end's material
// libraries are loaded while there is one.
class AFrontEndState : public ARootState
{
public:
	AFrontEndState();
	~AFrontEndState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void OnInsertion() override;
	void OnRemoval() override;

protected:
	bool ParentAllowed(ARootState& parent) override; // not the park's states

	static int sm_iFERefCount; // the number of these states

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TScheduler.h"

// The task above those of the front end (SimJP.exe); does nothing of its own.
class AFrontEndController : public Toshi::TTask
{
public:
	AFrontEndController();
	AFrontEndController(const AFrontEndController&) = delete;
	AFrontEndController& operator=(const AFrontEndController&) = delete;
	~AFrontEndController() override;

	Toshi::TClass& GetClass() const override;
	bool OnCreate() override;
	void OnDestroy() override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_ASSERT_SIZE(AFrontEndController, 0x24);

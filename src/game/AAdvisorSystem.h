#pragma once

#include "toshi/kernel/TScheduler.h"

// An empty task (SimJP.exe).
class AAdvisorSystem : public Toshi::TTask
{
public:
	AAdvisorSystem();
	~AAdvisorSystem() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnCreate() override;
	void OnActivate() override;
	void OnDeactivate() override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

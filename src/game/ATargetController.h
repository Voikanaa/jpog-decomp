#pragma once

#include "toshi/kernel/TScheduler.h"

class ASaveData;

// The base class of the tasks that aim, such as a gun (SimJP.exe).
class ATargetController : public Toshi::TTask
{
public:
	ATargetController();
	~ATargetController() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

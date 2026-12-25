#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TScheduler.h"

// A task that only counts its time (SimJP.exe).
class AMainTask : public Toshi::TTask
{
public:
	AMainTask();
	AMainTask(const AMainTask&) = delete;
	AMainTask& operator=(const AMainTask&) = delete;
	~AMainTask() override;

	Toshi::TClass& GetClass() const override;
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;
	bool OnChildDying(const Toshi::TTask* child) override;
	void OnChildDied(const Toshi::TClass& type, const Toshi::TTask* child) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iUnused; // never set
	float m_fTime = 0.0f;
};
JPOG_ASSERT_SIZE(AMainTask, 0x2C);

#pragma once

#include "common/layout.h"
#include "toshi/kernel/TScheduler.h"

class AOptions;

// Saves the game every few seconds (SimJP.exe), in turn as Autosave1, Autosave2 and so on in Data\SaveGame.
class AAutosaveManager : public Toshi::TTask
{
public:
	AAutosaveManager();
	~AAutosaveManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;

	bool SerialiseOptions(AOptions& options);
	bool DeserialiseOptions(AOptions& options);

	static AAutosaveManager* TSTDCALL GetInstance();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static AAutosaveManager* s_pInstance;

	bool m_bIsRunning;
	float m_fLastSave;
	float m_fFrequency; // seconds between two saves; 0 for never
	float m_fTime;
	int m_iFileCount;
	int m_iFile; // the next one
};

JPOG_ASSERT_SIZE(AAutosaveManager, 0x3C);

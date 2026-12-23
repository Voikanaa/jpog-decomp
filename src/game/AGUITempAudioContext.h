#pragma once

#include "common/abi.h"
#include "toshi/gui/TGUIContexts.h"

// Plays the GUI's sounds through the game's sound manager (SimJP.exe).
class AGUITempAudioContext : public Toshi::TGUIAudioContext
{
public:
	AGUITempAudioContext();
	~AGUITempAudioContext() override;

	Toshi::TClass& GetClass() const override;
	void PlaySound(short sound) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AGUITempAudioContext, 4);

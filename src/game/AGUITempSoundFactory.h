#pragma once

#include "common/abi.h"
#include "toshi/gui/TGUIContexts.h"

// The sounds of the GUI's widgets (SimJP.exe): a number for ASoundManager per widget class and
// event, such as `PGUIButton[down]`. The original keeps them in a map it fills at startup.
class AGUITempSoundFactory : public Toshi::TGUISoundFactory
{
public:
	AGUITempSoundFactory();
	~AGUITempSoundFactory() override;

	Toshi::TClass& GetClass() const override;
	// Both return -1 for no sound.
	short GetSoundID(const PPropertyName& name) override;
	short FindSoundID(const PPropertyName& name) override;
	PPropertyName GetSoundName(short id) const override; // always empty, as the original

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

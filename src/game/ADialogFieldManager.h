#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TMap.h"
#include "toshi/kernel/strings/TCStringPool.h"

class PPropertyValue;

// How the fields of dialogs show the values of the game, by the names in the .gui files (SimJP.exe).
class ADialogFieldManager : public Toshi::TObject
{
public:
	ADialogFieldManager();
	~ADialogFieldManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	using ParamTransformFunction = void(TSTDCALL*)(const PPropertyValue& from, PPropertyValue& to);

	// The first function with a name stays.
	void AddParamTransformFunction(const Toshi::TPCString& name, ParamTransformFunction function);
	ParamTransformFunction FindParamTransformFunction(const Toshi::TPCString& name); // null if unknown

	static void TSTDCALL TranslateNegate(const PPropertyValue& from, PPropertyValue& to); // numbers only
	static void TSTDCALL TranslateFloatToInt(const PPropertyValue& from, PPropertyValue& to);
	static void TSTDCALL TranslateScale100(const PPropertyValue& from, PPropertyValue& to);
	// Texts for 0 to 1.
	static void TSTDCALL TranslateDurationDescription(const PPropertyValue& from, PPropertyValue& to);
	static void TSTDCALL TranslateFrequencyDescription(const PPropertyValue& from, PPropertyValue& to);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TMap<Toshi::TPCString, ParamTransformFunction, Toshi::TPCString::Comparator> m_oFunctions;
};

JPOG_ASSERT_SIZE(ADialogFieldManager, 0x14);

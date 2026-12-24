#pragma once

#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TMap.h"
#include "toshi/kernel/strings/TCStringPool.h"

// Which features of the game the player can use, by name (SimJP.exe): a mission has to allow them, and research makes
// them available. Every change is thrown as an event.
class AFeatureInfo : public Toshi::TObject
{
public:
	enum : unsigned int // our names
	{
		FEATURE_NOT_ALLOWED = 1,
		FEATURE_NOT_AVAILABLE = 2
	};
	struct FeatureChangeEvent
	{
		unsigned int m_uiFlags;
		Toshi::TPCString m_sName;
	};

	AFeatureInfo();
	~AFeatureInfo() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void SetFeatureAllowed(const Toshi::TPCString& name, bool isAllowed);
	void SetFeatureAvailable(const Toshi::TPCString& name, bool isAvailable);
	bool IsFeatureAllowed(const Toshi::TPCString& name);
	bool IsFeatureAvailable(const Toshi::TPCString& name); // and allowed
	Toshi::TEmitter<AFeatureInfo, FeatureChangeEvent>& GetChangeEmitter() { return m_oChangeEmitter; }
	void ClearAll(); // all are allowed and available then

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TEmitter<AFeatureInfo, FeatureChangeEvent> m_oChangeEmitter;
	Toshi::TMap<Toshi::TPCString, unsigned int, Toshi::TPCString::Comparator> m_oFeatures;
};

JPOG_ASSERT_SIZE(AFeatureInfo, 0x20);

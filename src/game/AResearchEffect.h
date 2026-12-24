#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

class AAwardItem;
class AResearchItem;
class AUnit;

// What finished research changes (SimJP.exe).
class AResearchEffect : public Toshi::TObject, public Toshi::TNodeList<AResearchEffect>::TNode
{
public:
	AResearchEffect();
	~AResearchEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void OnAvailable(AResearchItem* item, bool) = 0;
	virtual void OnReceive(AResearchItem* item, bool) = 0;
	virtual void OnRetract(AResearchItem* item, bool) = 0;
	virtual void OnApplyToUnit(AResearchItem* item, AUnit* unit);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AResearchEffect, 0x10);

// What an award changes (SimJP.exe).
class AAwardEffect : public Toshi::TObject, public Toshi::TNodeList<AAwardEffect>::TNode
{
public:
	AAwardEffect();
	~AAwardEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void OnReceive(AAwardItem* item) = 0;
	virtual void OnRetract(AAwardItem* item) = 0;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AAwardEffect, 0x10);

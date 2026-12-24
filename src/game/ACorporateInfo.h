#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class ASaveData;

// What the company that owns the park thinks of the player, its "CPHIL" from 0 to 1 (SimJP.exe).
class ACorporateInfo : public Toshi::TObject
{
public:
	enum INGENCEO : int // our names, by how pleased they are
	{
		CEO_PLEASED,
		CEO_DISPLEASED
	};

	ACorporateInfo();
	~ACorporateInfo() override;

	Toshi::TClass& GetClass() const override;

	void Create();
	void TimeUpdate(float deltaTime, float time);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	float GetCurrentCPHIL();
	void ForceSetCphil(float cphil);
	INGENCEO GetCurrentCEO() const;
	float GetCurrentTaxRate(); // always 0

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void UpdateCPHIL(float deltaTime, float time);

	float m_fCphilFinal; // what it is slowly going to
	float m_fCphil;
	float m_fNextUpdateTime;
};

JPOG_ASSERT_SIZE(ACorporateInfo, 0x10);

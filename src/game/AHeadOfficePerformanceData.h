#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"

class ASaveData;

// What the head office says about the park every quarter (SimJP.exe).
class AHeadOfficePerformanceData : public Toshi::TObject
{
public:
	enum FaceType : int // our names: who says it
	{
		FACE_HAMMOND,
		FACE_LUDLOW
	};

	AHeadOfficePerformanceData();
	~AHeadOfficePerformanceData() override;

	Toshi::TClass& GetClass() const override;

	void RecalculateMessage();
	void Clear();
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	int GetCurrentMessageId(); // of the text
	Toshi::TLString GetCurrentMessage();
	FaceType GetCurrentFaceType();
	// Without money at the end of a quarter, the player first gets a warning.
	bool IsCurrentlyMoneyWarning();
	bool IsCurrentlyMoneyGameOver();

	// Since the last message.
	void HaveHadTornado(int fatalities);
	void HaveHadHerbSlaughter();

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iCurrentMessage;
	FaceType m_eFaceType;
	bool m_bMoneyWarning;
	bool m_bMoneyGameOver;
	// Messages that come only once.
	bool m_bHadAllDNA;
	bool m_bHadSecondDino;
	bool m_bHadLowScore;
	bool m_bHadOneDino;
	bool m_bHadDigTeam;
	bool m_bHadLowResearch; // never set
	bool m_bHadLowDNA;
	bool m_bHadZeroStar;
	bool m_bHadFewBuildings;
	bool m_bHadNoNewDinosaurs;
	bool m_bHadMoneyWarning; // in the last quarter; not saved
	bool m_bTornadoOccurred;
	int m_iTornadoFatalities;
	bool m_bHerbSlaughterOccurred;
};

JPOG_ASSERT_SIZE(AHeadOfficePerformanceData, 0x24);

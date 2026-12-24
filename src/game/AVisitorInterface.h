#pragma once

#include "game/AQualities.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorTypeInfo.h"

class AUnitDinosaur;
struct AVisitorCommentData;

// What visitors have seen (SimJP.exe). Not written yet.
class AEQualities : public AQualities
{
};

// What all visitors do (SimJP.exe). Not written yet, except for what is in AVisitorInterface.cpp.
class AVisitorInterface : public AVisibleUnit
{
public:
	enum VisitorDrive : int // our names, after m_szCodeDriveNames
	{
		DRIVE_HUNGER,
		DRIVE_WASTE,
		DRIVE_FATIGUE,
		DRIVE_DINO_EXPERIENCE,
		DRIVE_SATISFACTION,
		DRIVE_SECURITY,
		DRIVE_COUNT
	};

	AVisitorTypeInfo& GetVisitorTypeInfo();
	float GetVisitorDrive(VisitorDrive drive) const { return m_afDrives[drive]; } // from 0 to 1
	unsigned int GetVisitorEntryFee() const { return m_uiEntryFee; }
	AEQualities* GetDinoExperienceQualities() { return &m_oDinoExperience; }
	float GetShortTimeInParkModifier(); // less than 1 if the visitor hasn't been there for long
	bool IsInPanicState();

	// What visitors can think has an index, for the guestbook.
	static const AVisitorCommentData& TSTDCALL GetCommentDataForIndex(int index);
	static float TSTDCALL GetGuestbookWeightForIndex(int index);

	static void TSTDCALL StaticUpdate(float time);
	static void TSTDCALL LeaveInGameState();
	static void TSTDCALL DinoSlaughtered(AUnitDinosaur* dinosaur);

protected:
	static int sm_aiCrowdChannels[4]; // the sounds of the crowd; -1 for none

	float m_afDrives[DRIVE_COUNT] = {};
	unsigned int m_uiEntryFee = 0;
	AEQualities m_oDinoExperience;
};

#pragma once

#include "game/ABuildingAnimation.h"
#include "toshi/kernel/strings/TCStringPool.h"

// A door that is open while somebody wants it to be (SimJP.exe).
class ADoorAnimation : public ABuildingAnimation
{
public:
	ADoorAnimation();
	ADoorAnimation(const ADoorAnimation&) = delete;
	ADoorAnimation& operator=(const ADoorAnimation&) = delete;
	~ADoorAnimation() override;

	Toshi::TClass& GetClass() const override;
	bool DoesSerialise() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void Update(float time) override;
	bool DoesMatchAnimationName(const Toshi::TCString& name) override;
	bool CanPathUserEnter(AUnit& unit, int code) override; // opens it
	bool CanPathUserExit(AUnit& unit, int code) override;
	void PathUserEnter(AUnit& unit, int code) override;
	void PathUserExit(AUnit& unit, int code) override;

	void RequestDoorOpen();
	void StopRequestingDoorOpen();
	// For a single user.
	void ForceDoorOpen();
	void ForceDoorClosed();
	// Starts the animation again.
	void ForceDoorOpenRepeat();
	void ForceDoorClosedRepeat();
	bool IsFinishedRaising() const;
	bool IsFinishedLowering() const;

	static Toshi::TClass m_sClass;

protected:
	void Create(AUnitBuilding& building, int index, const PProperties* properties) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	enum State : unsigned int // our names
	{
		STATE_CLOSED,
		STATE_OPEN,
		STATE_OPENING,
		STATE_CLOSING
	};

	void RaiseDoor();
	void LowerDoor();

	State GetState() const;
	void SetState(State state);

	unsigned int m_uiState : 2;
	unsigned int m_bIsWaitedFor : 1; // "MakeWait": nobody enters before it is open
	unsigned int m_bIsHeldOpen : 1;  // for the one who waits
	unsigned char m_uiNumRequests = 0;
	Toshi::TPCString m_sOpenName;
	Toshi::TPCString m_sCloseName;
	int m_iOpenSound = -1;
	int m_iCloseSound = -1;
};
JPOG_ASSERT_SIZE(ADoorAnimation, 0x24);

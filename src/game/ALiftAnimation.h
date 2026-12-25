#pragma once

#include "game/ABuildingAnimation.h"
#include "toshi/kernel/strings/TCStringPool.h"

// A lift between the two floors of a building (SimJP.exe). Units that go the same way share it.
class ALiftAnimation : public ABuildingAnimation
{
public:
	ALiftAnimation();
	ALiftAnimation(const ALiftAnimation&) = delete;
	ALiftAnimation& operator=(const ALiftAnimation&) = delete;
	~ALiftAnimation() override;

	Toshi::TClass& GetClass() const override;
	bool DoesSerialise() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void Update(float time) override;
	bool DoesMatchAnimationName(const Toshi::TCString& name) override;
	int GetPathCodeForName(Toshi::TPCString& name) override; // a Path; -1 if there is none
	bool CanPathUserEnter(AUnit& unit, int code) override;   // calls the lift
	bool CanPathUserExit(AUnit& unit, int code) override;
	void PathUserEnter(AUnit& unit, int code) override; // starts the lift
	void PathUserExit(AUnit& unit, int code) override;

	static Toshi::TClass m_sClass;

protected:
	void Create(AUnitBuilding& building, int index, const PProperties* properties) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	enum Path : int // the parts of the units' way, in their order; our names
	{
		PATH_AT_LOWER,
		PATH_TO_UPPER,
		PATH_AT_UPPER,
		PATH_TO_LOWER
	};
	enum State : unsigned int // our names
	{
		STATE_LOWER,
		STATE_UPPER,
		STATE_RISING,
		STATE_SINKING,
		STATE_ARRIVED_LOWER, // nobody can get off yet
		STATE_ARRIVED_UPPER,
		STATE_BOARDING_LOWER, // others can still get on
		STATE_BOARDING_UPPER
	};

	void RaiseLift();
	void LowerLift();
	bool IsFinishedRaising() const;
	bool IsFinishedLowering() const;

	State GetState() const;
	void SetState(State state);
	bool CanBoard() const;

	static const float m_cfArrivalDelay;
	static const int scm_MaxAllowedUsersInLift;

	unsigned int m_uiState : 3;
	unsigned int m_bHasJustStarted : 1; // the animation plays from the next update on
	float m_fStateTime = 0.0f;          // when it arrives, or when the first user got on
	unsigned char m_uiNumUsers = 0;
	Toshi::TPCString m_sUpName;
	Toshi::TPCString m_sDownName;
	float m_fCloseTime = 0.0f;
	float m_fMoveTime = 0.0f;
	float m_fArrivalDelay = m_cfArrivalDelay;
	unsigned char m_uiMaxUsers = static_cast<unsigned char>(scm_MaxAllowedUsersInLift);
};
JPOG_ASSERT_SIZE(ALiftAnimation, 0x30);

#pragma once

#include "game/AHelicopterSteer.h"

// Flies a balloon (SimJP.exe): like a helicopter, but it only goes where it is told and needs no preparation.
class ABalloonSteer : public AHelicopterSteer
{
public:
	ABalloonSteer();
	~ABalloonSteer() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data, AUnit& unit, int lod) override;
	bool Deserialise(ASaveData& data, AUnit& unit, int lod) override;

	void Command_FlyTo(const Toshi::TVector3& target, float distance); // arrives when it is that near
	void Command_Takeoff(const Toshi::TVector3& target);
	void Command_Land(const Toshi::TVector3& target);

	float GetSwayModifier() const;

protected:
	bool Imp_Update(float time) override;
	bool Imp_HasArrived() const override;
	bool Imp_Command_StandStill() override;
	bool Imp_SetPosition(const Toshi::TVector3& position) override;
	float GetMinHeight() const override;
	float GetMaxHeight() const override;
	float GetRadius() const override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// These return whether it has arrived.
	bool DoState_Flying(float time);
	bool DoState_Landing(float time);
	bool DoState_Takeoff(float time);

	bool m_bHasArrived;
	Toshi::TVector3 m_oPoint1; // from where to where it flies
	Toshi::TVector3 m_oPoint2;
	float m_fBalloonSwayModifier;
	float m_fBalloonArrivalDist;
};

JPOG_ASSERT_SIZE(ABalloonSteer, 0x354);

#pragma once

#include "game/AUnit.h"
#include "game/DeclareClass.h"

// An invisible point that other units notice until its time is over (Units.dll). Its first trait is the time.
class AUnitInvisBeacon : public AUnit
{
public:
	AUnitInvisBeacon();
	~AUnitInvisBeacon() override;

	JPOG_DECLARE_GAME_CLASS()

public:
	void SetSimLOD(AUnitLOD lod) override; // does nothing
	AUnitLOD GetSimLOD() const override;
	unsigned char GetCurrentDrive() const override;
	bool DoesSatisfyDrive(unsigned char drive) const override;
	bool DoesSatisfyAnyDrives(unsigned char drives) const override;
	void SetUnitHashRef(AUnitHashRef* ref) override;
	void SetHashTimeStamp(unsigned int time) override;
	JPOG_CONST_RESULT unsigned int GetHashTimeStamp() const override;
	AUnitHashRef* GetUnitHashRef() const override;
	AUnitNNPerception* GetNNPerception() const override;
	bool IsHashExclude() const override;
	AUnitHashException SetHashException(AUnitHashException exception) override; // returns the previous one
	bool IsHashException() const override;
	bool IsUnitDead() const override;
	bool IsSerialiseable() override;
	bool OnCreate() override;
	void OnDestroy() override;
	void Imp_UpdateControl(float time) override;
	bool Imp_UpdateMovement(float time) override;
	void Imp_UpdateAesthetics(float) override {}

protected:
	bool InitialLoadSteeringObject(const Toshi::TClass& type);
	void DeleteComponents() override;

private:
	float m_fTimeLeft = 0.0f; // our names
	AUnitHashException m_eHashException = static_cast<AUnitHashException>(1);
	AUnitHashRef* m_pHashRef = nullptr;
	unsigned int m_uiHashTimeStamp = 0;
	AUnitNNPerception* m_pNNPerception = nullptr;
};

JPOG_ASSERT_SIZE(AUnitInvisBeacon, 0x44);

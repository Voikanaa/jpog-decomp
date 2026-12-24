#pragma once

#include "game/ASteerTraits.h"
#include "game/AUnit.h"

class AAnimationSystem;

// The simplest unit. Tests set the members and flags.
class TestUnit : public AUnit
{
public:
	TestUnit() = default; // without a proxy
	TestUnit(AUIDMap& map, unsigned int id);
	~TestUnit() override;

	Toshi::TClass& GetClass() const override;

	void SetFlag(Flags flag) { m_uiFlags |= flag; }
	using AUnit::SetUID;
	using AUnit::SetUnitManagerPtr;

	void SetSimLOD(AUnitLOD lod) override { m_eLOD = lod; }
	AUnitLOD GetSimLOD() const override { return m_eLOD; }
	const ASteerTraits* GetUnitSteerTraits() override { return &m_oSteerTraits; }
	unsigned char GetCurrentDrive() const override { return 0; }
	bool DoesSatisfyDrive(unsigned char) const override { return false; }
	bool DoesSatisfyAnyDrives(unsigned char) const override { return false; }
	void SetUnitHashRef(AUnitHashRef* ref) override { m_pHashRef = ref; }
	void SetHashTimeStamp(unsigned int time) override { m_uiHashTime = time; }
	JPOG_CONST_RESULT unsigned int GetHashTimeStamp() const override { return m_uiHashTime; }
	AUnitHashRef* GetUnitHashRef() const override { return m_pHashRef; }
	AUnitNNPerception* GetNNPerception() const override { return nullptr; }
	bool IsHashExclude() const override { return false; }
	AUnitHashException SetHashException(AUnitHashException exception) override { return exception; }
	bool IsHashException() const override { return false; }
	bool DoesHaveUnitCountIdentifier() override { return m_bHasIdentifier; }
	void SetUnitCountIdentifier(unsigned int identifier) override { m_uiIdentifier = identifier; }
	unsigned int GetUnitCountIdentifier() override { return m_uiIdentifier; }
	bool IsSerialiseable() override { return true; }
	bool IsSick() const override { return m_uiDisease != 0; }
	bool MakeSick(unsigned int disease, float severity) override
	{
		m_uiDisease = disease;
		m_fSeverity = severity;
		return true;
	}
	bool UpdateSickness(float time) override
	{
		m_fTimeSick += time;
		return true;
	}
	void MakePanic(AUnit* cause) override { m_pPanicCause = cause; }
	int GetNumTraits() const override { return 0x26; }

	static Toshi::TClass m_sClass;

	ASteerTraits m_oSteerTraits;
	AUnitLOD m_eLOD = {};
	AUnitHashRef* m_pHashRef = nullptr;
	unsigned int m_uiHashTime = 0;
	bool m_bHasIdentifier = true;
	unsigned int m_uiIdentifier = 0;
	AUnit* m_pPanicCause = nullptr;
	unsigned int m_uiDisease = 0;
	float m_fSeverity = 0.0f;
	float m_fTimeSick = 0.0f;

protected:
	bool OnCreate() override; // also gives it a steer that stands still
	void DeleteComponents() override {}

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

#include <vector>

namespace jpog::test
{

struct FloatingText
{
	unsigned int argb;
	float height;
};
inline std::vector<FloatingText> g_aFloatingTexts;

inline AAnimationSystem* g_pAnimationSystem = nullptr; // what jpog::GetAnimationSystem returns

} // namespace jpog::test

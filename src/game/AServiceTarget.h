#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

class ASaveData;
class AUnit;

// Something that a service vehicle or its crew has to do (SimJP.exe), with a priority for each of them.
class AServiceTarget : public Toshi::TObject, public Toshi::TNodeList<AServiceTarget>::TNode
{
public:
	enum TargetType : int // our names; more are not known yet
	{
		TARGET_CLEAN = 1,
		TARGET_RETIRE = 3,
		TARGET_SUBDUE = 4,
		TARGET_VACCINATE = 6,
		TARGET_HEAL = 10,
		TARGET_DEPLOY_ARTIFACT = 11
	};

	AServiceTarget();
	AServiceTarget(AUnit* unit, TargetType type, int basePriority, int numModPriorities);
	~AServiceTarget() override;

	Toshi::TClass& GetClass() const override;

	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	virtual bool IsMatch(AUnit* unit) const;
	virtual bool IsMatch(AServiceTarget& other) const;
	virtual bool IsValid() const;
	virtual JPOG_CONST_RESULT Toshi::TVector3 GetTargetPos() const;
	virtual bool IsUnitTarget() const;

	bool IsClaimed() const;
	void Claim();
	void Unclaim();
	void SetType(TargetType type);
	TargetType GetType() const;
	AUnit* GetUnit() const; // null if it is gone

	int GetBasePriority() const;
	void SetBasePriority(int priority);
	void SetNumModPriorities(int count);  // they start at 0
	float GetModifiedPriority(int index); // 0 if it is claimed
	void SetPriorityModifier(int index, float value);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iBasePriority;
	int m_iMaxModPriorities;
	float* m_pModPriorities;
	unsigned int m_uiFlags;
	TargetType m_eType;
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
};

JPOG_ASSERT_SIZE(AServiceTarget, 0x28);

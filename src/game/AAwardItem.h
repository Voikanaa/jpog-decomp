#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AAwardManager.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AAwardEffect;
class AAwardRequirement;
class PProperties;

// An award for the player (SimJP.exe).
class AAwardItem : public Toshi::TObject, public Toshi::TNodeList<AAwardItem>::TNode
{
public:
	AAwardItem();
	~AAwardItem() override;

	Toshi::TClass& GetClass() const override;

	virtual bool Load(const Toshi::TPCString& name, int id, PProperties* properties, AAwardManager* manager);
	virtual bool AreRequirementsSatisfied() const;
	virtual void OnReceive();
	virtual void OnRetract();

	Toshi::TPCString GetName() const;
	int GetUID() const;
	Toshi::TLString GetScreenName() const;
	Toshi::TLString GetDescription() const;
	AAwardManager::Category GetCategory() const;
	AAwardManager::AwardStatus GetStatus() const;
	bool IsRetractable() const;
	const Toshi::TNodeList<AAwardRequirement>& GetRequirements() const;
	const Toshi::TNodeList<AAwardEffect>& GetEffects() const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TPCString m_sName;
	int m_iUID; // the number in the game's data
	Toshi::TLString m_sScreenName;
	Toshi::TLString m_sDescription;
	AAwardManager::Category m_eCategory; // never read from the data
	bool m_bIsRetractable;
	bool m_bIsMultiple;
	Toshi::TNodeList<AAwardRequirement> m_oRequirements;
	Toshi::TNodeList<AAwardEffect> m_oEffects;
	int m_iTimesReceived;
};

JPOG_ASSERT_SIZE(AAwardItem, 0x4C);

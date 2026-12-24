#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AResearchManager.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

class AResearchEffect;
class AResearchRequirement;
class AUnit;
class PProperties;

// Something that the player can research (SimJP.exe).
class AResearchItem : public Toshi::TObject, public Toshi::TNodeList<AResearchItem>::TNode
{
public:
	AResearchItem();
	~AResearchItem() override;

	Toshi::TClass& GetClass() const override;

	virtual bool Load(const Toshi::TPCString& name, int id, PProperties* properties, AResearchManager* manager);
	virtual bool AreRequirementsSatisfied() const;
	virtual void OnAvailable(bool isNew); // the player gets a message about new ones
	virtual void OnReceive(bool isNew);
	virtual void OnRetract(bool isNew);
	virtual void OnApplyToUnit(AUnit* unit);

	bool operator==(const AResearchItem& other) const;
	Toshi::TPCString GetName() const;
	int GetUID() const;
	Toshi::TLString GetScreenName() const;
	Toshi::TLString GetDescription() const;
	Toshi::TGUITextureSection* GetIcon() const;
	AResearchManager::Category GetCategory() const;
	AResearchManager::ResearchStatus GetStatus() const;
	int GetTimeCost() const; // work
	int GetPriceCost() const;
	bool IsRetractable() const;
	bool IsSendMailOnAvail() const;
	bool IsSendMailOnRecieve() const;
	const Toshi::TNodeList<AResearchRequirement>& GetRequirements() const;
	const Toshi::TNodeList<AResearchEffect>& GetEffects() const;

	void SetProgress(float progress); // 0 to 1
	float GetProgress() const;
	void SetPaidFor(bool isPaidFor);
	bool IsPaidFor() const;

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
	int m_iTimeCost;
	int m_iPriceCost;
	Toshi::TGUITextureSection* m_pIcon;
	AResearchManager::Category m_eCategory;
	bool m_bIsRetractable;
	bool m_bSendMailOnAvail;
	bool m_bSendMailOnReceive;
	Toshi::TNodeList<AResearchRequirement> m_oRequirements;
	Toshi::TNodeList<AResearchEffect> m_oEffects;
	int m_iVoiceOver; // the sound when it is finished
	float m_fProgress;
	bool m_bIsPaidFor;
};

JPOG_ASSERT_SIZE(AResearchItem, 0x60);

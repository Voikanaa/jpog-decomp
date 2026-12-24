#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AFossilHuntGroundSet.h"
#include "game/AFossilHuntRegion.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TNodeList.h"

class AFossilHuntGround;
class ASaveData;
class PProperties;

// The digging for fossils: all hunting grounds, and the teams that work there (SimJP.exe).
class AFossilHuntManager : public Toshi::TTask
{
public:
	AFossilHuntManager();
	~AFossilHuntManager() override;

	Toshi::TClass& GetClass() const override;

	Toshi::TNodeList<AFossilHuntRegion>& GetHuntGroundList();
	AFossilHuntGround* FindHuntingGround(const Toshi::TPCString& name);
	int GetIndexForHuntingGround(AFossilHuntGround* ground); // -1 if it isn't one
	AFossilHuntGround* GetHuntingGroundForIndex(int index);
	bool AreAllUnlockedSitesExhausted() const; // false if none is unlocked
	void SetDiggingEnabled(bool isEnabled);

	AFossilHuntGroundSet* FindHuntingGroundSet(const Toshi::TPCString& name);
	AFossilHuntGroundSet* FindHuntingGroundSetForGround(AFossilHuntGround* ground);
	bool IsAllHuntingGroundSetsUnlocked() const;
	bool IsAnyHuntingGroundSetsWaitingForUser() const;
	int GetHuntingGroundSetNumUnlocked() const;
	int GetHuntingGroundSetMaxUnlocked() const;
	void ForceStatusOpen();

	void SetMaxTeams(int teams);
	int GetMaxTeams() const;
	bool IsAtStartTeamSize();
	void SetAllocatedTeams(int teams);
	int GetAllocatedTeams() const;

	float GetBaseDigTime() const; // seconds
	int GetBaseCRPLevel() const;  // the least DNA of a species at a dig site
	int GetMaxDinos() const;      // species in the park; -1 for all
	float GetBonusCompensationFactor() const;
	Toshi::TLString GetQualityString(float quality);

	bool Load(const char* file);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void LoadData(const PProperties* properties);
	void AssignDinosaurs();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TNodeList<AFossilHuntRegion> m_oGrounds;
	Toshi::TNodeList<AFossilHuntGroundSet> m_oGroundSets;
	int m_iMaxTeams;
	int m_iAllocatedTeams;
	int m_iMaxDinos;
	int m_iBaseCRPLevel;
	float m_fBaseDigTime;
	bool m_bAlwaysHave5Star;
	Toshi::TLString m_aQualityNames[5];
};

JPOG_ASSERT_SIZE(AFossilHuntManager, 0x70);

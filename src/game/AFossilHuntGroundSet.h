#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AFossilHuntGround;
class AFossilHuntManager;
class ASaveData;
class PProperties;

// Hunting grounds of which the player can unlock some, one after the other as the park gets better (SimJP.exe).
class AFossilHuntGroundSet : public Toshi::TObject, public Toshi::TNodeList<AFossilHuntGroundSet>::TNode
{
public:
	enum Status : int // our names
	{
		STATUS_LOCKED = 1,
		STATUS_OPEN, // the player can choose a ground
		STATUS_COMPLETE
	};

	AFossilHuntGroundSet();
	~AFossilHuntGroundSet() override;

	Toshi::TClass& GetClass() const override;

	Toshi::TPCString GetName() const;
	Toshi::TArray<AFossilHuntGround*>& GetHuntingGrounds();
	bool IsGroundInSet(AFossilHuntGround* ground) const;
	Status GetStatus() const;
	int GetNumUnlocked();
	int GetMaxUnlocked();

	bool OnUpdate(float deltaTime);
	void Activate();                            // nothing
	void UserChosen(AFossilHuntGround* ground); // which has been unlocked
	void ForceStatusOpen();                     // no longer needs a good park
	void GiveInitialSite();                     // at random, in a new park

	bool Load(const Toshi::TPCString& name, PProperties* properties, AFossilHuntManager* manager);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TPCString m_sName;
	int m_aStarRatings[10]; // that the park needs for each choice
	Status m_eStatus;
	Toshi::TArray<AFossilHuntGround*> m_aGrounds;
	int m_iNumChosen;
	int m_iMaxChosen;
	AFossilHuntGround* m_aFirstChoices[3]; // the initial site is one of them; the rest are null
};

JPOG_ASSERT_SIZE(AFossilHuntGroundSet, 0x64);

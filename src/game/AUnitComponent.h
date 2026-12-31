#pragma once

#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"

namespace Toshi
{
class TPCString;
} // namespace Toshi

class AAccessorTable;
class ASaveData;
class AUnit;
class AUnitStaticData;
class AVisitorInterface;
class AVisitorTemptation;
class PProperties;

// A part of a unit that does one thing (SimJP.exe): sells food, watches for dinosaurs, lets visitors in. By default
// it does nothing.
class AUnitComponent : public Toshi::TObject
{
public:
	enum AUserAestheticState : int // our names: how a unit on one of the paths feels
	{
		AESTHETIC_NORMAL,
		AESTHETIC_IMPRESSED,
		AESTHETIC_DISAPPOINTED
	};

	explicit AUnitComponent(bool doUpdate = true);
	~AUnitComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Initialises the classes of all components.
	static void TSTDCALL InitialiseAllToshiStatics();

	// Also makes the data that all components of this kind share in units of the same type, if this is the first.
	virtual void Initialise(AUnit& owner, const PProperties* properties);
	virtual void OnPostCreate();

	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	virtual void PostDeserialiseLink();

	// Units walk along the paths of a building, which have numbers.
	virtual int GetPathCodeForName(const Toshi::TPCString& name);
	virtual bool IsPathAllowed(const AUnit& unit, int path);
	virtual bool IsPathEntryUnlocked(const AUnit& unit, int path);
	virtual bool IsPathExitUnlocked(const AUnit& unit, int path);
	virtual float GetPathExitDelay(const AUnit& unit, int path);
	virtual void UnitEnteredPath(AUnit& unit, int path);
	virtual void UnitExitedPath(AUnit& unit, int path);
	virtual void UnitEnqueuedPath(AUnit& unit, int path);
	virtual void UnitDequeuedPath(AUnit& unit, int path);
	virtual void UnitPathAnimationStart(AUnit& unit, int path);
	virtual void UnitPathAnimationEnd(AUnit& unit, int path);
	virtual AUserAestheticState GetUserAestheticState(AUnit& unit, int path);

	virtual int GetPopulation() const;
	virtual int GetCapacity() const;
	virtual float GetPopulationRatio() const; // 0 without a capacity
	virtual bool IsFull() const;              // never without a capacity
	virtual void AffectTemptation(AVisitorTemptation& temptation);
	virtual void VisitorAtBuildingEffect(AVisitorInterface* visitor);

	virtual AAccessorTable* GetAccessorTable();
	virtual bool HasPostCreatedGameState();
	virtual void RunPostCreatedGameState();
	virtual void DebugCreateAllSlaveUnits();

	AUnit* GetOwner();
	const AUnit* GetOwner() const;

	void SetDoUpdate(bool doUpdate);
	void UpdateControl(float time);

protected:
	virtual const Toshi::TClass* GetStaticDataClass(); // null if these components share nothing
	virtual void Imp_UpdateControl(float time);

	// Only for components that share something.
	AUnitStaticData* GetUnitStaticData();
	const AUnitStaticData* GetUnitStaticData() const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetOwner(AUnit& owner);

	bool m_bDoUpdate;
	Toshi::TManagedPtr<AUnitProxy> m_pOwner;
	int m_iStaticDataIndex; // in the owner's type
};

JPOG_ASSERT_SIZE(AUnitComponent, 0x10);

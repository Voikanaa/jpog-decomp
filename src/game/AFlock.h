#pragma once

#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

class ASaveData;
class AUnit;

// A member of a herd.
class AFlockUnit : public Toshi::TNodeList<AFlockUnit>::TNode
{
public:
	explicit AFlockUnit(unsigned int id);

	AUnit* GetUnit() const { return m_pProxy ? m_pProxy->GetUnit() : nullptr; } // our name; null if it is gone

	Toshi::TManagedPtr<AUnitProxy> m_pProxy;
};

// A herd of dinosaurs that move together (SimJP.exe). Its first member, the alpha, leads.
class AFlock : public Toshi::TObject, public Toshi::TNodeList<AFlock>::TNode
{
public:
	enum FLOCK_MODES : int;

	AFlock();
	AFlock(const AFlock&) = delete;
	AFlock& operator=(const AFlock&) = delete;
	~AFlock() override;

	Toshi::TClass& GetClass() const override;

	bool Create(FLOCK_MODES mode, float cohesion, float separation, float radius, int maxSize);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	void RenderDebugData(); // does nothing

	// These don't tell the unit, unlike AddFlock and SetMaxFlockSize; use AFlockManager.
	bool AddUnitInternal(unsigned int id); // false if it is a member already or the herd is full
	bool RemoveUnitInternal(unsigned int id);
	bool AddFlock(AFlock* flock);   // takes its last members until this one is full
	void SetMaxFlockSize(int size); // the last ones leave if they are more
	int GetMaxFlockSize() const;
	int GetFlockSize() const;
	bool IsFlockFull() const;
	Toshi::TNodeList<AFlockUnit>& GetFlockUnits();

	bool SetAlpha(unsigned int id); // false if it isn't a member
	const AUnit* GetAlphaUnit();

	void SetFlockMode(FLOCK_MODES mode);
	FLOCK_MODES GetFlockMode() const;
	void SetSeparationRange(float range); // others that are closer push a member away
	float GetSeparationRange() const;
	void SetCohesionRange(float range); // others that are further away attract it
	float GetCohesionRange() const;
	float GetFlockRadius() const;

	// The middle and the direction of the herd, mostly those of the alpha.
	void CalcFlockGroupParams();
	const Toshi::TVector3& GetCentreMass();
	const Toshi::TVector3& GetAlignmentDir();
	bool IsWithinFlockMass(
	    AUnit& unit); // quirk `flock-mass`: compares the square of the distance with the radius itself
	// Where the unit should go to stay with the others. False if it has none or wants to flee.
	bool CalcLocalParams(AUnit& unit, Toshi::TVector3& direction);

	void SetFlockNeed(unsigned char need, bool isSet); // a bit
	bool GetFlockNeed(unsigned char need) const;
	int GetNeedCount() const;
	// What the herd hunts, until it needs nothing any more.
	AUnit* GetFlockTarget(); // or null
	void SetFlockTarget(unsigned int id);
	void ClearFlockTarget();

	static Toshi::TClass m_sClass;

protected:
	AFlockUnit* FindUnit(unsigned int id);                 // or null
	bool SetAlphaColoring(AFlockUnit* unit, bool isAlpha); // the original does the same for both

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fCohesionRange;
	float m_fSeparationRange;
	float m_fRadius = 0.0f; // the original leaves it unset
	int m_iMaxSize;
	FLOCK_MODES m_eMode;
	Toshi::TVector3 m_oCentreMass; // unset
	Toshi::TVector3 m_oAlignment;  // unset
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
	unsigned char m_uiNeeds;
	int m_iNeedCount;
	Toshi::TNodeList<AFlockUnit> m_oUnits;
};

JPOG_ASSERT_SIZE(AFlock, 0x58);

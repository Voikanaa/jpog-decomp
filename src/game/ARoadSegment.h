#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TRefCounted.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TTerrainDecal;
} // namespace Toshi

class ARoadPoint;
class AUnit;
class AVisitorInterface;

namespace jpog
{

struct RoadNotifyUnit : Toshi::TNodeList<RoadNotifyUnit>::TNode
{
	explicit RoadNotifyUnit(const Toshi::TManagedPtr<AUnitProxy>& unit) : unit(unit) {}

	Toshi::TManagedPtr<AUnitProxy> unit;
};

} // namespace jpog

// A straight piece of a road between two points (SimJP.exe).
class ARoadSegment : public Toshi::TObject, public Toshi::TRefCounted
{
public:
	enum FLAGS : int;

	ARoadSegment();
	ARoadSegment(ARoadPoint* first, ARoadPoint* second);
	ARoadSegment(const ARoadSegment&) = delete;
	ARoadSegment& operator=(const ARoadSegment&) = delete;
	~ARoadSegment() override; // also sends its users away

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void SetSegment(ARoadPoint* first, ARoadPoint* second);
	ARoadPoint* GetEnd(int index); // 0 or 1
	ARoadPoint* GetOtherEnd(const ARoadPoint* end) const;
	bool IsOneEnded();
	float GetLength() const;

	// Follows the road from one of the ends to the next intersection; null if there is none. The distance is in
	// segments.
	ARoadPoint* GetOtherIntersection(const ARoadPoint& end) const;
	ARoadPoint* GetOtherIntersection(const ARoadPoint& end, int& distance) const;

	// The units on it.
	static const unsigned char MAX_USERS;
	int GetUserCount() const;
	float GetUserRatio() const;       // of the maximum
	float GetOtherUsersRatio() const; // the same without one of the users
	bool IsFull() const;
	bool IsEmpty() const;
	void IncrementUserCount();
	void DecrementUserCount();
	void EjectAllUsers();
	AUnit* ChooseUnitOnSegment() const; // a random one, or null
	// The visitor is told, and the others that were chosen to die before are not any more.
	AVisitorInterface* ChooseVisitorToDieOnSegment(AUnit* killer) const;
	void AddNotifyUnit(const AUnit& unit); // nothing uses these units

	// Do nothing.
	void Draw(ARoadPoint* point);
	bool GetFlag(FLAGS flag) const;

protected:
	void SetFlag(FLAGS flag, bool isSet);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AUnit* GetRandomUnitFromList(const Toshi::TNodeList<Toshi::TNodeWrapper<AUnit>>& units) const;
	void CullNonVisitorsFromList(Toshi::TNodeList<Toshi::TNodeWrapper<AUnit>>& units) const;

	ARoadPoint* m_apEnds[2];
	unsigned char m_ucNumUsers;
	Toshi::TNodeList<jpog::RoadNotifyUnit> m_oNotifyUnits;
	Toshi::TTerrainDecal* m_pDecal;
};

JPOG_ASSERT_SIZE(ARoadSegment, 0x28);

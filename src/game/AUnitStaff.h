#pragma once

#include "game/AVisibleUnit.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AServiceTarget;
class AUnitBuilding;

// Someone or something that works for the park (SimJP.exe): cleaners, helicopters, cars. It belongs to a building, its
// depot. Most functions do nothing here; each kind of staff has some of them.
class AUnitStaff : public AVisibleUnit
{
public:
	AUnitStaff();
	~AUnitStaff() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool IsSerialiseable() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void OnDestroy() override;

	virtual void CmdIncomingVisitors();
	virtual void CmdGoTo(const Toshi::TVector3& position);
	virtual void CmdLand(const AUnitBuilding& building);
	virtual bool CmdCrashBalloon();
	// Control by the player.
	virtual void AllowUserControl(bool isAllowed);
	virtual bool IsUserControlAllowed() const;
	virtual bool UserHasControl() const;
	virtual bool CmdRequestUserControl();
	virtual void CmdRemoveUserControl();

	virtual void SetDepot(AUnit* depot);
	virtual AUnit* GetDepot(); // null if it is gone
	virtual const AServiceTarget* GetCurrentServiceTarget();
	virtual void OrdersBroken(); // the way to its target or the target itself is gone
	virtual void FireStaff();
	virtual void StaffFiredByDepot(); // leaves the park
	virtual void HaveCleanedBuilding(AUnitBuilding* building, float dirt);

	void JumpToDepot(); // selects it and moves the camera there

	static AUnitOrders* TSTDCALL StaticGetOrders();
	// The place on the edge of the map that is the nearest one, moved along the edge by up to `spread`.
	static void TSTDCALL FindClosestMapEdge(Toshi::TVector3& result, const Toshi::TVector3& position, float spread);
	// A place on the edge of the map that is `distance`, or up to `spread` more or less, away.
	static void TSTDCALL FindMapArrivalPos(Toshi::TVector3& result, const Toshi::TVector3& position, float distance,
	                                       float spread);

protected:
	void GetSceneGraphType(bool& hasShadow, int& kind) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TManagedPtr<AUnitProxy> m_pDepot;
};

JPOG_ASSERT_SIZE(AUnitStaff, 0x80);

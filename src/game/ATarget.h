#pragma once

#include "common/abi.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

class AGeom;
class ATargetController;
class AUnit;

// What the player points at (SimJP.exe): the place on the ground and the unit there.
class ATarget : public Toshi::TTask
{
public:
	enum TargetType // our name; as ACamera::GetTargetSelectionType
	{
		TARGET_POINT,
		TARGET_RAY // from the camera
	};

	ATarget();
	~ATarget() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;

	void SetTargetPoint(const Toshi::TVector3& position);
	void SetTargetUnit(AUnit* unit); // its place
	void SetTargetRay(const Toshi::TVector3& origin, const Toshi::TVector3& direction);
	int GetTargetType();
	const Toshi::TVector3& GetTargettedTerrain();
	Toshi::TVector2 GetTargettedTerrain2D();

	// The unit that can be selected there, but not `ignored`, or null. Only for a ray: `geom`, which can be null, gets
	// the shape that it hits (null for a fence), and `position` where that is. Without `geom` small dinosaurs and
	// fences are easier to hit.
	AUnit* GetTargettedUnit(AUnit* ignored, const AGeom** geom, Toshi::TVector3* position);
	AUnit* GetTargettedUnitPrecise(AUnit* ignored, const AGeom** geom, Toshi::TVector3* position); // the same

	void SetTargetController(const ATargetController& controller); // moves the target on each update
	void ClearTargetController();

	static const float scm_fUnitCompareRadius;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AUnit* GetUnitForPosition(AUnit* ignored);
	AUnit* GetUnitForRayIntersection(AUnit* ignored, const AGeom** geom, Toshi::TVector3* position);

	Toshi::TVector3 m_vOrigin; // or the point
	Toshi::TVector3 m_vDirection;
	Toshi::TVector3 m_vTerrain;
	bool m_bIsTerrainKnown;
	TargetType m_eType;
	const ATargetController* m_pController;
};

#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/APrimIntersectResult.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

class AGeom;

// Two geometries that touch, and where (SimJP.exe).
class AGeomIntersectResult : public Toshi::TObject,
                             public APrimIntersectResult,
                             public Toshi::TNodeList<AGeomIntersectResult>::TNode
{
public:
	// The original leaves the geometries unset.
	AGeomIntersectResult();
	AGeomIntersectResult(const AGeomIntersectResult& other);
	AGeomIntersectResult& operator=(const AGeomIntersectResult& other) = default;
	~AGeomIntersectResult() override;

	Toshi::TClass& GetClass() const override;

	void Set(const AGeom* geomA, const AGeom* geomB);
	void Reset();
	const AGeom* GetGeomA() const;
	const AGeom* GetGeomB() const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	const AGeom* m_pGeomA;
	const AGeom* m_pGeomB;
};

// The first geometry a ray hits, and how far along (SimJP.exe).
class AGeomRayIntersectResult : public Toshi::TObject, public Toshi::TNodeList<AGeomRayIntersectResult>::TNode
{
public:
	AGeomRayIntersectResult();
	AGeomRayIntersectResult(const AGeomRayIntersectResult& other);
	AGeomRayIntersectResult& operator=(const AGeomRayIntersectResult& other) = default;
	~AGeomRayIntersectResult() override;

	Toshi::TClass& GetClass() const override;

	// Only if it is nearer than the hit so far.
	void Set(const AGeom* geom, float time);
	const AGeom* GetGeom() const;
	float GetTime() const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	const AGeom* m_pGeom;
	float m_fTime;
};

JPOG_ASSERT_SIZE(AGeomIntersectResult, 0x30);
JPOG_ASSERT_SIZE(AGeomRayIntersectResult, 0x18);

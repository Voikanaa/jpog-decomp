#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/math/TSphere.h"
#include "toshi/kernel/math/TVector3.h"

class APrimCapsule;
class APrimIntersectResult;
class ATransform;

// A collision primitive: a simple shape around its own origin (SimJP.exe). Transforms place it in
// the world. Two tables hold the tests between shapes and against rays; shapes without a test
// (box against box or capsule, capsule against capsule) never touch.
class APrim : public Toshi::TObject
{
public:
	// Our names, except for the type's.
	enum PrimType
	{
		PRIM_SPHERE,
		PRIM_BOX,
		PRIM_CAPSULE,
		PRIM_COMPOSITE,
		PRIM_PLUGIN,
		PRIM_TYPE_COUNT
	};

	// Where a ray enters and leaves the primitives it hits.
	class RayIntersectList : public Toshi::TArray<float>
	{
	public:
		RayIntersectList() : Toshi::TArray<float>(10, 0) {}
	};

	APrim(const APrim& other);
	APrim& operator=(const APrim& other) = default;
	~APrim() override;

	Toshi::TClass& GetClass() const override;
	virtual void GetBoundingSphere(Toshi::TSphere& sphere) const = 0;

	PrimType GetPrimType() const;

	static bool TSTDCALL TestPrimIntersect(const APrim* a, const ATransform* transformA, const APrim* b,
	                                       const ATransform* transformB);
	// Also says where they touch.
	static bool TSTDCALL FindPrimIntersect(const APrim* a, const ATransform* transformA, const APrim* b,
	                                       const ATransform* transformB, APrimIntersectResult& result);
	// How far along the ray it enters the primitive, or -1 if it misses: in world units for spheres, in units
	// of `direction` for boxes, as a fraction of the longest possible ray for capsules. The original ignores
	// `maxDistance`: rays always go as far as the largest float.
	static float TSTDCALL FindPrimRayIntersect(const APrim* prim, const ATransform* transform,
	                                           const Toshi::TVector3& origin, const Toshi::TVector3& direction,
	                                           float maxDistance);

	// Fills the tables; every kind of primitive can add its own tests.
	static void TSTDCALL InitialiseAllPrimStatics();

	static Toshi::TClass m_sClass;

protected:
	using TestPrimIntersectFunc = bool(TSTDCALL*)(const APrim* a, const ATransform* transformA, const APrim* b,
	                                              const ATransform* transformB, APrimIntersectResult* result);
	using FindPrimRayIntersectFunc = float(TSTDCALL*)(const APrim* prim, const ATransform* transform,
	                                                  const Toshi::TVector3& origin, const Toshi::TVector3& direction,
	                                                  RayIntersectList& list, float maxDistance, int maxCount);

	explicit APrim(PrimType type);

	static void TSTDCALL RegisterTestPrimIntersectFunc(PrimType a, PrimType b, TestPrimIntersectFunc function);
	static void TSTDCALL RegisterFindPrimRayIntersectFunc(PrimType type, FindPrimRayIntersectFunc function);

	static bool TSTDCALL Imp_FindPrimIntersect(const APrim* a, const ATransform* transformA, const APrim* b,
	                                           const ATransform* transformB, APrimIntersectResult* result);
	// Adds every point where the ray enters or leaves to `list`.
	static float TSTDCALL Imp_FindPrimRayIntersect(const APrim* prim, const ATransform* transform,
	                                               const Toshi::TVector3& origin, const Toshi::TVector3& direction,
	                                               RayIntersectList& list, float maxDistance, int maxCount);

	static const float ms_fCollisionTolerance; // unused

private:
	// A line segment; member names are ours.
	class Line
	{
	public:
		Toshi::TVector3 start;
		Toshi::TVector3 extent;
	};

	APrim();

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
	static bool TSTDCALL InitialiseStatic_Callback(Toshi::TClass* cls, void* userData);

	static bool TSTDCALL TestPrimIntersect_Sphere_Sphere(const APrim* a, const ATransform* transformA, const APrim* b,
	                                                     const ATransform* transformB, APrimIntersectResult* result);
	static bool TSTDCALL TestPrimIntersect_Sphere_Box(const APrim* a, const ATransform* transformA, const APrim* b,
	                                                  const ATransform* transformB, APrimIntersectResult* result);
	static bool TSTDCALL TestPrimIntersect_Sphere_Capsule(const APrim* a, const ATransform* transformA, const APrim* b,
	                                                      const ATransform* transformB, APrimIntersectResult* result);
	static bool TSTDCALL TestPrimIntersect_Composite_Prim(const APrim* a, const ATransform* transformA, const APrim* b,
	                                                      const ATransform* transformB, APrimIntersectResult* result);
	static bool TSTDCALL TestPrimIntersect_Plugin_Prim(const APrim* a, const ATransform* transformA, const APrim* b,
	                                                   const ATransform* transformB, APrimIntersectResult* result);

	static float TSTDCALL FindPrimRayIntersect_Sphere(const APrim* prim, const ATransform* transform,
	                                                  const Toshi::TVector3& origin, const Toshi::TVector3& direction,
	                                                  RayIntersectList& list, float maxDistance, int maxCount);
	static float TSTDCALL FindPrimRayIntersect_Box(const APrim* prim, const ATransform* transform,
	                                               const Toshi::TVector3& origin, const Toshi::TVector3& direction,
	                                               RayIntersectList& list, float maxDistance, int maxCount);
	static float TSTDCALL FindPrimRayIntersect_Capsule(const APrim* prim, const ATransform* transform,
	                                                   const Toshi::TVector3& origin, const Toshi::TVector3& direction,
	                                                   RayIntersectList& list, float maxDistance, int maxCount);
	static float TSTDCALL FindPrimRayIntersect_Composite(const APrim* prim, const ATransform* transform,
	                                                     const Toshi::TVector3& origin,
	                                                     const Toshi::TVector3& direction, RayIntersectList& list,
	                                                     float maxDistance, int maxCount);
	static float TSTDCALL FindPrimRayIntersect_Plugin(const APrim* prim, const ATransform* transform,
	                                                  const Toshi::TVector3& origin, const Toshi::TVector3& direction,
	                                                  RayIntersectList& list, float maxDistance, int maxCount);
	// Fills `results` with up to two hits, in units of `extent`, and returns how many.
	static int TSTDCALL FindPrimLineIntersect_Capsule(const APrimCapsule* capsule, const ATransform* transform,
	                                                  const Toshi::TVector3& start, const Toshi::TVector3& extent,
	                                                  float* const results);

	static float TSTDCALL PointToSegmentDistSq(const Toshi::TVector3& point, const Line& line);
	static bool TSTDCALL Basic_Sphere_Sphere(const Toshi::TVector3& centreA, float radiusA,
	                                         const Toshi::TVector3& centreB, float radiusB,
	                                         APrimIntersectResult* result);

	static TestPrimIntersectFunc ms_pTestPrimIntersectFunc[PRIM_TYPE_COUNT][PRIM_TYPE_COUNT];
	static FindPrimRayIntersectFunc ms_pFindPrimRayIntersectFunc[PRIM_TYPE_COUNT];

	PrimType m_eType;
};

JPOG_ASSERT_SIZE(APrim, 0x8);

#include "game/APrim.h"

#include "game/APrimIntersectResult.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

const float APrim::ms_fCollisionTolerance = 1e-6f;
APrim::TestPrimIntersectFunc APrim::ms_pTestPrimIntersectFunc[PRIM_TYPE_COUNT][PRIM_TYPE_COUNT];
APrim::FindPrimRayIntersectFunc APrim::ms_pFindPrimRayIntersectFunc[PRIM_TYPE_COUNT];

JPOG_DEFINE_CLASS_COMMON(APrim, TObject)

TObject* APrim::CreateObject()
{
	return nullptr;
}

TObject* APrim::CreateObjectInPlace(void*)
{
	return nullptr;
}

APrim::APrim() : m_eType(PRIM_TYPE_COUNT)
{
}

APrim::APrim(PrimType type) : m_eType(type)
{
}

APrim::APrim(const APrim& other) = default;
APrim::~APrim() = default;

APrim::PrimType APrim::GetPrimType() const
{
	return m_eType;
}

void APrim::InitialiseStatic()
{
	RegisterTestPrimIntersectFunc(PRIM_SPHERE, PRIM_SPHERE, TestPrimIntersect_Sphere_Sphere);
	RegisterTestPrimIntersectFunc(PRIM_SPHERE, PRIM_BOX, TestPrimIntersect_Sphere_Box);
	RegisterTestPrimIntersectFunc(PRIM_SPHERE, PRIM_CAPSULE, TestPrimIntersect_Sphere_Capsule);
	for (int type = PRIM_SPHERE; type < PRIM_TYPE_COUNT; ++type)
	{
		RegisterTestPrimIntersectFunc(PRIM_COMPOSITE, static_cast<PrimType>(type), TestPrimIntersect_Composite_Prim);
		RegisterTestPrimIntersectFunc(PRIM_PLUGIN, static_cast<PrimType>(type), TestPrimIntersect_Plugin_Prim);
	}
	RegisterFindPrimRayIntersectFunc(PRIM_SPHERE, FindPrimRayIntersect_Sphere);
	RegisterFindPrimRayIntersectFunc(PRIM_BOX, FindPrimRayIntersect_Box);
	RegisterFindPrimRayIntersectFunc(PRIM_CAPSULE, FindPrimRayIntersect_Capsule);
	RegisterFindPrimRayIntersectFunc(PRIM_COMPOSITE, FindPrimRayIntersect_Composite);
	RegisterFindPrimRayIntersectFunc(PRIM_PLUGIN, FindPrimRayIntersect_Plugin);
}

void APrim::DeinitialiseStatic()
{
}

bool APrim::InitialiseStatic_Callback(TClass* cls, void*)
{
	if (!cls->IsStaticInitialised())
		cls->InitialiseStatic();
	return true;
}

void APrim::InitialiseAllPrimStatics()
{
	if (m_sClass.IsStaticInitialised())
		return;
	for (auto& tests : ms_pTestPrimIntersectFunc)
	{
		for (TestPrimIntersectFunc& test : tests)
			test = nullptr;
	}
	m_sClass.RecurseTree(nullptr, nullptr, InitialiseStatic_Callback, nullptr);
}

void APrim::RegisterTestPrimIntersectFunc(PrimType a, PrimType b, TestPrimIntersectFunc function)
{
	ms_pTestPrimIntersectFunc[a][b] = function;
}

void APrim::RegisterFindPrimRayIntersectFunc(PrimType type, FindPrimRayIntersectFunc function)
{
	ms_pFindPrimRayIntersectFunc[type] = function;
}

bool APrim::TestPrimIntersect(const APrim* a, const ATransform* transformA, const APrim* b,
                              const ATransform* transformB)
{
	if (const TestPrimIntersectFunc test = ms_pTestPrimIntersectFunc[a->m_eType][b->m_eType])
		return test(a, transformA, b, transformB, nullptr);
	if (const TestPrimIntersectFunc test = ms_pTestPrimIntersectFunc[b->m_eType][a->m_eType])
		return test(b, transformB, a, transformA, nullptr);
	return false;
}

bool APrim::FindPrimIntersect(const APrim* a, const ATransform* transformA, const APrim* b,
                              const ATransform* transformB, APrimIntersectResult& result)
{
	return Imp_FindPrimIntersect(a, transformA, b, transformB, &result);
}

bool APrim::Imp_FindPrimIntersect(const APrim* a, const ATransform* transformA, const APrim* b,
                                  const ATransform* transformB, APrimIntersectResult* result)
{
	const bool wasSwapped = result != nullptr && result->IsSwapped();
	bool intersects = false;
	if (const TestPrimIntersectFunc test = ms_pTestPrimIntersectFunc[a->m_eType][b->m_eType])
	{
		if (result != nullptr)
			result->SetSwapped(false);
		intersects = test(a, transformA, b, transformB, result);
	}
	else if (const TestPrimIntersectFunc swappedTest = ms_pTestPrimIntersectFunc[b->m_eType][a->m_eType])
	{
		if (result != nullptr)
			result->SetSwapped(true);
		intersects = swappedTest(b, transformB, a, transformA, result);
	}
	if (result != nullptr)
		result->SetSwapped(wasSwapped);
	return intersects;
}

float APrim::FindPrimRayIntersect(const APrim* prim, const ATransform* transform, const TVector3& origin,
                                  const TVector3& direction, float)
{
	RayIntersectList list;
	return Imp_FindPrimRayIntersect(prim, transform, origin, direction, list, TMath::MAXFLOAT, 10);
}

float APrim::Imp_FindPrimRayIntersect(const APrim* prim, const ATransform* transform, const TVector3& origin,
                                      const TVector3& direction, RayIntersectList& list, float maxDistance,
                                      int maxCount)
{
	if (const FindPrimRayIntersectFunc find = ms_pFindPrimRayIntersectFunc[prim->m_eType])
		return find(prim, transform, origin, direction, list, maxDistance, maxCount);
	return -1.0f;
}

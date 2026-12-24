#include "game/AGeomResults.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AGeomIntersectResult, TObject)
JPOG_DEFINE_CLASS(AGeomRayIntersectResult, TObject)

AGeomIntersectResult::AGeomIntersectResult() : m_pGeomA(nullptr), m_pGeomB(nullptr)
{
}

AGeomIntersectResult::AGeomIntersectResult(const AGeomIntersectResult& other) = default;
AGeomIntersectResult::~AGeomIntersectResult() = default;

void AGeomIntersectResult::Set(const AGeom* geomA, const AGeom* geomB)
{
	m_pGeomA = geomA;
	m_pGeomB = geomB;
}

void AGeomIntersectResult::Reset()
{
	Set(nullptr, nullptr);
	RemoveContacts();
}

const AGeom* AGeomIntersectResult::GetGeomA() const
{
	return m_pGeomA;
}

const AGeom* AGeomIntersectResult::GetGeomB() const
{
	return m_pGeomB;
}

AGeomRayIntersectResult::AGeomRayIntersectResult() : m_pGeom(nullptr), m_fTime(TMath::MAXFLOAT)
{
}

AGeomRayIntersectResult::AGeomRayIntersectResult(const AGeomRayIntersectResult& other) = default;
AGeomRayIntersectResult::~AGeomRayIntersectResult() = default;

void AGeomRayIntersectResult::Set(const AGeom* geom, float time)
{
	if (m_pGeom == nullptr || time < m_fTime)
	{
		m_pGeom = geom;
		m_fTime = time;
	}
}

const AGeom* AGeomRayIntersectResult::GetGeom() const
{
	return m_pGeom;
}

float AGeomRayIntersectResult::GetTime() const
{
	return m_fTime;
}

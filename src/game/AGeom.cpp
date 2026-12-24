#include "game/AGeom.h"

#include "game/AGeomResults.h"
#include "game/APrim.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AGeom, TObject)

AGeom::AGeom() : m_pPrim(nullptr)
{
	m_oTransform.Identity();
}

AGeom::AGeom(const APrim* prim, const ATransform& transform) : m_pPrim(prim), m_oTransform(transform)
{
}

AGeom::AGeom(const AGeom& other) : TObject(other), m_pPrim(other.m_pPrim), m_oTransform(other.m_oTransform)
{
}

AGeom& AGeom::operator=(const AGeom& other)
{
	if (this != &other)
	{
		m_pPrim = other.m_pPrim;
		m_oTransform = other.m_oTransform;
	}
	return *this;
}

AGeom::~AGeom() = default;

AGeom* AGeom::Clone() const
{
	AGeom* clone = new AGeom(m_pPrim, m_oTransform);
	clone->m_sName = m_sName;
	return clone;
}

void AGeom::UpdateGeom()
{
}

void AGeom::Traverse(ConstVisitor& visitor, const ATransform& transform) const
{
	visitor.Visit(this, ATransform(transform, m_oTransform));
}

bool AGeom::FindRayIntersect(const TVector3& origin, const TVector3& direction, float maxDistance,
                             AGeomRayIntersectResult& result) const
{
	return Imp_FindRayIntersect(m_oTransform, origin, direction, maxDistance, result);
}

bool AGeom::FindIntersect(const AGeom* other, AGeomIntersectResult& result) const
{
	if (!Imp_FindIntersect(m_oTransform, other, other->m_oTransform, result))
		return false;
	result.Set(this, other);
	return true;
}

bool AGeom::Imp_FindRayIntersect(const ATransform& transform, const TVector3& origin, const TVector3& direction,
                                 float maxDistance, AGeomRayIntersectResult& result) const
{
	if (m_pPrim == nullptr)
		return false;
	const float time = APrim::FindPrimRayIntersect(m_pPrim, &transform, origin, direction, maxDistance);
	if (!(time >= 0.0f))
		return false;
	result.Set(this, time);
	return true;
}

bool AGeom::Imp_FindIntersect(const ATransform& transform, const AGeom* other, const ATransform& otherTransform,
                              AGeomIntersectResult& result) const
{
	if (other->m_pPrim == nullptr || m_pPrim == nullptr)
		return false;
	return APrim::FindPrimIntersect(m_pPrim, &transform, other->m_pPrim, &otherTransform, result);
}

const APrim* AGeom::GetPrim() const
{
	return m_pPrim;
}

const ATransform& AGeom::GetTransform() const
{
	return m_oTransform;
}

void AGeom::SetTransform(const TMatrix44& transform)
{
	m_oTransform = ATransform(transform);
}

void AGeom::SetTransform(const ATransform& transform)
{
	m_oTransform = transform;
}

const TVector3& AGeom::GetTranslate() const
{
	return m_oTransform.AsBasisVector3(3);
}

void AGeom::SetTranslate(const TVector3& translate)
{
	m_oTransform.SetTranslate(translate);
}

const TPCString& AGeom::GetName() const
{
	return m_sName;
}

void AGeom::SetName(const TPCString& name)
{
	m_sName = name;
}

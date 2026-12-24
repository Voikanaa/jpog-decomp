#include "game/AGeomTemplateInstance.h"

#include "game/AAnimatableObject.h"
#include "game/AGeomTemplate.h"
#include "game/AModel.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TVector3;

using BoneGeomInstance = AGeomTemplateInstance::BoneGeomInstance;

JPOG_DEFINE_CLASS(AGeomTemplateInstance, AGeom)
JPOG_DEFINE_CLASS(AGeomTemplateInstance::BoneGeomInstance, AGeom)

BoneGeomInstance::BoneGeomInstance() : m_pGeom(nullptr), m_iIndex(-1)
{
}

BoneGeomInstance::BoneGeomInstance(const AGeom* geom, int index) : m_pGeom(geom), m_iIndex(index)
{
}

BoneGeomInstance::BoneGeomInstance(const BoneGeomInstance& other) = default;

BoneGeomInstance& BoneGeomInstance::operator=(const BoneGeomInstance& other)
{
	if (this != &other)
	{
		AGeom::operator=(other);
		Set(other.m_pGeom, other.m_iIndex);
	}
	return *this;
}

BoneGeomInstance::~BoneGeomInstance() = default;

void BoneGeomInstance::UpdateGeom()
{
}

void BoneGeomInstance::Traverse(ConstVisitor& visitor, const ATransform& transform) const
{
	m_pGeom->Traverse(visitor, ATransform(transform, GetTransform()));
}

bool BoneGeomInstance::Imp_FindRayIntersect(const ATransform& transform, const TVector3& origin,
                                            const TVector3& direction, float maxDistance,
                                            AGeomRayIntersectResult& result) const
{
	return m_pGeom->Imp_FindRayIntersect(ATransform(transform, m_pGeom->GetTransform()), origin, direction, maxDistance,
	                                     result);
}

bool BoneGeomInstance::Imp_FindIntersect(const ATransform& transform, const AGeom* other,
                                         const ATransform& otherTransform, AGeomIntersectResult& result) const
{
	return m_pGeom->Imp_FindIntersect(transform, other, otherTransform, result);
}

// The original also forgets the primitive of AGeom here, which is never set.
void BoneGeomInstance::Set(const AGeom* geom, int index)
{
	m_pGeom = geom;
	m_iIndex = index;
}

const AGeom* BoneGeomInstance::GetGeom() const
{
	return m_pGeom;
}

AGeomTemplateInstance::AGeomTemplateInstance()
    : m_pTemplate(nullptr), m_pObject(nullptr), m_iLastBoneGeom(-1), m_aBoneGeoms(10, 0)
{
}

AGeomTemplateInstance::AGeomTemplateInstance(const AGeomTemplate* geomTemplate, AAnimatableObject* object)
    : m_pTemplate(geomTemplate), m_pObject(object), m_iLastBoneGeom(-1), m_aBoneGeoms(10, 0)
{
	CreateBoneInstances();
}

AGeomTemplateInstance::AGeomTemplateInstance(const AGeomTemplateInstance& other) = default;
AGeomTemplateInstance& AGeomTemplateInstance::operator=(const AGeomTemplateInstance& other) = default;
AGeomTemplateInstance::~AGeomTemplateInstance() = default;

void AGeomTemplateInstance::UpdateGeom()
{
	UpdateBoneGeom();
}

void AGeomTemplateInstance::Traverse(ConstVisitor& visitor, const ATransform& transform) const
{
	const ATransform world(transform, GetTransform());
	for (int i = 0; i < m_pTemplate->m_aGeoms.GetNumElements(); ++i)
		m_pTemplate->m_aGeoms[i]->Traverse(visitor, world);
	for (int i = 0; i < m_aBoneGeoms.GetNumElements(); ++i)
		m_aBoneGeoms[i].Traverse(visitor, world);
	visitor.Visit(this, world);
}

bool AGeomTemplateInstance::Imp_FindRayIntersect(const ATransform& transform, const TVector3& origin,
                                                 const TVector3& direction, float maxDistance,
                                                 AGeomRayIntersectResult& result) const
{
	bool isHit = false;
	const auto test = [&](const AGeom& geom)
	{
		if (geom.Imp_FindRayIntersect(ATransform(transform, geom.GetTransform()), origin, direction, maxDistance,
		                              result))
			isHit = true;
	};
	for (int i = 0; i < m_pTemplate->m_aGeoms.GetNumElements(); ++i)
		test(*m_pTemplate->m_aGeoms[i]);
	for (int i = 0; i < m_aBoneGeoms.GetNumElements(); ++i)
		test(m_aBoneGeoms[i]);
	return isHit;
}

bool AGeomTemplateInstance::Imp_FindIntersect(const ATransform& transform, const AGeom* other, const ATransform&,
                                              AGeomIntersectResult& result) const
{
	bool isHit = false;
	const auto test = [&](const AGeom& geom)
	{
		if (geom.Imp_FindIntersect(ATransform(transform, geom.GetTransform()), other, other->GetTransform(), result))
			isHit = true;
	};
	for (int i = 0; i < m_pTemplate->m_aGeoms.GetNumElements(); ++i)
		test(*m_pTemplate->m_aGeoms[i]);
	for (int i = 0; i < m_aBoneGeoms.GetNumElements(); ++i)
		test(*m_aBoneGeoms[i].m_pGeom);
	return isHit;
}

void AGeomTemplateInstance::CreateBoneInstances()
{
	if (m_pObject == nullptr)
		return;
	for (int i = 0; i < m_pTemplate->m_aBoneGeoms.GetNumElements(); ++i)
	{
		const AGeom* geom = m_pTemplate->m_aBoneGeoms[i].geom;
		m_aBoneGeoms.Push(BoneGeomInstance(geom, i)).SetName(geom->GetName());
	}
	m_iLastBoneGeom = m_pTemplate->m_iLastBoneGeom;
}

void AGeomTemplateInstance::UpdateBoneGeom()
{
	if (m_pObject == nullptr || m_aBoneGeoms.GetNumElements() == 0)
		return;
	Toshi::TSkeletonInstance& skeleton =
	    *m_pObject->GetModelInstance()->GetSequence()->GetModelInstance()->GetSkeletonInstance();
	// Models have another axis up than the shapes: half a turn around the diagonal between both.
	const float half = static_cast<float>(std::sqrt(2.0)) / 2.0f;
	TMatrix44 toModel;
	toModel.SetFromQuaternion(Toshi::TQuaternion(0.0f, half, -half, 0.0f));
	TMatrix44 toShapes(toModel);
	toShapes.Invert();
	for (int i = 0; i < m_aBoneGeoms.GetNumElements(); ++i)
	{
		BoneGeomInstance& instance = m_aBoneGeoms[i];
		jpog::BoneGeom& boneGeom = m_pTemplate->m_aBoneGeoms[instance.m_iIndex];
		if (boneGeom.bone < 0)
			boneGeom.bone = skeleton.GetSkeleton()->GetBoneID(boneGeom.boneName.GetCString().GetString(0), 0);
		if (boneGeom.bone < 0) // not checked in the original
			continue;
		ATransform transform(toShapes);
		transform.Multiply(skeleton.GetBoneTransformCurrent(boneGeom.bone));
		transform.Multiply(toModel);
		instance.SetTransform(transform);
	}
}

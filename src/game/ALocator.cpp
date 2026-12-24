#include "game/ALocator.h"

#include "game/AModel.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

using Toshi::TMatrix44;
using Toshi::TQuaternion;
using Toshi::TVector3;

namespace
{

Toshi::TSkeletonInstance* GetSkeletonInstance(AModelInstanceData& model)
{
	return model.GetSequence()->GetModelInstance()->GetSkeletonInstance();
}

TMatrix44 GetWorldMatrix(AModelInstanceData& model, const TMatrix44& bone)
{
	TMatrix44 transform;
	model.GetSequence()->GetTransformObject()->GetLocalMatrix(transform);
	TMatrix44 matrix;
	matrix.Multiply(transform, bone);
	return matrix;
}

// The closest one with all of the flags to a position, if it is closer than `closest`, which can be null.
ALocator* FindClosest(const Toshi::TNodeList<ALocator>& locators, const TVector3& position, unsigned int flags,
                      ALocator* closest, float& closestDistance)
{
	for (ALocator* locator = locators.Begin(); locator != locators.End(); locator = locator->Next())
	{
		if ((locator->GetFlags() & flags) != flags)
			continue;
		TVector3 offset;
		locator->GetTranslate(offset);
		offset.Subtract(position);
		const float distance = offset.MagnitudeSq();
		if (closest == nullptr || distance < closestDistance)
		{
			closest = locator;
			closestDistance = distance;
		}
	}
	return closest;
}

template <class Matches> ALocator* Find(const Toshi::TNodeList<ALocator>& locators, Matches matches)
{
	for (ALocator* locator = locators.Begin(); locator != locators.End(); locator = locator->Next())
	{
		if (matches(*locator))
			return locator;
	}
	return nullptr;
}

} // namespace

ALocator::ALocator() : m_iID(-1), m_uiFlags(0), m_pBone(nullptr), m_pModel(nullptr)
{
}

ALocator::ALocator(const ALocator& other) = default;
ALocator& ALocator::operator=(const ALocator& other) = default;
ALocator::~ALocator() = default;

void ALocator::SetLocator(AModelInstanceData* model, int bone)
{
	Toshi::TSkeletonInstance* skeleton = GetSkeletonInstance(*model);
	m_iID = bone;
	m_pBone = skeleton->GetSkeleton()->GetBone(bone);
	m_pModel = model;
	if (skeleton->GetBoneTransformCurrent(bone)(3, 0) > 0.0f)
		m_uiFlags |= FLAG_POSITIVE_X;
}

int ALocator::GetID() const
{
	return m_iID;
}

const char* ALocator::GetName() const
{
	return m_pBone->GetResourceName().GetName();
}

void ALocator::SetFlags(unsigned int flags)
{
	m_uiFlags |= flags;
}

unsigned int ALocator::GetFlags()
{
	return m_uiFlags;
}

void ALocator::SetLocked(bool locked)
{
	if (locked)
		m_uiFlags |= FLAG_LOCKED;
	else
		m_uiFlags &= ~FLAG_LOCKED;
}

bool ALocator::IsLocked() const
{
	return (m_uiFlags & FLAG_LOCKED) != 0;
}

void ALocator::ReleaseLocator()
{
	m_pModel->m_pLocators->ReleaseLocator(*this);
}

void ALocator::GetTranslate(TVector3& translate)
{
	if (m_pModel->GetSequence() == nullptr)
	{
		translate = TVector3::VEC_ZERO;
		return;
	}
	const TMatrix44 matrix = GetWorldMatrix(*m_pModel, GetUpdatedBoneTransform());
	translate = TVector3(matrix(3, 0), matrix(3, 1), matrix(3, 2));
}

void ALocator::GetForward(TVector3& forward)
{
	if (m_pModel->GetSequence() == nullptr)
	{
		forward = TVector3::VEC_POSX; // the original then goes on and crashes
		return;
	}
	TQuaternion rotation;
	GetQuaternion(rotation);
	TQuaternion::RotateVector(forward, rotation, TQuaternion::VEC3_ZERO_ROTATION);
}

void ALocator::GetForwardX(TVector3& forward)
{
	if (m_pModel->GetSequence() == nullptr)
	{
		forward = TVector3::VEC_POSX;
		return;
	}
	const TMatrix44 matrix = GetWorldMatrix(*m_pModel, GetUpdatedBoneTransform());
	forward = TVector3(matrix(0, 0), matrix(0, 1), matrix(0, 2));
}

void ALocator::GetForwardY(TVector3& forward)
{
	if (m_pModel->GetSequence() == nullptr)
	{
		forward = TVector3::VEC_POSY;
		return;
	}
	const TMatrix44 matrix = GetWorldMatrix(*m_pModel, GetUpdatedBoneTransform());
	forward = TVector3(-matrix(1, 0), -matrix(1, 1), -matrix(1, 2));
}

void ALocator::GetForwardZ(TVector3& forward)
{
	if (m_pModel->GetSequence() == nullptr)
	{
		forward = TVector3::VEC_POSZ;
		return;
	}
	const TMatrix44 matrix = GetWorldMatrix(*m_pModel, GetUpdatedBoneTransform());
	forward = TVector3(matrix(2, 0), matrix(2, 1), matrix(2, 2));
}

void ALocator::GetTranslateTest(TVector3& translate)
{
	const TMatrix44 matrix = GetWorldMatrix(*m_pModel, GetUpdatedBoneTransform());
	translate = TVector3(matrix(3, 0), matrix(3, 1), matrix(3, 2));
}

void ALocator::GetQuaternion(TQuaternion& quaternion)
{
	TMatrix44::MatToQuat(quaternion, GetWorldMatrix(*m_pModel, GetUpdatedBoneTransform()));
}

void ALocator::GetEuler(TVector3& angles)
{
	TQuaternion rotation;
	GetQuaternion(rotation);
	float values[3];
	rotation.GetEulerXYZ(values);
	angles.Set(values);
}

void ALocator::GetLocalMatrix(TMatrix44& matrix)
{
	matrix = GetUpdatedBoneTransform();
}

void ALocator::ForceBoneUpdate()
{
	GetSkeletonInstance(*m_pModel)->UpdateState();
}

const TMatrix44& ALocator::GetUpdatedBoneTransform()
{
	return GetSkeletonInstance(*m_pModel)->GetBoneTransformCurrent(m_iID);
}

ALocatorSet::ALocatorSet() : m_uiFlags(0)
{
}

ALocatorSet::~ALocatorSet() = default;

bool ALocatorSet::AddLocator(ALocator& locator)
{
	locator.SetLocked(false);
	m_oFree.InsertTail(&locator);
	return true;
}

bool ALocatorSet::LockLocator(ALocator& locator)
{
	if (locator.IsLocked())
		return false;
	locator.SetLocked(true);
	m_oFree.Remove(&locator);
	m_oLocked.InsertTail(&locator);
	return true;
}

void ALocatorSet::ReleaseLocator(ALocator& locator)
{
	if (!locator.IsLocked())
		return;
	locator.SetLocked(false);
	m_oLocked.Remove(&locator);
	m_oFree.InsertTail(&locator);
}

ALocator* ALocatorSet::GetLocator(int id)
{
	const auto matches = [id](const ALocator& locator) { return locator.GetID() == id; };
	ALocator* locator = Find(m_oLocked, matches);
	return locator != nullptr ? locator : Find(m_oFree, matches);
}

ALocator* ALocatorSet::GetLocator(const Toshi::TCString& name)
{
	const auto matches = [&name](const ALocator& locator) { return name.CompareNoCase(locator.GetName(), -1) == 0; };
	ALocator* locator = Find(m_oLocked, matches);
	return locator != nullptr ? locator : Find(m_oFree, matches);
}

ALocator* ALocatorSet::GetFreeLocator()
{
	return m_oFree.Count() > 0 ? m_oFree.Begin() : nullptr;
}

ALocator* ALocatorSet::GetClosestFreeLocator(const TVector3& position, unsigned int flags)
{
	float distance = 0.0f;
	return FindClosest(m_oFree, position, flags, nullptr, distance);
}

ALocator* ALocatorSet::GetClosestLocator(const TVector3& position)
{
	float distance = 0.0f;
	ALocator* locator = FindClosest(m_oFree, position, 0, nullptr, distance);
	return FindClosest(m_oLocked, position, 0, locator, distance);
}

Toshi::TNodeList<ALocator>& ALocatorSet::GetFreeLocatorList()
{
	return m_oFree;
}

int ALocatorSet::GetNumFreeLocators()
{
	return m_oFree.Count();
}

int ALocatorSet::GetNumLocators()
{
	return m_oLocked.Count() + m_oFree.Count();
}

bool ALocatorSet::AreAnyLocatorsLocked()
{
	return m_oLocked.Count() > 0;
}

void ALocatorSet::SetFlags(unsigned int flags)
{
	m_uiFlags |= flags;
}

void ALocatorSet::ClearFlags(unsigned int flags)
{
	m_uiFlags &= ~flags;
}

bool ALocatorSet::GetFlags(unsigned int flags)
{
	return (m_uiFlags & flags) == flags;
}

#include "game/ALensFlareLocatorParticles.h"

#include "game/AAnimatableObject.h"
#include "game/AModel.h"
#include "game/AVisibleUnit.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

using Toshi::TMatrix44;
using Toshi::TVector3;

ALensFlareLocatorParticles::ALensFlareLocatorParticles() : m_pModel(nullptr)
{
}

ALensFlareLocatorParticles::~ALensFlareLocatorParticles() = default;

void ALensFlareLocatorParticles::Initialize()
{
	m_fFade = 0.0f;
	SetSize(0.0f, 6.0f);
	SetNumParticles(0);
	m_fLit = 1.0f;
}

void ALensFlareLocatorParticles::Deinitialize()
{
	SetNumParticles(0);
	m_pModel = nullptr;
	m_pUnit = nullptr;
}

AUnit* ALensFlareLocatorParticles::GetOwner()
{
	return m_pUnit ? m_pUnit->GetUnit() : nullptr;
}

void ALensFlareLocatorParticles::AttachToUnit(AVisibleUnit& unit)
{
	m_pUnit = jpog::GetUnitProxy(unit);
	m_pModel = unit.GetAnimatableObject()->GetModelInstance()->GetSequence();
	Attach(m_pModel);
}

bool ALensFlareLocatorParticles::Update(float deltaTime)
{
	if (GetOwner() == nullptr || m_pModel == nullptr || !ALensFlareParticles::Update(deltaTime))
		return false;
	if (m_aLights.empty())
		return true;
	TMatrix44 transform;
	m_pModel->GetTransformObject()->GetLocalMatrix(transform);
	Toshi::TSkeleton& skeleton = *m_pModel->GetModelInstance()->GetSkeletonInstance()->GetSkeleton();
	for (Light& light : m_aLights)
	{
		TMatrix44 matrix;
		matrix.Multiply(transform, jpog::GetBaseTransform(*skeleton.GetBone(light.iBone)));
		light.vPosition = TVector3(matrix(3, 0), matrix(3, 1), matrix(3, 2));
	}
	m_vPosition = m_aLights.front().vPosition;
	return true;
}

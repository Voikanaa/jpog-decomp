#include "game/ADeployArtifactServiceTarget.h"

#include "game/ASaveData.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ADeployArtifactServiceTarget, AServiceTarget)

ADeployArtifactServiceTarget::ADeployArtifactServiceTarget() : m_vTargetPos(0.0f, 0.0f, 0.0f)
{
}

ADeployArtifactServiceTarget::ADeployArtifactServiceTarget(const TVector3& position, int artifactType)
    : AServiceTarget(nullptr, TARGET_DEPLOY_ARTIFACT, 100, 0), m_vTargetPos(position), m_iArtifactType(artifactType)
{
}

ADeployArtifactServiceTarget::~ADeployArtifactServiceTarget() = default;

bool ADeployArtifactServiceTarget::Serialise(ASaveData& data)
{
	AServiceTarget::Serialise(data);
	data.PutValue("m_vTargetPos", m_vTargetPos);
	return true;
}

bool ADeployArtifactServiceTarget::Deserialise(ASaveData& data)
{
	AServiceTarget::Deserialise(data);
	data.GetValue("m_vTargetPos", m_vTargetPos);
	return true;
}

bool ADeployArtifactServiceTarget::IsMatch(AUnit*) const
{
	return false;
}

bool ADeployArtifactServiceTarget::IsMatch(AServiceTarget&) const
{
	return false;
}

bool ADeployArtifactServiceTarget::IsValid() const
{
	return true;
}

JPOG_CONST_RESULT TVector3 ADeployArtifactServiceTarget::GetTargetPos() const
{
	return m_vTargetPos;
}

bool ADeployArtifactServiceTarget::IsUnitTarget() const
{
	return false;
}

int ADeployArtifactServiceTarget::GetArtifactType()
{
	return m_iArtifactType;
}

TVector3& ADeployArtifactServiceTarget::GetTargetPos()
{
	return m_vTargetPos;
}

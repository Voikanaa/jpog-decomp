#include "game/AParticles.h"

#include "toshi/kernel/math/TPlane.h"

#include <algorithm>

using Toshi::TVector3;

void AParticles::Deinitialize()
{
}

unsigned int AParticles::GetVertsPerNumParticles(unsigned int count)
{
	return count * 4;
}

AParticles::MESH AParticles::GetMeshType()
{
	return AParticleSystem::MESH_NONE;
}

AUnit* AParticles::GetOwner()
{
	return nullptr;
}

unsigned int AParticles::GetMaxNumParticles()
{
	return m_uiNumParticles;
}

unsigned int AParticles::GetMinNumParticles()
{
	return 0;
}

void AParticles::SetNumVisibleParticles(unsigned int count)
{
	m_uiNumVisible = static_cast<unsigned short>(count);
}

void AParticles::SetNumParticles(unsigned int count)
{
	m_uiNumParticles = static_cast<unsigned short>(count);
	m_uiNumVisible = std::min(m_uiNumVisible, m_uiNumParticles);
}

float AParticles::GetFadeFactor()
{
	return 1.0f / (110.0f * 110.0f);
}

void AParticles::SetSize(float, float)
{
}

bool AParticles::IsVisible()
{
	return IsBallVisible(m_vPosition, 7.0f);
}

void AParticles::SetMaterial(MATERIAL material)
{
	m_eMaterial = material;
	m_iBlendMode = 0;
}

bool AParticles::IsBeforeScene()
{
	return false;
}

bool AParticles::IsBallVisible(const TVector3& position, float radius)
{
	AParticleSystem& system = *AParticleSystem::GetInstance();
	const Toshi::TPlane* planes = system.GetCurClipPlanes();
	return std::none_of(planes, planes + system.GetNumClipPlanes(),
	                    [&](const Toshi::TPlane& plane)
	                    {
		                    const auto distance = static_cast<float>(
		                        static_cast<double>(TVector3::DotProduct(plane.GetNormal(), position)) -
		                        static_cast<double>(plane.GetD()));
		                    return -radius > distance;
	                    });
}

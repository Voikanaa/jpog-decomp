#include "game/ACloudParticles.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <cmath>
#include <utility>

using Toshi::TMath;
using Toshi::TVector3;
using Toshi::TVector4;

namespace
{

constexpr int NUM_FRAMES = 3;

} // namespace

ACloudParticles::ACloudParticles()
{
	m_uiColour = GetColour(1.0f, 1.0f, 1.0f, 0.5f);
}

void ACloudParticles::Initialize()
{
	SetNumParticles(m_oNew.uiCount);
	Place(0, m_uiNumParticles);
}

void ACloudParticles::Deinitialize()
{
	SetNumParticles(0);
}

unsigned int ACloudParticles::GetMinNumParticles()
{
	return m_uiNumParticles;
}

void ACloudParticles::SetNumParticles(unsigned int count)
{
	const unsigned int oldCount = m_uiNumParticles;
	AArrayParticles::SetNumParticles(count);
	if (oldCount < m_uiNumParticles)
	{
		Place(oldCount, m_uiNumParticles);
		m_uiNumVisible = m_uiNumParticles;
	}
}

bool ACloudParticles::IsVisible()
{
	return true;
}

bool ACloudParticles::IsBeforeScene()
{
	return true;
}

void ACloudParticles::Place(unsigned int first, unsigned int end)
{
	constexpr float HEIGHT_RANGE = 8.0f;
	constexpr float RADIUS_RANGE = 10.0f;
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (unsigned int i = first; i < end; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.fTurn = random.GetFloat2() * TMath::PI;
		particle.fLife = random.GetFloat();
		const float radius = m_fRadius - particle.fLife * RADIUS_RANGE;
		const auto angle = static_cast<double>(particle.fTurn);
		particle.vPosition = TVector3(static_cast<float>(std::sin(angle)) * radius + m_vPosition.x,
		                              m_fHeight - particle.fLife * HEIGHT_RANGE,
		                              static_cast<float>(std::cos(angle)) * radius + m_vPosition.z);
		// The original also gives each a random grey, but draws them in the colour of all.
		random.GetFloat();
		random.GetFloat();
	}
}

TVector3 ACloudParticles::GetPlace(const Particle& particle, const TVector3& centre) const
{
	const float radius = m_fRadius - particle.fLife;
	const auto angle = static_cast<double>(particle.fTurn);
	return TVector3(static_cast<float>(std::sin(angle)) * radius + centre.x, particle.vPosition.y,
	                static_cast<float>(std::cos(angle)) * radius + centre.z);
}

void ACloudParticles::Change(unsigned int count, const TVector4& colour, float startSize, float endSize, float time)
{
	m_oOld = m_oNew;
	m_oNew = {count, colour, startSize, endSize};
	m_fTime = 0.0f;
	m_fChangeTime = time;
	m_bIsChanging = true;
	const unsigned int oldCount = m_uiNumParticles;
	if (oldCount > count)
		return; // the others disappear first
	SetNumParticles(count);
	Place(oldCount, m_uiNumParticles);
	for (unsigned int i = oldCount; i < m_uiNumParticles; ++i)
		m_aParticles[i].fLife = 0.0f;
}

void ACloudParticles::UpdateChange(float deltaTime)
{
	m_fTime += deltaTime;
	TVector4 colour = m_oNew.vColour;
	if (m_fTime > m_fChangeTime)
	{
		m_bIsChanging = false;
		m_fStartSize = m_oNew.fStartSize;
		m_fEndSize = m_oNew.fEndSize;
		SetNumParticles(m_oNew.uiCount);
	}
	else
	{
		const float part = m_fTime / m_fChangeTime;
		m_fStartSize = TMath::LERP(m_oOld.fStartSize, m_oNew.fStartSize, part);
		m_fEndSize = TMath::LERP(m_oOld.fEndSize, m_oNew.fEndSize, part);
		const bool isFewer = m_oOld.uiCount >= m_oNew.uiCount;
		for (unsigned int i = isFewer ? m_oNew.uiCount : m_oOld.uiCount; i < m_uiNumParticles; ++i)
			m_aParticles[i].fLife = isFewer ? 1.0f - part : part;
		colour.Lerp(m_oOld.vColour, m_oNew.vColour, part);
	}
	m_uiColour = GetColour(colour.x, colour.y, colour.z, colour.w);
}

bool ACloudParticles::Update(float deltaTime)
{
	constexpr float SPEED = 0.01f;
	constexpr float MAX_MOVE = 8.0f;
	constexpr float MOVE_TURN = 0.005f; // for each metre the camera moved to the side
	const ACamera* camera = jpog::GetCameraManager()->GetActiveCamera();
	TVector3 facing;
	camera->GetFacing(facing);
	TVector3 side;
	side.CrossProduct(facing, TVector3::VEC_NEGY);
	TVector3 moved = m_vPosition;
	moved.Subtract(camera->GetFocalPoint());
	if (m_bIsChanging)
		UpdateChange(deltaTime);
	float turn = SPEED * deltaTime;
	const float sideways = moved.x * side.x + moved.z * side.z;
	// Quirk `cloud-turn`: only to one side, as the original doesn't look at negative values.
	if (sideways < MAX_MOVE && sideways > 0.0f)
		turn += MOVE_TURN * sideways;
	for (unsigned int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.fTurn += turn;
		if (particle.fTurn > TMath::TWO_PI)
			particle.fTurn -= TMath::TWO_PI;
		particle.vPosition = GetPlace(particle, m_vPosition);
	}
	return true;
}

// Each is a wide picture that leans towards the camera.
void ACloudParticles::Render()
{
	constexpr float HALF_HEIGHT = 15.0f;
	constexpr float HALF_WIDTH = HALF_HEIGHT * 3.0f;
	constexpr float LEAN = -25.0f;
	if (m_uiNumParticles == 0 || m_uiNumVisible == 0)
		return;
	m_vPosition = jpog::GetCameraManager()->GetActiveCamera()->GetFocalPoint();
	AParticleSystem& system = *AParticleSystem::GetInstance();
	const TVector3 right = system.GetRightVertOffset() * HALF_WIDTH;
	const TVector3 up = system.GetUpVertOffset() * HALF_HEIGHT;
	TVector3 lean;
	lean.CrossProduct(system.GetUpVertOffset(), system.GetRightVertOffset());
	lean.y = 0.0f;
	lean.Normalise();
	lean.Multiply(LEAN);
	const TVector3 offsets[] = {up * -1.0f + right * -1.0f, up + right * -1.0f + lean, up * -1.0f + right,
	                            up + right + lean};
	DrawPictures(m_uiNumVisible,
	             [&](int index, Vertex* corners)
	             {
		             Particle& particle = m_aParticles[static_cast<std::size_t>(index)];
		             particle.vPosition = GetPlace(particle, m_vPosition);
		             SetTexture(corners, FRAMES_3, index % NUM_FRAMES);
		             TurnTextureOver(corners);
		             const auto alpha =
		                 static_cast<unsigned int>(TMath::TruncToInt(m_oNew.vColour.w * 255.0f * particle.fLife));
		             SetColour(corners, (m_uiColour & 0xFFFFFF) | alpha << 24);
		             const float size = TMath::LERP(m_fStartSize, m_fEndSize, particle.fLife);
		             for (int i = 0; i < 4; ++i)
			             corners[i].vPosition = offsets[i] * size + particle.vPosition;
	             });
}

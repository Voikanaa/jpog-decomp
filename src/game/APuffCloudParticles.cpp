#include "game/APuffCloudParticles.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AParkManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <cmath>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr float MIN_CAMERA_HEIGHT = -40.0f; // they are only there when it is higher

// Clouds don't all move at the same speed. Quirk `cloud-speed`: the original adds this for each update, however long it
// is.
float GetExtraStep(unsigned int cloud)
{
	return static_cast<float>(cloud % 8) * 0.2f / 8.0f;
}

} // namespace

APuffCloudParticles::APuffCloudParticles()
    : m_uiNumClouds(5), m_fInnerRadius(50.0f), m_fOuterRadius(80.0f), m_vWind(0.1f, 0.0f, 0.7f), m_fSpeed(2.5f),
      m_fMinAlpha(0.025f), m_fMaxAlpha(0.07f), m_fLength(10.0f), m_bFollowsCamera(false)
{
	m_vWind.Normalise();
	m_fLifeLostPerSecond = 0.0f;
	SetSize(20.0f, 50.0f);
}

void APuffCloudParticles::SetFollowsCamera(bool followsCamera)
{
	m_bFollowsCamera = followsCamera;
	m_uiNumParticles = followsCamera ? 80 : 150;
	m_uiNumClouds = followsCamera ? 8 : 50;
	m_fEndSize = followsCamera ? 25.0f : 50.0f;
	m_fStartSize = followsCamera ? 15.0f : 20.0f;
	m_fInnerRadius = followsCamera ? 100.0f : 50.0f;
	m_fOuterRadius = followsCamera ? 120.0f : 80.0f;
	m_fSpeed = followsCamera ? 5.5f : 2.5f;
	m_fMinAlpha = 0.025f;
	m_fMaxAlpha = 0.07f;
	m_fLength = followsCamera ? 100.0f : 10.0f;
	if (followsCamera)
		return; // the wind is the park's
	m_vWind = TVector3(0.1f, 0.0f, 0.7f);
	m_vWind.Normalise();
}

TVector3 APuffCloudParticles::GetAnyGrey()
{
	const float grey = jpog::GetGameRandom().GetFloat() * 0.3f + 0.7f;
	return TVector3(grey, grey, grey);
}

TVector3 APuffCloudParticles::GetPuffStep() const
{
	return m_vWind * (static_cast<float>(m_uiNumClouds) / static_cast<float>(m_uiNumParticles) * m_fLength);
}

// Random numbers that are all puffs together.
void APuffCloudParticles::SetNumPuffs()
{
	std::vector<float> sizes;
	float sum = 0.0f;
	for (unsigned int i = 0; i < m_uiNumClouds; ++i)
	{
		sizes.push_back(TMath::LERP(m_fStartSize, m_fEndSize, jpog::GetGameRandom().GetFloat()));
		sum += sizes.back();
	}
	unsigned int count = 0;
	for (unsigned int i = 0; i + 1 < m_uiNumClouds; ++i)
	{
		m_aClouds[i].uiNumPuffs =
		    static_cast<unsigned int>(TMath::TruncToInt(sizes[i] / sum * static_cast<float>(m_uiNumParticles)));
		count += m_aClouds[i].uiNumPuffs;
	}
	m_aClouds.back().uiNumPuffs = m_uiNumParticles - count;
}

void APuffCloudParticles::Initialize()
{
	constexpr float FIRST_ALPHA = 0.4f;
	constexpr float OUTER_LIFE = 0.8f; // a longer life is a smaller picture
	m_aClouds.assign(m_uiNumClouds, Cloud());
	if (m_uiNumClouds == 0)
		return;
	SetNumPuffs();
	Toshi::TRandom& random = jpog::GetGameRandom();
	const auto getAnyPlace = [&]
	{
		TVector3 place = m_vPosition;
		place.x += random.GetFloat2() * m_fInnerRadius;
		place.z += random.GetFloat2() * m_fInnerRadius;
		return place;
	};
	m_aClouds[0].vColour = GetAnyGrey();
	m_aClouds[0].fAlpha = FIRST_ALPHA;
	TVector3 place = getAnyPlace();
	const TVector3 step = GetPuffStep();
	unsigned int index = 0;
	unsigned int puff = 0;
	for (unsigned int i = 0; i < m_uiNumParticles; ++i, ++puff)
	{
		if (puff >= m_aClouds[index].uiNumPuffs && index + 1 < m_uiNumClouds)
		{
			puff = 0;
			++index;
			m_aClouds[index].vColour = GetAnyGrey();
			m_aClouds[index].fAlpha = TMath::LERP(m_fMinAlpha, m_fMaxAlpha, random.GetFloat());
			random.GetFloat(); // for a distance that isn't used
			place = getAnyPlace();
		}
		const Cloud& cloud = m_aClouds[index];
		Particle& particle = m_aParticles[i];
		particle.vPosition = place;
		particle.uiColour = GetColour(cloud.vColour.x, cloud.vColour.y, cloud.vColour.z, cloud.fAlpha);
		place.Add(step);
		// The ones in the middle are the largest. The original divides by 0 for a cloud of one.
		const unsigned int half = cloud.uiNumPuffs / 2;
		float edge = 1.0f;
		if (half > 0)
			edge = puff > half ? static_cast<float>(puff - half) / static_cast<float>(half)
			                   : 1.0f - static_cast<float>(puff) / static_cast<float>(half);
		particle.fLife = TMath::LERP(OUTER_LIFE, 1.0f, edge);
		TMath::Clip(particle.fLife, 0.0f, 1.0f);
	}
}

void APuffCloudParticles::Deinitialize()
{
	SetNumParticles(0);
	m_aClouds.clear();
	m_uiNumClouds = 0;
	m_bFollowsCamera = false;
}

unsigned int APuffCloudParticles::GetMinNumParticles()
{
	return m_uiNumParticles;
}

float APuffCloudParticles::GetFadeFactor()
{
	return 1.0f / (1000.0f * 1000.0f);
}

bool APuffCloudParticles::IsVisible()
{
	return true;
}

void APuffCloudParticles::Restart(Cloud& cloud, unsigned int first)
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	cloud.fAge = 0.0f;
	cloud.fAlpha = TMath::LERP(m_fMinAlpha, m_fMaxAlpha, random.GetFloat());
	cloud.vColour = GetAnyGrey();
	TVector3 side = m_vWind;
	side.RotateY(TMath::HALF_PI);
	side.Multiply(random.GetFloat2() * m_fInnerRadius);
	TVector3 place = m_vWind * -m_fOuterRadius;
	place.Add(side);
	place.Add(m_vPosition);
	const TVector3 step = GetPuffStep();
	for (unsigned int i = 0; i < cloud.uiNumPuffs; ++i)
	{
		m_aParticles[first + i].vPosition = place;
		place.Add(step);
	}
}

float APuffCloudParticles::GetFade(float distanceSquared) const
{
	if (distanceSquared < m_fInnerRadius * m_fInnerRadius)
		return 1.0f;
	if (distanceSquared >= m_fOuterRadius * m_fOuterRadius)
		return 0.0f;
	const auto distance = static_cast<float>(std::sqrt(static_cast<double>(distanceSquared)));
	return 1.0f - (distance - m_fInnerRadius) / (m_fOuterRadius - m_fInnerRadius);
}

void APuffCloudParticles::Move(const Cloud& cloud, unsigned int first, float fade, const TVector3& step)
{
	const unsigned int colour = GetColour(cloud.vColour.x, cloud.vColour.y, cloud.vColour.z, fade * cloud.fAlpha);
	for (unsigned int i = first; i < first + cloud.uiNumPuffs; ++i)
	{
		m_aParticles[i].uiColour = colour;
		m_aParticles[i].vPosition.Add(step);
	}
}

bool APuffCloudParticles::Update(float deltaTime)
{
	constexpr float START_TIME = 2.0f;     // they appear slowly
	constexpr float MIN_UNSEEN_AGE = 5.0f; // around the camera
	constexpr float MIN_AGE = 7.0f;
	AWeatherManager* weather = nullptr;
	if (m_bFollowsCamera)
	{
		const TVector3& camera = jpog::GetCameraManager()->GetActiveCamera()->GetPosition();
		weather = AParkManager::GetWeatherManager();
		m_vWind = weather->GetWindDir();
		if (!(camera.y <= MIN_CAMERA_HEIGHT))
			return true;
		m_vPosition.x = camera.x;
		m_vPosition.z = camera.z;
	}
	unsigned int first = 0;
	for (unsigned int i = 0; i < m_aClouds.size(); ++i)
	{
		Cloud& cloud = m_aClouds[i];
		const TVector3 place = m_aParticles[first].vPosition;
		float speed = m_fSpeed;
		if (weather)
			speed = TMath::LERP(1.0f, m_fSpeed, weather->GetWindMagAtPos(place.x, place.z));
		cloud.fAge += deltaTime;
		const TVector3 step = m_vWind * (deltaTime * speed + GetExtraStep(i));
		const float distance = TVector3::DistanceSq(place, m_vPosition);
		float fade = GetFade(distance);
		bool isGone;
		if (m_bFollowsCamera)
		{
			const float limit = m_fOuterRadius * 1.25f;
			isGone = distance >= m_fInnerRadius * m_fInnerRadius &&
			         (distance > limit * limit || (cloud.fAge > MIN_UNSEEN_AGE && !IsBallVisible(place, 10.0f)));
			if (cloud.fAge < START_TIME)
			{
				isGone = false;
				fade = cloud.fAge * 0.5f;
			}
		}
		else
			isGone = cloud.fAge > MIN_AGE && distance > m_fOuterRadius * m_fOuterRadius;
		if (isGone)
		{
			Restart(cloud, first);
			fade = 0.0f;
		}
		Move(cloud, first, fade, step);
		first += cloud.uiNumPuffs;
	}
	return true;
}

void APuffCloudParticles::Render()
{
	if (m_bFollowsCamera && jpog::GetCameraManager()->GetActiveCamera()->GetPosition().y >= MIN_CAMERA_HEIGHT)
		return;
	AArrayParticles::Render();
}

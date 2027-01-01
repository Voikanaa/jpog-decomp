#include "game/AButterflyParticles.h"

#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <algorithm>
#include <cmath>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int VERTICES = 6;
constexpr float WING_SIZE = 0.3f;

} // namespace

bool AButterflyParticles::m_bHaveWingsSpeed = false;
bool AButterflyParticles::m_bHaveWingsMoved = false;
AButterflyParticles::Wings AButterflyParticles::m_aWings[NUM_WINGS];

AButterflyParticles::AButterflyParticles() : m_fTurnTime(0.0f)
{
	if (m_bHaveWingsSpeed)
		return;
	m_bHaveWingsSpeed = true;
	for (Wings& wings : m_aWings)
		wings = {0.0f, jpog::GetGameRandom().GetFloat2() * 2.25f + 8.0f, 0.0f, 0.0f, 0.0f};
}

void AButterflyParticles::Initialize()
{
	m_vPosition.y = std::min(m_vPosition.y, -1.0f); // above the ground
	m_fRadius = 10.0f;
	m_fStartRadius = 10.0f;
	m_fHeight = -7.0f;
	m_fVelocityRange = 3.0f;
	m_fFallRange = 1.0f;
	m_fMinFall = 0.0f;
	m_fMinSpeed = 1.4f;
	m_fMaxSpeed = 3.4f;
	m_fTurnSpeed = 0.45f;
	m_fTurnTime = 2.0f;
	m_fHeightRange = 4.0f;
	PlaceButterflies(0, m_uiNumParticles);
}

void AButterflyParticles::SetNumParticles(unsigned int count)
{
	const unsigned int oldCount = m_uiNumParticles;
	AArrayParticles::SetNumParticles(count);
	m_aFlights.resize(m_aParticles.size());
	PlaceButterflies(oldCount, m_uiNumParticles);
}

void AButterflyParticles::PlaceButterflies(unsigned int first, unsigned int end)
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (unsigned int i = first; i < end; ++i)
	{
		TVector3& position = m_aParticles[i].vPosition;
		position = m_vPosition;
		position.y = random.GetFloat2() * m_fHeightRange + m_fHeight;
		position.x += random.GetFloat2() * m_fStartRadius;
		position.z += random.GetFloat2() * m_fStartRadius;
		m_aFlights[i].fSpeed = random.GetFloat() * (m_fMaxSpeed - m_fMinSpeed) + m_fMinSpeed;
		m_aFlights[i].fAngle = random.GetFloat() * TMath::TWO_PI;
		// The original gives each a random colour, but draws them in white.
		const float red = random.GetFloat();
		const float green = random.GetFloat();
		m_aParticles[i].uiColour = GetColour(red, green, random.GetFloat(), 1.0f);
	}
}

unsigned int AButterflyParticles::GetVertsPerNumParticles(unsigned int count)
{
	return count * VERTICES;
}

void AButterflyParticles::MoveWings(float deltaTime)
{
	constexpr float PART = 0.8f;
	if (m_bHaveWingsMoved)
		return;
	m_bHaveWingsMoved = true;
	for (Wings& wings : m_aWings)
	{
		wings.fAngle += wings.fAngleSpeed * deltaTime;
		float angle = wings.fAngle;
		TMath::NormaliseAngle(angle);
		const float sine = TMath::Abs(static_cast<float>(std::sin(static_cast<double>(angle))));
		const float cosine = TMath::Abs(static_cast<float>(std::cos(static_cast<double>(angle))));
		wings.fBody = cosine * WING_SIZE;
		wings.fWidth = sine * WING_SIZE * PART;
		wings.fTip = -cosine * WING_SIZE * PART + wings.fBody;
	}
}

bool AButterflyParticles::Update(float deltaTime)
{
	MoveWings(deltaTime);
	Toshi::TRandom& random = jpog::GetGameRandom();
	int turning = -1;
	if (m_uiNumVisible > 0)
	{
		m_fTurnTime -= deltaTime;
		if (m_fTurnTime < 0.0f)
		{
			m_fTurnTime = 6.0f / static_cast<float>(m_uiNumVisible);
			turning = random.GetInt(0, m_uiNumVisible);
		}
	}
	for (unsigned int i = 0; i < m_uiNumVisible; ++i)
	{
		TVector3& position = m_aParticles[i].vPosition;
		auto& [speed, angle] = m_aFlights[i];
		if (turning == static_cast<int>(i))
			angle += (random.GetFloat() * 0.1f + 0.1f) * TMath::PI * deltaTime * 0.0333333351f;
		if (IsFarAway(position, m_fRadius))
		{
			const float turn = TMath::PI * deltaTime * m_fTurnSpeed;
			angle += i % 2 != 0 ? turn : -turn;
			if (speed < m_fMinSpeed)
				speed += deltaTime * m_fSpeedUp * speed;
		}
		else if (speed < m_fMinSpeed)
			speed += deltaTime * m_fSpeedUp;
		else if (speed > m_fMaxSpeed)
			speed -= deltaTime * m_fSlowDown;
		if (angle > TMath::TWO_PI)
			angle -= TMath::TWO_PI;
		else if (angle < -TMath::TWO_PI)
			angle += TMath::TWO_PI;

		float sine = 0.0f;
		float cosine = 0.0f;
		TMath::SinCos(angle, sine, cosine);
		position.x += sine * speed * deltaTime;
		position.z += cosine * speed * deltaTime;
		float wave = static_cast<float>(i % 8) * m_aWings[0].fAngle * 0.01f;
		TMath::NormaliseAngle(wave);
		position.y = static_cast<float>(std::sin(static_cast<double>(wave))) * 4.5f - 6.0f + m_vPosition.y;
	}
	return true;
}

void AButterflyParticles::Render()
{
	constexpr float HALF_LENGTH = 0.5f * WING_SIZE;
	if (m_uiNumVisible == 0)
		return;
	m_bHaveWingsMoved = false;
	DrawShapes(std::min(m_uiNumVisible, m_uiNumParticles), VERTICES,
	           [&](int index, Vertex* corners)
	           {
		           // A quarter of the texture for each kind. The middle of the lower ones is a bit off, as in the
		           // original.
		           const int kind = index % NUM_WINGS;
		           const float left = kind < 2 ? 0.05f : 0.55f;
		           const float right = kind < 2 ? 0.5f : 1.0f;
		           const float top = kind % 2 == 0 ? 0.0f : 0.5f;
		           const float bottom = top + 0.5f;
		           const float otherRight = kind < 2 ? 0.55f : 1.0f;
		           const float textures[VERTICES][2] = {{left, bottom},    {left, top},    {right, bottom},
		                                                {otherRight, top}, {left, bottom}, {left, top}};
		           for (int i = 0; i < VERTICES; ++i)
		           {
			           corners[i].fU = textures[i][0];
			           corners[i].fV = textures[i][1];
			           corners[i].uiColour = GetColour(1.0f, 1.0f, 1.0f, 1.0f);
		           }

		           float sine = 0.0f;
		           float cosine = 0.0f;
		           TMath::SinCos(m_aFlights[index].fAngle, sine, cosine);
		           const Wings& wings = m_aWings[kind];
		           const TVector3 ahead(sine * HALF_LENGTH, 0.0f, cosine * HALF_LENGTH);
		           const TVector3 side(-wings.fWidth * cosine, 0.0f, wings.fWidth * sine);
		           const TVector3& position = m_aParticles[index].vPosition;
		           const TVector3 offsets[VERTICES] = {{side.x - ahead.x, wings.fTip, side.z - ahead.z},
		                                               {side.x + ahead.x, wings.fTip, side.z + ahead.z},
		                                               {-ahead.x, wings.fBody, -ahead.z},
		                                               {ahead.x, wings.fBody, ahead.z},
		                                               {-side.x - ahead.x, wings.fTip, -side.z - ahead.z},
		                                               {ahead.x - side.x, wings.fTip, ahead.z - side.z}};
		           for (int i = 0; i < VERTICES; ++i)
			           corners[i].vPosition = position + offsets[i];
	           });
}

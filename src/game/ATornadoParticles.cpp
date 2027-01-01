#include "game/ATornadoParticles.h"

#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"

#include <cmath>

using Toshi::TMath;
using Toshi::TVector3;
using Toshi::TVector4;

namespace
{

constexpr int TORNADO_SOUND = 750;
constexpr float TOP = -50.0f;
constexpr float SLICE_HEIGHT = -1.0f;
constexpr int NUM_WALLS = 18;
constexpr int COLUMNS = 4; // of corners
constexpr int WALL_CORNERS = COLUMNS * 2;

// Where the part of a ring ends, and how long it is.
constexpr float GetRingTop(int ring)
{
	return static_cast<float>(ring + 1) / 4.0f * TOP;
}

float Sin(float angle)
{
	return static_cast<float>(std::sin(static_cast<double>(angle)));
}

float Cos(float angle)
{
	return static_cast<float>(std::cos(static_cast<double>(angle)));
}

float Square(float value)
{
	return value * value;
}

// From brown dust at the ground to grey.
TVector4 GetSliceColour(float height)
{
	const TVector4 bottom(0.698039234f, 0.654901981f, 0.549019635f, 0.349999994f);
	const TVector4 middle(0.658823550f, 0.698039234f, 0.549019635f, 0.150000006f);
	const TVector4 top(0.635294139f, 0.666666687f, 0.666666687f, 0.050000001f);
	TVector4 colour = bottom;
	if (height > 0.6f)
		colour.Lerp(middle, top, (height - 0.65f) * 2.5000002f); // starts a bit below the middle colour
	else if (height > 0.25f)
		colour.Lerp(bottom, middle, (height - 0.25f) * 2.85714269f);
	return colour;
}

} // namespace

AUnit* ATornadoParticles::GetOwner()
{
	return m_pOwner ? m_pOwner->GetUnit() : nullptr;
}

unsigned int ATornadoParticles::GetMinNumParticles()
{
	return m_uiNumParticles;
}

void ATornadoParticles::SetNumParticles(unsigned int count)
{
	m_uiNumParticles = static_cast<unsigned short>(count);
	m_aSlices.resize(m_uiNumParticles);
}

bool ATornadoParticles::IsVisible()
{
	return IsBallVisible(m_vPosition, 10.0f);
}

void ATornadoParticles::SetOwner(AUnit* unit)
{
	m_pOwner = jpog::GetUnitProxy(*unit);
}

void ATornadoParticles::FadeIn(float seconds)
{
	m_fFadeTime = seconds;
	m_eFade = FADE_IN;
}

void ATornadoParticles::FadeOut(float seconds)
{
	m_fFadeTime = seconds;
	m_eFade = FADE_OUT;
}

void ATornadoParticles::Initialize()
{
	constexpr float SPREAD = 5.0f;
	SetNumParticles(SLICES);
	if (AUnit* owner = GetOwner())
		owner->GetSteer().GetPosition(m_vPosition);
	m_fAlpha = 0.0f;
	ASoundManager& sounds = *ASoundManager::GetInstance();
	m_iSound = sounds.PlaySound3D(TORNADO_SOUND, m_vPosition, 1, 1.0f);
	sounds.SetVolume(m_iSound, 0.0f);
	sounds.SetPosition(m_iSound, m_vPosition);
	sounds.SetPaused(m_iSound, false);
	m_bHasFadedOut = false;

	Toshi::TRandom& random = jpog::GetGameRandom();
	for (Slice& slice : m_aSlices)
	{
		slice.vPosition = m_vPosition;
		slice.vPosition.x += random.GetFloat2() * SPREAD;
		slice.vPosition.z += random.GetFloat2() * SPREAD;
		slice.fAngle = random.GetFloat() * 3.0f;
	}
	for (Ring& ring : m_aRings)
		ring.fAngle = random.GetFloat() * TMath::PI;
	for (Debris& debris : m_aDebris)
	{
		Toshi::TQuaternion& rotation = debris.qRotation;
		rotation.x = random.GetFloat2();
		rotation.y = random.GetFloat2();
		rotation.z = random.GetFloat2();
		rotation.w = random.GetFloat2();
		const float length =
		    rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z + rotation.w * rotation.w;
		rotation /= static_cast<float>(std::sqrt(static_cast<double>(length)));
		debris.fAngle = random.GetFloat2() * TMath::PI;
		debris.vPosition = m_vPosition;
	}
}

void ATornadoParticles::Deinitialize()
{
	ASoundManager::GetInstance()->StopSound(m_iSound);
	m_iSound = -1;
	SetNumParticles(0);
	m_pOwner = nullptr;
}

bool ATornadoParticles::Update(float deltaTime)
{
	if (AUnit* owner = GetOwner())
		owner->GetSteer().GetPosition(m_vPosition);
	if (!UpdateFade(deltaTime))
		return false;
	ASoundManager::GetInstance()->SetPosition(m_iSound, m_vPosition);
	MoveRings(deltaTime);
	MoveSlices(deltaTime);
	return true;
}

// False when it has ended.
bool ATornadoParticles::UpdateFade(float deltaTime)
{
	if (m_eFade == FADE_NONE)
		return true;
	const float step = deltaTime / m_fFadeTime;
	m_fAlpha += m_eFade == FADE_IN ? step : -step;
	if (m_eFade == FADE_OUT && m_fAlpha < 0.0f)
	{
		m_fAlpha = 0.0f;
		m_eFade = FADE_NONE;
		m_bHasFadedOut = true;
		ASoundManager::GetInstance()->StopSound(m_iSound);
		m_iSound = -1;
		return false;
	}
	if (m_eFade == FADE_IN && m_fAlpha > 1.0f)
	{
		m_fAlpha = 1.0f;
		m_eFade = FADE_NONE;
	}
	ASoundManager::GetInstance()->SetVolume(m_iSound, m_fAlpha);
	return true;
}

void ATornadoParticles::MoveRings(float deltaTime)
{
	const float step = deltaTime * 0.2f;
	float turn = step; // higher rings are faster
	for (Ring& ring : m_aRings)
	{
		ring.fRadius = Sin(turn) * ring.fSwing + ring.fMiddle;
		ring.fAngle += turn;
		ring.fX = Sin(ring.fAngle) * ring.fRadius;
		ring.fZ = Cos(ring.fAngle) * ring.fRadius;
		turn += step;
	}
}

void ATornadoParticles::MoveSlices(float deltaTime)
{
	const float top = m_vPosition.y + TOP;
	float height = m_vPosition.y;
	int number = 0;
	for (int i = 0; i < m_uiNumParticles; ++i)
	{
		Slice& slice = m_aSlices[i];
		slice.vPosition = TVector3(m_vPosition.x, height, m_vPosition.z);
		// Quirk `tornado-ring-height`: the original compares the height in the world, not that over the ground.
		if (height < GetRingTop(number) && number + 1 < NUM_RINGS)
			++number;
		const Ring& ring = m_aRings[number];
		const float start = number > 0 ? GetRingTop(number - 1) : 0.0f;
		const float part = TMath::Gain(0.75f, (height - start) / (GetRingTop(number) - start));
		float x = ring.fX * part;
		float z = ring.fZ * part;
		if (number > 0)
		{
			x += m_aRings[number - 1].fX * (1.0f - part);
			z += m_aRings[number - 1].fZ * (1.0f - part);
		}
		slice.vPosition.x += x;
		slice.vPosition.z += z;
		slice.fAngle += (top - 6.0f - height) * 0.2f * deltaTime * m_fAlpha; // the lower ones turn faster
		if (i < NUM_DEBRIS)
		{
			Debris& debris = m_aDebris[i];
			debris.fAngle += deltaTime * 5.0f;
			debris.vPosition = TVector3(x, 0.0f, z);
			debris.vPosition.RotateY(debris.fAngle);
			debris.vPosition.Add(slice.vPosition);
			debris.qRotation.RotateAroundAxis(TVector3::VEC_POSX, deltaTime);
			debris.qRotation.RotateAroundAxis(TVector3::VEC_POSZ, deltaTime);
		}
		height += SLICE_HEIGHT;
	}
}

ATornadoParticles::View ATornadoParticles::GetView(float fade) const
{
	constexpr float LEAST = 0.05f;
	const float pitch = jpog::GetCameraManager()->GetActiveCamera()->GetPitch();
	const float steep = TMath::PI * 50.0f / 180.0f - TMath::HALF_PI;
	const float flat = TMath::PI * 70.0f / 180.0f - TMath::HALF_PI;
	View view{1.0f, 0.2f};
	if (pitch > flat)
	{
		view = {LEAST, 1.0f};
	}
	else if (!(pitch < steep))
	{
		constexpr float REST = 1.0f - LEAST;
		const float part = (pitch - flat) / (steep - flat) * REST;
		view = {part + LEAST, REST - part + 0.2f};
	}
	return {view.fSlices * fade, view.fWalls * fade};
}

float ATornadoParticles::GetRadius(float slice, float factor) const
{
	constexpr float BOTTOM_RADIUS = 1.0f;
	constexpr float TOP_RADIUS = 10.0f;
	return TMath::LERP(BOTTOM_RADIUS * factor, TOP_RADIUS * factor, slice / static_cast<float>(m_uiNumParticles));
}

// It is wider while it fades.
float ATornadoParticles::GetFadeRadius() const
{
	return (1.0f - m_fAlpha) * 20.0f;
}

void ATornadoParticles::DrawSlices(float alpha)
{
	const float end = 1.0f / (m_vPosition.y + TOP);
	DrawPictures(m_uiNumParticles,
	             [&](int index, Vertex* corners)
	             {
		             Slice& slice = m_aSlices[index];
		             float height = slice.vPosition.y * end;
		             TMath::Clip(height, 0.0f, 1.0f);
		             TVector4 colour = GetSliceColour(height);
		             colour.w *= alpha;
		             float radius = GetRadius(static_cast<float>(index), 1.0f);
		             if (index == 0) // it is wider at the ground
			             radius += 2.0f;
		             else if (index == 1)
			             radius += 0.7f;
		             if (m_fAlpha < 1.0f)
		             {
			             colour.w *= m_fAlpha;
			             radius += GetFadeRadius();
		             }
		             slice.uiColour = GetColour(colour.x, colour.y, colour.z, colour.w);
		             SetTexture(corners, FRAMES_1, 0);
		             SetColour(corners, slice.uiColour);
		             for (int i = 0; i < 4; ++i)
		             {
			             corners[i].vPosition = TVector3(i % 2 == 0 ? radius : -radius, 0.0f, i < 2 ? -radius : radius);
			             corners[i].vPosition.RotateY(slice.fAngle);
			             corners[i].vPosition.Add(slice.vPosition);
		             }
	             });
}

// Each goes from a slice to one above it, along three sides of a square.
void ATornadoParticles::DrawWalls(float alpha)
{
	constexpr float PART = 0.6f; // of the height and of the radius of the slices
	constexpr float COLUMN_U[COLUMNS] = {0.0f, 0.333333343f, 0.666666687f, 1.0f};
	constexpr float WALL_HEIGHT = -5.0f;
	constexpr float STEP = TOP * PART / static_cast<float>(NUM_WALLS);
	TMath::Clip(alpha, 0.0f, 1.0f);
	const unsigned int alphaBits = static_cast<unsigned int>(TMath::TruncToInt(alpha * 0.85f * 128.0f * m_fAlpha)) * 2
	                               << 24;
	const float columnAngles[COLUMNS] = {0.0f, TMath::HALF_PI, TMath::PI, TMath::PI + TMath::HALF_PI};
	DrawShapes(NUM_WALLS, WALL_CORNERS,
	           [&](int index, Vertex* corners)
	           {
		           const auto number = static_cast<float>(index);
		           const int lower = TMath::TruncToInt(number * (STEP / SLICE_HEIGHT));
		           const int upper = TMath::TruncToInt(WALL_HEIGHT / SLICE_HEIGHT + static_cast<float>(lower));
		           const unsigned int colour = (m_aSlices[lower].uiColour & 0xFFFFFF) | alphaBits;
		           for (int i = 0; i < WALL_CORNERS; ++i)
		           {
			           const int column = i / 2;
			           const bool isUpper = i % 2 == 0;
			           const Slice& slice = m_aSlices[isUpper ? upper : lower];
			           float radius = GetRadius(static_cast<float>(isUpper ? upper : lower), PART);
			           if (m_fAlpha < 1.0f)
				           radius += GetFadeRadius();
			           TVector3& position = corners[i].vPosition;
			           // Quirk `tornado-wall-height`: the original doesn't add the height of the ground.
			           position = TVector3(Sin(columnAngles[column]) * radius, isUpper ? WALL_HEIGHT : 0.0f,
			                               Cos(columnAngles[column]) * radius);
			           position.y += number * STEP;
			           position.RotateY(m_aSlices[index].fAngle);
			           position.x += slice.vPosition.x;
			           position.z += slice.vPosition.z;
			           corners[i].uiColour = colour;
			           corners[i].fU = COLUMN_U[column];
			           corners[i].fV = isUpper ? 0.0f : 1.0f;
		           }
	           });
}

void ATornadoParticles::Render()
{
	constexpr int PLANE_FAR = 5;
	if (m_uiNumParticles == 0)
		return;
	Toshi::TRenderContext& context = *Toshi::TRenderInterface::GetInterface()->GetCurrentRenderContext();
	const float farDistance = context.GetViewPlanes()[PLANE_FAR].GetD();
	TVector3 camera;
	context.GetViewWorldMatrix().GetTranslate(camera);
	const float distance = TVector3::DistanceSq(camera, m_vPosition);
	const float fadeStart = Square(farDistance * 0.75f);
	const float fadeEnd = Square(farDistance * 0.9f);
	float fade = 1.0f;
	if (distance > fadeStart)
	{
		if (distance >= fadeEnd)
			return;
		fade = (fadeEnd - distance) / (fadeEnd - fadeStart);
	}
	const View view = GetView(fade);
	DrawSlices(view.fSlices);
	DrawWalls(view.fWalls);
	for (int i = 0; i < NUM_DEBRIS; ++i)
	{
		const MESH mesh = i % 2 == 0 ? AParticleSystem::MESH_OBJECT_14 : AParticleSystem::MESH_OBJECT_15;
		AAnimatableObject* model = AParticleSystem::GetInstance()->GetAnimatableMesh(mesh);
		if (model == nullptr)
			continue;
		model->SetTranslateDirect(m_aDebris[i].vPosition);
		model->SetQuatDirect(m_aDebris[i].qRotation);
	}
}

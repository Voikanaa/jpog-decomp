#include "game/ALensFlareParticles.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <cmath>
#include <cstring>

using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TVector3;

namespace
{

constexpr float NEAR_DISTANCE = 140.0f; // the lights get smaller from here
constexpr float FAR_DISTANCE = 160.0f;  // to nothing
constexpr float FLASHING_SIZE = 0.35f;
constexpr float FLASH_SPEED = 4.0f;
constexpr char BONE_PREFIX[] = "l_";

} // namespace

bool ALensFlareParticles::s_bHasFlashed = false;
float ALensFlareParticles::s_fFlashTime = 0.0f;

ALensFlareParticles::ALensFlareParticles()
    : m_eFade(FADE_DONE), m_fFade(1.0f), m_fFadeSpeed(0.0f), m_eLighting(FADE_DONE), m_fLit(1.0f),
      m_fLightingSpeed(0.0f), m_fFadeFactor(1.0f / (FAR_DISTANCE * FAR_DISTANCE)), m_fSmallest(0.0f), m_fLargest(6.0f)
{
}

void ALensFlareParticles::Initialize()
{
	m_fFade = 0.0f;
	m_fLit = 0.0f;
	m_eFade = FADE_DONE;
	m_eLighting = FADE_DONE;
	m_fFadeFactor = 1.0f / (FAR_DISTANCE * FAR_DISTANCE);
	SetSize(0.0f, 6.0f);
	SetNumParticles(0);
}

void ALensFlareParticles::Deinitialize()
{
	SetNumParticles(0);
}

unsigned int ALensFlareParticles::GetMinNumParticles()
{
	return m_uiNumParticles;
}

void ALensFlareParticles::SetNumParticles(unsigned int count)
{
	m_aLights.resize(count);
	AParticles::SetNumParticles(count);
}

float ALensFlareParticles::GetFadeFactor()
{
	return m_fFadeFactor;
}

void ALensFlareParticles::SetSize(float start, float end)
{
	m_fSmallest = start;
	m_fLargest = end;
}

bool ALensFlareParticles::IsVisible()
{
	return true;
}

unsigned int ALensFlareParticles::GetLightColour(Colour colour)
{
	constexpr AConstantTypes::eVector3Constants COLOURS[NUM_COLOURS] = {
	    AConstantTypes::BuildingLensFlareWhite,          AConstantTypes::BuildingLensFlareRed,
	    AConstantTypes::BuildingLensFlareOrange,         AConstantTypes::BuildingLensFlareYellow,
	    AConstantTypes::BuildingLensFlareFlashingYellow, AConstantTypes::BuildingLensFlareFlashingBlue};
	TVector3 value = AConstants::GetVector3Constant(COLOURS[colour]);
	if (IsFlashing(colour))
	{
		// The two colours take turns.
		const float angle = s_fFlashTime * FLASH_SPEED + (colour == COLOUR_FLASHING_BLUE ? TMath::PI : 0.0f);
		value = value * static_cast<float>((std::sin(static_cast<double>(angle)) + 1.0) * 0.5);
	}
	return GetColour(value.x, value.y, value.z, 1.0f);
}

void ALensFlareParticles::Flash(float deltaTime)
{
	if (s_bHasFlashed)
		return;
	s_bHasFlashed = true;
	s_fFlashTime += deltaTime;
}

bool ALensFlareParticles::UpdateFade(Fade& fade, float& value, float speed, float deltaTime)
{
	if (fade == FADE_IN)
	{
		value += speed * deltaTime;
		if (value > 1.0f)
		{
			value = 1.0f;
			fade = FADE_DONE;
		}
	}
	else if (fade == FADE_OUT)
	{
		value -= speed * deltaTime;
		if (value < 0.0f)
		{
			value = 0.0f;
			fade = FADE_DONE;
			return false;
		}
	}
	return true;
}

bool ALensFlareParticles::Update(float deltaTime)
{
	Flash(deltaTime);
	if (!UpdateFade(m_eFade, m_fFade, m_fFadeSpeed, deltaTime))
		return false;
	UpdateFade(m_eLighting, m_fLit, m_fLightingSpeed, deltaTime);
	return true;
}

float ALensFlareParticles::GetSize(float smallest, float largest, float share)
{
	float size = (largest - smallest) * share + smallest;
	TMath::Clip(size, smallest, largest);
	return size;
}

void ALensFlareParticles::Render()
{
	if (m_uiNumVisible == 0)
		return;
	s_bHasFlashed = false;
	const TVector3& camera = jpog::GetCameraManager()->GetActiveCamera()->GetPosition();
	const float distanceSq = TVector3::DistanceSq(camera, m_vPosition);
	float share = m_fFade;
	if (distanceSq > FAR_DISTANCE * FAR_DISTANCE)
		share = 0.0f;
	else if (distanceSq >= NEAR_DISTANCE * NEAR_DISTANCE)
		share *= 1.0f - (std::sqrt(distanceSq) - NEAR_DISTANCE) * (1.0f / (FAR_DISTANCE - NEAR_DISTANCE));
	const float steadySize = GetSize(m_fSmallest, m_fLargest, share * m_fLit);
	const float flashingSize = GetSize(m_fSmallest, m_fLargest, share) * FLASHING_SIZE;
	DrawPictures(m_uiNumVisible,
	             [&](int index, Vertex* corners)
	             {
		             const Light& light = m_aLights[index];
		             SetTexture(corners, FRAMES_1, 0);
		             SetColour(corners, GetLightColour(light.eColour));
		             SetCorners(corners, light.vPosition, IsFlashing(light.eColour) ? flashingSize : steadySize);
	             });
}

std::vector<ALensFlareParticles::Light> ALensFlareParticles::FindLights(Toshi::TSkeleton& skeleton,
                                                                        const TMatrix44& transform)
{
	static const char* const NAMES[NUM_COLOURS] = {"white", "red", "orange", "yellow", "fyellow", "fblue"};
	const int prefixLength = static_cast<int>(std::strlen(BONE_PREFIX));
	std::vector<Light> lights;
	for (int bone = 0; bone < skeleton.GetBoneCount(); ++bone)
	{
		const char* name = skeleton.GetBone(bone)->GetResourceName().GetName();
		if (Toshi::TSystem::StringCompareNoCase(name, BONE_PREFIX, prefixLength) != 0)
			continue;
		for (int colour = 0; colour < NUM_COLOURS; ++colour)
		{
			if (Toshi::TSystem::StringCompareNoCase(name + prefixLength, NAMES[colour],
			                                        static_cast<int>(std::strlen(NAMES[colour]))) != 0)
				continue;
			TMatrix44 matrix;
			matrix.Multiply(transform, jpog::GetBaseTransform(*skeleton.GetBone(bone)));
			Light light;
			light.vPosition = TVector3(matrix(3, 0), matrix(3, 1), matrix(3, 2));
			light.eColour = static_cast<Colour>(colour);
			light.iBone = bone;
			lights.push_back(light);
			break;
		}
	}
	return lights;
}

void ALensFlareParticles::AddLight(const Light& light)
{
	SetNumParticles(m_uiNumParticles + 1U);
	m_aLights.back() = light;
}

void ALensFlareParticles::AddLight(const TVector3& position, Colour colour)
{
	Light light;
	light.vPosition = position;
	light.eColour = colour;
	AddLight(light);
}

void ALensFlareParticles::SetBrightness(float all, float steady)
{
	m_fFade = all;
	m_eFade = FADE_DONE;
	m_fLit = steady;
	m_eLighting = FADE_DONE;
}

void ALensFlareParticles::Attach(Toshi::TGFXFileInstanceObject* model)
{
	TMatrix44 transform;
	model->GetTransformObject()->GetLocalMatrix(transform);
	for (const Light& light : FindLights(*model->GetModelInstance()->GetSkeletonInstance()->GetSkeleton(), transform))
		AddLight(light);
}

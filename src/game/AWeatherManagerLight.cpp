// AWeatherManager: the light, and how everything fades from the old weather to the current one.
#include "game/ASky.h"
#include "game/AWeatherManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "game/WeatherLight.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/TAtmosphere.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSun.h"

#include <algorithm>

using namespace Toshi;

const float AWeatherManager::sm_fWaterNormalHeight = 0.0f;
const float AWeatherManager::sm_fWaterDroughtHeight = 0.6f;
const float AWeatherManager::sm_fGrassNormalModulate = 1.0f;
const float AWeatherManager::sm_fGrassDroughtModulate = 0.5f;

namespace
{

constexpr float WIND_SPEED = 22.0f;  // of the places with a strong wind
constexpr float NOISE_SIZE = 256.0f; // where the noise repeats
constexpr float WATER_WIND_INTERVAL = 0.2f;
constexpr float WATER_WIND_SCALE = -0.0005f;
constexpr float WATER_WIND_TURN = 0.13f; // at most

TSkinShader& GetSkinShader()
{
	return *static_cast<TSkinShader*>(
	    jpog::GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSKIN));
}

// A matrix for a TLightingNode with only one light.
TMatrix44 GetLightMatrix(const TVector3& light)
{
	return TMatrix44(light.x, light.y, light.z, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	                 0.0f);
}

void SetLights(jpog::SceneLights group, const TVector3& ambient, const TVector3& sun)
{
	TLightingNode* lights = jpog::GetSceneLights(group);
	if (lights == nullptr)
		return;
	lights->SetAmbientColour(TVector4(ambient.x, ambient.y, ambient.z, 0.0f));
	lights->SetLightColourMatrix(GetLightMatrix(sun));
}

void SetLightsWithDirection(jpog::SceneLights group, const TVector3& ambient, const TVector3& sun)
{
	SetLights(group, ambient, sun);
	if (TLightingNode* lights = jpog::GetSceneLights(group))
		lights->SetLightDirectionMatrix(GetLightMatrix(jpog::GetSunDirection()));
}

TVector3 GetScaled(const TVector3& colour, float scale)
{
	TVector3 scaled = colour * scale;
	scaled.Clip(0.0f, 1.0f);
	return scaled;
}

void SetFog(const TVector4& colour, float nearShare, float farShare)
{
	TRenderContext& context = jpog::GetParkRenderContext();
	context.SetFogColour(colour);
	context.SetFogDistance(nearShare * jpog::GetFarClip(), farShare * jpog::GetFarClip());
}

float Mix(float from, float to, float share)
{
	return from + (to - from) * share;
}

// The other way round the original rounds differently.
float Blend(float from, float to, float share)
{
	return from * (1.0f - share) + share * to;
}

TVector3 Mix(const TVector3& from, const TVector3& to, float share)
{
	TVector3 mixed;
	mixed.Lerp(from, to, share);
	return mixed;
}

jpog::LightScattering Mix(const jpog::LightScattering& from, const jpog::LightScattering& to, float share)
{
	jpog::LightScattering mixed;
	mixed.betaMie = Mix(from.betaMie, to.betaMie, share);
	mixed.betaRay = Mix(from.betaRay, to.betaRay, share);
	mixed.inscattering = Mix(from.inscattering, to.inscattering, share);
	mixed.hg = Mix(from.hg, to.hg, share);
	mixed.reflectance = Mix(from.reflectance, to.reflectance, share);
	mixed.sunTheta = Mix(from.sunTheta, to.sunTheta, share);
	mixed.sunIntensity = Mix(from.sunIntensity, to.sunIntensity, share);
	return mixed;
}

void SetAtmosphere(const jpog::LightScattering& scattering, const TVector3& rayColour, const TVector3& mieColour,
                   float extinction, float nearShare, float farShare, float offset)
{
	TAtmosphere& atmosphere = jpog::GetParkRenderContext().GetAtmosphere();
	atmosphere.SetAll(scattering.betaRay, scattering.betaMie, rayColour, mieColour, scattering.inscattering, extinction,
	                  scattering.hg);
	atmosphere.SetNear(std::min(nearShare + offset, 1.0f));
	atmosphere.SetFar(std::min(farShare + offset, 1.0f));
}

} // namespace

void jpog::SetScattering(const LightScattering& scattering)
{
	SetTerrainScattering(scattering);
	TSkinShader& skin = GetSkinShader();
	skin.SetSunTheta(scattering.sunTheta);
	skin.SetSunIntensity(scattering.sunIntensity);
	skin.SetBetaRayMult(scattering.betaRay);
	skin.SetBetaMieMult(scattering.betaMie);
	skin.SetInscatteringMult(scattering.inscattering);
	skin.SetHG(scattering.hg);
	skin.SetReflectance(scattering.reflectance);
}

bool jpog::AreModelsLitByScattering()
{
	return GetSkinShader().IsLightScattering();
}

void jpog::SetModelLights(const TVector3& ambient, const TVector3& sun)
{
	for (SceneLights group : {LIGHTS_MODELS, LIGHTS_DINOSAURS, LIGHTS_TREES, LIGHTS_BRIGHT})
		SetLights(group, ambient, sun);
}

void AWeatherManager::GetLightAmbient(WEATHERTYPE weather, TVector3& colour)
{
	colour = m_aValues[weather].empty() ? m_oDefaultValues.ambient : m_aValues[weather].front().ambient;
}

void AWeatherManager::GetLightAmbientStructures(WEATHERTYPE weather, TVector3& colour)
{
	GetLightAmbient(weather, colour);
	colour.Multiply(m_afLightScales[0]);
}

void AWeatherManager::GetLightAmbientDinosaurs(WEATHERTYPE weather, TVector3& colour)
{
	GetLightAmbient(weather, colour);
	colour.Multiply(m_afLightScales[1]);
}

void AWeatherManager::GetLightDirection(WEATHERTYPE, TVector3& direction)
{
	direction = jpog::GetSunDirection();
}

void AWeatherManager::SetLightInterp(float share)
{
	const auto blend = [share](const TVector3& from, const TVector3& to)
	{
		TVector3 colour = from * (1.0f - share);
		colour.Add(to * share);
		return colour;
	};
	SetLightColour(blend(m_vStartAmbient, m_vEndAmbient), blend(m_vStartLight, m_vEndLight));
}

void AWeatherManager::SetLightColour(const TVector3& ambient, const TVector3& sun)
{
	if (jpog::AreModelsLitByScattering())
		return;
	jpog::SetTerrainLight(ambient, sun);
	SetLightsWithDirection(jpog::LIGHTS_GROUND, GetScaled(ambient, 1.0f), sun);
	constexpr jpog::SceneLights GROUPS[NUM_LIGHT_SCALES] = {jpog::LIGHTS_MODELS, jpog::LIGHTS_DINOSAURS,
	                                                        jpog::LIGHTS_TREES};
	for (int i = 0; i < NUM_LIGHT_SCALES; ++i)
		SetLightsWithDirection(GROUPS[i], GetScaled(ambient, m_afLightScales[i]), GetScaled(sun, m_afLightScales[i]));
	SetLightsWithDirection(jpog::LIGHTS_BRIGHT, ambient, sun * m_afLightScales[1]);

	// The first two materials are of pictures on the ground, which have no light of their own.
	TVector3 colour(1.0f, 1.0f, 1.0f);
	auto* shader =
	    static_cast<TSysShader*>(jpog::GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS));
	if (!shader->IsLightScattering())
	{
		colour = sun * TVector3::VEC_NEGY.DotProduct(jpog::GetSunDirection());
		colour.Add(ambient);
	}
	for (unsigned int i = 0; i < 2; ++i)
	{
		auto* material = static_cast<TSysMaterial*>(jpog::GetGameMaterial(i));
		if (material == nullptr)
			continue;
		material->m_afColour[0] = colour.x;
		material->m_afColour[1] = colour.y;
		material->m_afColour[2] = colour.z;
		material->m_afColour[3] = 1.0f;
	}
}

void AWeatherManager::SetBackGroundColour(const TVector3& colour)
{
	const auto getByte = [](float value) { return static_cast<unsigned char>(static_cast<int>(value * 255.0f)); };
	jpog::SetRenderBackground(getByte(colour.x), getByte(colour.y), getByte(colour.z));
}

void AWeatherManager::UpdateFadeLighting()
{
	if (m_iCurFadeIn < 0)
		return;
	const jpog::WeatherValues& to = *m_pCurValues;
	TSun& sun = jpog::GetParkRenderContext().GetSun();
	if (m_fEndOfFade < m_fDuration)
	{
		m_iCurFadeIn = -1;
		m_iCurFadeOut = -1;
		SetLightColour(m_vEndAmbient, m_vEndLight);
		SetFog(to.fogColour, to.fogNear, to.fogFar);
		SetAtmosphere(to.scattering, to.rayColour, to.mieColour, to.extinction, to.scatteringNear, to.scatteringFar,
		              sm_fScatteringNearFarOffset);
		sun.Set(to.scattering.sunTheta, to.scattering.sunIntensity, to.sunColour, to.sunColourShare);
		GetSkinShader().SetShadow(to.shadow);
		return;
	}

	const jpog::WeatherValues& from = *m_pOldValues;
	const float share = m_fDuration / m_fEndOfFade;
	SetLightInterp(share);
	const jpog::LightScattering scattering = Mix(from.scattering, to.scattering, share);
	SetAtmosphere(scattering, Mix(from.rayColour, to.rayColour, share), Mix(from.mieColour, to.mieColour, share),
	              to.extinction, Mix(from.scatteringNear, to.scatteringNear, share),
	              Mix(from.scatteringFar, to.scatteringFar, share), sm_fScatteringNearFarOffset);
	const TVector3 sunColour = m_bFadeSunColour ? Mix(from.sunColour, to.sunColour, share) : sun.GetBiasColour();
	sun.Set(scattering.sunTheta, scattering.sunIntensity, sunColour,
	        Mix(from.sunColourShare, to.sunColourShare, share));
	GetSkinShader().SetShadow(Mix(from.shadow, to.shadow, share));
	jpog::SetScattering(scattering);
	TVector4 fogColour;
	fogColour.Lerp(from.fogColour, to.fogColour, share);
	fogColour.w = 1.0f;
	SetFog(fogColour, TMath::LERP(from.fogNear, to.fogNear, share), TMath::LERP(from.fogFar, to.fogFar, share));
}

void AWeatherManager::UpdateFadeWind(float deltaTime)
{
	if (m_fEndOfFade < m_fDuration)
	{
		m_fCurWindStrength = m_fNewWindStrength;
		m_vCurWindDir = m_vNewWindDir;
	}
	else if (m_eOldWeather != m_eCurWeather)
	{
		const float share = m_fDuration / m_fEndOfFade;
		m_fCurWindAngle = share * m_fNewWindAngle + (1.0f - share) * m_fOldWindAngle;
		m_vCurWindDir = TVector3::VEC_POSZ;
		m_vCurWindDir.RotateY(m_fCurWindAngle);
		m_oWindObjectFacing = TQuaternion::IDENTITY;
		m_oWindObjectFacing.RotateAroundAxis(TVector3::VEC_POSX, TMath::HALF_PI);
		m_oWindObjectFacing.RotateAroundAxis(TVector3::VEC_POSZ, -m_fCurWindAngle + TMath::HALF_PI);
		m_fCurWindStrength = Blend(m_fOldWindStrength, m_fNewWindStrength, share);
	}
	const float strength = GetWindStrengthAsMag();
	jpog::SetGrassWind(m_vCurWindDir);

	const float calm = 1.0f - strength;
	const float distance = (1.0f - calm * calm) * (WIND_SPEED * deltaTime);
	m_vWindPosition.x += m_vCurWindDir.x * distance;
	if (m_vWindPosition.x < 0.0f)
		m_vWindPosition.x += NOISE_SIZE;
	m_vWindPosition.z += m_vCurWindDir.z * distance;
	if (m_vWindPosition.z < 0.0f)
		m_vWindPosition.z += NOISE_SIZE;

	// Only a strong wind moves the water.
	if (strength <= 0.5f)
	{
		jpog::SetWaterWind(0.0f, 0.0f);
		return;
	}
	m_fWaterWindTime += deltaTime;
	if (m_fWaterWindTime < WATER_WIND_INTERVAL)
		return;
	m_fWaterWindTime = 0.0f;
	TVector2 wind(m_vCurWindDir.x * strength * WATER_WIND_SCALE, m_vCurWindDir.z * strength * WATER_WIND_SCALE);
	wind.Rotate(jpog::GetGameRandom().GetFloat2() * WATER_WIND_TURN);
	jpog::SetWaterWind(wind.x, wind.y);
}

void AWeatherManager::UpdateFadeWater()
{
	if (m_fEndWaterHeight == m_fStartWaterHeight)
		return;
	if (m_fEndOfFade < m_fDuration)
	{
		jpog::SetTerrainWaterHeight(m_fEndWaterHeight);
		m_fStartWaterHeight = m_fEndWaterHeight;
	}
	else if (m_eOldWeather != m_eCurWeather)
	{
		jpog::SetTerrainWaterHeight(Blend(m_fStartWaterHeight, m_fEndWaterHeight, m_fDuration / m_fEndOfFade));
	}
}

void AWeatherManager::UpdateFadeGrass()
{
	if (m_fEndGrassModulate == m_fStartGrassModulate)
		return;
	if (m_fEndOfFade < m_fDuration)
	{
		jpog::SetGrassColourScale(m_fEndGrassModulate);
		m_fStartGrassModulate = m_fEndGrassModulate;
	}
	else if (m_eOldWeather != m_eCurWeather)
	{
		jpog::SetGrassColourScale(Blend(m_fStartGrassModulate, m_fEndGrassModulate, m_fDuration / m_fEndOfFade));
	}
}

void AWeatherManager::UpdateFadeWaterManager()
{
	if (m_fEndOfFade < m_fDuration)
	{
		m_fStartWaterSpecular = m_fEndWaterSpecular;
		SetBackGroundColour(m_pCurValues->deepOceanColour);
		jpog::SetWaterRoughness(m_pCurValues->waterRoughness);
	}
	else if (m_eOldWeather != m_eCurWeather)
	{
		const float share = m_fDuration / m_fEndOfFade;
		SetBackGroundColour(Mix(m_pOldValues->deepOceanColour, m_pCurValues->deepOceanColour, share));
		jpog::SetWaterRoughness(Blend(m_fStartWaterRoughness, m_fEndWaterRoughness, share));
	}
}

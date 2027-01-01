// WeatherLink.h for jpog.exe, with the shaders and the renderer of the game.
#include "game/WeatherLink.h"

#include "game/AApplication.h"
#include "game/AParkManager.h"
#include "game/ARenderer.h"
#include "game/ARootTask.h"
#include "game/StateLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"
#include "toshi/terrainshader/TTerrainShaderHAL.h"

using namespace Toshi;

namespace
{

TTerrainShader& GetTerrainShader()
{
	return *AParkManager::GetTerrain()->GetTerrainShader();
}

template <class TAnyShader> void SetShaderScattering(TAnyShader& shader, const jpog::LightScattering& scattering)
{
	shader.SetSunTheta(scattering.sunTheta);
	shader.SetSunIntensity(scattering.sunIntensity);
	shader.SetBetaRayMult(scattering.betaRay);
	shader.SetBetaMieMult(scattering.betaMie);
	shader.SetInscatteringMult(scattering.inscattering);
	shader.SetHG(scattering.hg);
	shader.SetReflectance(scattering.reflectance);
}

} // namespace

void jpog::SetTerrainScattering(const LightScattering& scattering)
{
	SetShaderScattering(GetTerrainShader(), scattering);
	if (TGrassShader* grass = AParkManager::GetTerrain()->GetGrassShader())
		SetShaderScattering(*grass, scattering);
}

void jpog::GetTerrainLight(TVector3& ambient, TVector3& sun)
{
	ambient = AParkManager::GetTerrain()->GetAmbientColour();
	sun = AParkManager::GetTerrain()->GetSunColour();
}

void jpog::SetTerrainLight(const TVector3& ambient, const TVector3& sun)
{
	AParkManager::GetTerrain()->SetLightColours(ambient, sun);
}

const TVector3& jpog::GetSunDirection()
{
	return ASimJPTerrain::s_vSunlight;
}

void jpog::SetDropletFrequency(float frequency)
{
	GetTerrainShader().SetDropletFreq(frequency);
}

void jpog::SetDropletSize(float min, float max)
{
	GetTerrainShader().SetDropletMinMaxSize(min, max);
}

void jpog::SetWaterWind(float x, float z)
{
	GetTerrainShader().SetWindX(x);
	GetTerrainShader().SetWindY(z);
}

void jpog::SetWaterRoughness(float roughness)
{
	GetTerrainShader().SetWaterRoughness(roughness);
}

// Quirk `water-height`: the height is ignored, so a drought doesn't lower the water.
void jpog::SetTerrainWaterHeight(float)
{
	AParkManager::GetTerrain()->SetWaterHeight(0.0f);
}

void jpog::SetGrassColourScale(float scale)
{
	AParkManager::GetTerrain()->SetGrassModulateScale(scale);
}

void jpog::SetGrassWind(const TVector3& direction)
{
	if (TGrassShader* grass = AParkManager::GetTerrain()->GetGrassShader())
		grass->SetWind(direction);
}

TRenderContext& jpog::GetParkRenderContext()
{
	return *g_oTheApp.GetRootTask()->GetARenderer()->GetViewport()->GetRenderContext();
}

void jpog::SetRenderBackground(unsigned char red, unsigned char green, unsigned char blue)
{
	g_oTheApp.GetRootTask()->GetARenderer()->SetBackgroundColour(red, green, blue);
}

bool jpog::HasSkyTextures()
{
	return GetTerrainShader().IsHighEndTerrain();
}

void jpog::SetSkyTexture(int index, TTextureResource* texture)
{
	// A park that ends deletes the sky after the terrain.
	if (AParkManager::GetTerrain() == nullptr || AParkManager::GetTerrain()->GetTerrainShader() == nullptr)
		return;
	static_cast<TTerrainShaderHAL&>(GetTerrainShader())
	    .SetSkyTex(index, texture == nullptr ? nullptr : static_cast<TTextureResourceHAL*>(texture)->GetD3DTexture());
}

void jpog::BlendSkyTextures(int first, int second, float share)
{
	static_cast<TTerrainShaderHAL&>(GetTerrainShader()).SetSkyBlend(first, second, share);
}

void jpog::SetSkyColours(const TVector3& frontBottom, const TVector3& frontTop, const TVector3& backTop,
                         const TVector3& backBottom)
{
	static_cast<TTerrainShaderHAL&>(GetTerrainShader()).SetLowEndSkyCols(frontBottom, frontTop, backTop, backBottom);
}

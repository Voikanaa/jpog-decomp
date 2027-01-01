#pragma once

#include "game/WeatherLink.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/TRenderContext.h"

namespace jpog::test
{

// What AWeatherManager did to the terrain, the sky and the rest of WeatherLink.h.
struct TestLook
{
	LightScattering scattering;
	Toshi::TVector3 ambient{0.1f, 0.2f, 0.3f};
	Toshi::TVector3 sun{0.4f, 0.5f, 0.6f};
	float dropletFrequency = 0.0f;
	Toshi::TVector2 dropletSize;
	Toshi::TVector2 waterWind;
	float waterRoughness = 0.0f;
	float waterHeight = 0.0f;
	float grassScale = 0.0f;
	Toshi::TVector3 grassWind;
	int background[3] = {};
	bool hasSkyTextures = true;
	Toshi::TTextureResource* skyTextures[5] = {};
	int firstSky = -1;
	int secondSky = -1;
	float skyShare = 0.0f;
	Toshi::TVector3 skyColours[4]; // in the order of SetSkyColours
};
inline TestLook g_oLook;
inline Toshi::TRenderContext* g_pParkContext = nullptr;

} // namespace jpog::test

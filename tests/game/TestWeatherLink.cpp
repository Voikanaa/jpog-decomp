#include "game/TestWeatherLink.h"

using jpog::test::g_oLook;
using Toshi::TVector2;
using Toshi::TVector3;

void jpog::SetTerrainScattering(const LightScattering& scattering)
{
	g_oLook.scattering = scattering;
}

void jpog::GetTerrainLight(TVector3& ambient, TVector3& sun)
{
	ambient = g_oLook.ambient;
	sun = g_oLook.sun;
}

void jpog::SetTerrainLight(const TVector3& ambient, const TVector3& sun)
{
	g_oLook.ambient = ambient;
	g_oLook.sun = sun;
}

const TVector3& jpog::GetSunDirection()
{
	static const TVector3 direction(0.0f, -0.70710677f, 0.70710677f);
	return direction;
}

void jpog::SetDropletFrequency(float frequency)
{
	g_oLook.dropletFrequency = frequency;
}

void jpog::SetDropletSize(float min, float max)
{
	g_oLook.dropletSize = TVector2(min, max);
}

void jpog::SetWaterWind(float x, float z)
{
	g_oLook.waterWind = TVector2(x, z);
}

void jpog::SetWaterRoughness(float roughness)
{
	g_oLook.waterRoughness = roughness;
}

void jpog::SetTerrainWaterHeight(float height)
{
	g_oLook.waterHeight = height;
}

void jpog::SetGrassColourScale(float scale)
{
	g_oLook.grassScale = scale;
}

void jpog::SetGrassWind(const TVector3& direction)
{
	g_oLook.grassWind = direction;
}

Toshi::TRenderContext& jpog::GetParkRenderContext()
{
	return *test::g_pParkContext;
}

void jpog::SetRenderBackground(unsigned char red, unsigned char green, unsigned char blue)
{
	g_oLook.background[0] = red;
	g_oLook.background[1] = green;
	g_oLook.background[2] = blue;
}

bool jpog::HasSkyTextures()
{
	return g_oLook.hasSkyTextures;
}

void jpog::SetSkyTexture(int index, Toshi::TTextureResource* texture)
{
	g_oLook.skyTextures[index] = texture;
}

void jpog::BlendSkyTextures(int first, int second, float share)
{
	g_oLook.firstSky = first;
	g_oLook.secondSky = second;
	g_oLook.skyShare = share;
}

void jpog::SetSkyColours(const TVector3& frontBottom, const TVector3& frontTop, const TVector3& backTop,
                         const TVector3& backBottom)
{
	const TVector3 colours[4] = {frontBottom, frontTop, backTop, backBottom};
	for (int i = 0; i < 4; ++i)
		g_oLook.skyColours[i] = colours[i];
}

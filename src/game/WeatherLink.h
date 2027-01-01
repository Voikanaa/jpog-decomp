#pragma once

namespace Toshi
{
class TRenderContext;
class TTextureResource;
class TVector3;
} // namespace Toshi

// What AWeatherManager changes in the unfinished parts of the game: the terrain's shaders
// and the renderer.
// jpog.exe defines these functions in WeatherLink.cpp, the tests in TestWeatherLink.cpp.
namespace jpog
{

// How the air scatters the light, for TAtmosphere, TSun and the shaders that have them built in.
struct LightScattering
{
	float betaMie = 0.06f;
	float betaRay = 2.0f;
	float inscattering = 4.875f;
	float hg = -0.4f;
	float reflectance = 6.0f;
	float sunTheta = -0.408200003f; // from the zenith in radians
	float sunIntensity = 1.6f;
};

void SetTerrainScattering(const LightScattering& scattering); // and that of its grass

// The light on the terrain, and the direction that the sun shines in (ASimJPTerrain::s_vSunlight).
void GetTerrainLight(Toshi::TVector3& ambient, Toshi::TVector3& sun);
void SetTerrainLight(const Toshi::TVector3& ambient, const Toshi::TVector3& sun);
const Toshi::TVector3& GetSunDirection();

// TTerrainShader: how many raindrops hit the water, how large they are, how it moves with the wind, and how rough it
// is, which the shader ignores.
void SetDropletFrequency(float frequency);
void SetDropletSize(float min, float max);
void SetWaterWind(float x, float z);
void SetWaterRoughness(float roughness);

void SetTerrainWaterHeight(float height); // AGameController::SetWaterHeight: how much lower it is
void SetGrassColourScale(float scale);    // TTerrainInterface::SetGrassModulateScale
// Of the grass's shader. The original also gives it how strong the wind is everywhere, which it ignores.
void SetGrassWind(const Toshi::TVector3& direction);

// The ARenderer's: what the park is drawn with, and the colour behind it.
Toshi::TRenderContext& GetParkRenderContext();
void SetRenderBackground(unsigned char red, unsigned char green, unsigned char blue);

// The sky of the terrain's shader, which good hardware draws with two pictures, and the rest with four colours.
bool HasSkyTextures();
void SetSkyTexture(int index, Toshi::TTextureResource* texture); // one for each kind of weather, or null
void BlendSkyTextures(int first, int second, float share);       // of the second
void SetSkyColours(const Toshi::TVector3& frontBottom, const Toshi::TVector3& frontTop, const Toshi::TVector3& backTop,
                   const Toshi::TVector3& backBottom);

} // namespace jpog

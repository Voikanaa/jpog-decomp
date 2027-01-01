#pragma once

#include "game/WeatherLink.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"

class PProperties;

namespace jpog
{

// A "setting" of `Data/Weather.ini`: one of the looks of a kind of weather (AWeatherManager).
struct WeatherValues
{
	LightScattering scattering; // "pc_scatlight", down to sunColourShare
	float extinction = 0.7f;
	float scatteringNear = 0.2f;
	float scatteringFar = 1.0f;
	Toshi::TVector3 mieColour = Toshi::TVector3::VEC_ZERO;
	Toshi::TVector3 rayColour = Toshi::TVector3::VEC_ZERO;
	Toshi::TVector3 sunColour = Toshi::TVector3::VEC_ZERO;
	float sunColourShare = 0.0f; // 0 is the computed colour, 1 this one

	Toshi::TVector3 ambient = Toshi::TVector3::VEC_ZERO;
	Toshi::TVector3 sun = Toshi::TVector3::VEC_ZERO;
	float shadow = 0.0f;

	Toshi::TVector3 skyFrontTop = Toshi::TVector3::VEC_ZERO;
	Toshi::TVector3 skyFrontBottom = Toshi::TVector3::VEC_ZERO;
	Toshi::TVector3 skyBackTop = Toshi::TVector3::VEC_ZERO;
	Toshi::TVector3 skyBackBottom = Toshi::TVector3::VEC_ZERO;

	Toshi::TVector4 fogColour = Toshi::TVector4(0.0f, 0.0f, 0.0f, 0.0f);
	float fogNear = 0.0f; // shares of how far the camera sees
	float fogFar = 0.0f;

	Toshi::TVector3 deepOceanColour = Toshi::TVector3::VEC_ZERO;
	float waterSpecular = 0.0f; // these two aren't in the file
	float waterRoughness = 0.0f;
};

// False if something that it needs is missing.
bool ReadWeatherValues(const PProperties& properties, WeatherValues& values);

} // namespace jpog

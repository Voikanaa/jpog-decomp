#include "game/WeatherValues.h"

#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCStringPool.h"

using namespace Toshi;

namespace jpog
{
namespace
{

constexpr int NUM_SCATTERING_VALUES = 20;

// The elements of the array `name`, if it has `count`.
const TArray<PPropertyValue>* FindValues(const PProperties& properties, const char* name, int count)
{
	const PPropertyValue* property = properties.GetProperty(TSystem::GetCStringPool()->Get(name));
	const PPropertyValueArray* array = property == nullptr ? nullptr : property->GetArray();
	return array != nullptr && array->GetValues().GetNumElements() == count ? &array->GetValues() : nullptr;
}

const PProperties* FindGroup(const PProperties& properties, const char* name)
{
	const PPropertyValue* property = properties.GetProperty(TSystem::GetCStringPool()->Get(name));
	return property == nullptr ? nullptr : property->GetProperties();
}

float GetFloat(const PProperties& properties, const char* name, float missing)
{
	const PPropertyValue* property = properties.GetProperty(TSystem::GetCStringPool()->Get(name));
	return property == nullptr ? missing : property->GetFloat();
}

TVector3 GetVector(const TArray<PPropertyValue>& values, int first = 0)
{
	return TVector3(values[first].GetFloat(), values[first + 1].GetFloat(), values[first + 2].GetFloat());
}

// The file has colours from 0 to 255.
bool ReadColour(const PProperties& properties, const char* name, TVector3& colour)
{
	const TArray<PPropertyValue>* values = FindValues(properties, name, 3);
	if (values == nullptr)
		return false;
	colour = GetVector(*values);
	colour.Multiply(1.0f / 255.0f);
	return true;
}

void ReadSkyColour(const PProperties& sky, const char* name, TVector3& colour)
{
	colour = TVector3(1.0f, 1.0f, 1.0f);
	ReadColour(sky, name, colour);
	colour.Clip(0.0f, 1.0f);
}

void ReadScattering(const TArray<PPropertyValue>& from, WeatherValues& values)
{
	values.scattering.betaMie = from[0].GetFloat();
	values.scattering.betaRay = from[1].GetFloat();
	values.scattering.inscattering = from[2].GetFloat();
	values.scattering.hg = from[3].GetFloat();
	values.scattering.reflectance = from[4].GetFloat();
	values.scattering.sunTheta = from[5].GetFloat() * (TMath::PI / 180.0f);
	values.scattering.sunIntensity = from[6].GetFloat();
	values.extinction = from[7].GetFloat();
	values.scatteringNear = from[8].GetFloat();
	values.scatteringFar = from[9].GetFloat();
	values.mieColour = GetVector(from, 10);
	values.rayColour = GetVector(from, 13);
	values.sunColour = GetVector(from, 16);
	values.sunColourShare = from[19].GetFloat();
}

} // namespace

bool ReadWeatherValues(const PProperties& properties, WeatherValues& values)
{
	if (!ReadColour(properties, "deepoceancolour", values.deepOceanColour))
		return false;

	TVector3 fog(1.0f, 1.0f, 1.0f);
	ReadColour(properties, "pc_fogcolour", fog);
	values.fogColour = TVector4(fog.x, fog.y, fog.z, 1.0f);
	values.fogNear = GetFloat(properties, "pc_fognear", 0.7f);
	values.fogFar = GetFloat(properties, "pc_fogfar", 1.0f);

	// The game never creates the clouds, but it needs their settings.
	const PProperties* clouds = FindGroup(properties, "clouds");
	if (clouds == nullptr || clouds->GetProperty(TSystem::GetCStringPool()->Get("numclouds")) == nullptr)
		return false;

	const TArray<PPropertyValue>* scattering = FindValues(properties, "pc_scatlight", NUM_SCATTERING_VALUES);
	if (scattering == nullptr)
		return false;
	ReadScattering(*scattering, values);

	const PProperties* lights = FindGroup(properties, "lights");
	const TArray<PPropertyValue>* ambient = lights == nullptr ? nullptr : FindValues(*lights, "pc_ambient", 3);
	const TArray<PPropertyValue>* sun = lights == nullptr ? nullptr : FindValues(*lights, "pc_sun", 3);
	if (ambient == nullptr || sun == nullptr)
		return false;
	values.ambient = GetVector(*ambient);
	values.sun = GetVector(*sun);
	values.shadow = GetFloat(*lights, "pc_shadow", 0.0f);

	const PProperties* sky = FindGroup(properties, "sky");
	if (sky == nullptr)
		return false;
	ReadSkyColour(*sky, "pc_fronttop", values.skyFrontTop);
	ReadSkyColour(*sky, "pc_frontbot", values.skyFrontBottom);
	ReadSkyColour(*sky, "pc_backtop", values.skyBackTop);
	ReadSkyColour(*sky, "pc_backbot", values.skyBackBottom);

	values.waterSpecular = 128.0f;
	values.waterRoughness = 0.1875f;
	return true;
}

} // namespace jpog

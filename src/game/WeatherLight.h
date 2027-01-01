#pragma once

namespace Toshi
{
class TVector3;
} // namespace Toshi

// The light that AWeatherManager puts on the park's models.
namespace jpog
{

struct LightScattering;

void SetScattering(const LightScattering& scattering); // of the terrain, the grass and the models

// Whether the skin shader computes the light from the scattering, instead of the scene's lights.
bool AreModelsLitByScattering();
// The ambient colour and the light of all models.
void SetModelLights(const Toshi::TVector3& ambient, const Toshi::TVector3& sun);

} // namespace jpog

#pragma once

#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"

namespace Toshi
{
class TRenderContext;
}

namespace jpog
{

// How the air changes the light of something far away, after Hoffman and Preetham. The shader DLLs compute this once
// for a whole mesh.
struct LightScattering
{
	Toshi::TVector4 oInscattering; // the light that the air adds
	Toshi::TVector4 oExtinction;   // how much light of the ground the air lets through; w isn't light
	float fStart;                  // where the air begins to change the light
	float fOneOverLength;          // from there to where it is strongest
};

// `camera` and `point` are in world coordinates.
LightScattering GetLightScattering(Toshi::TRenderContext& context, const Toshi::TVector3& point,
                                   const Toshi::TVector3& camera);

// exp(-x), roughly.
inline float QuickExp(float x)
{
	return 1.0f / (x + (x * x * 0.5f + 1.0f));
}

} // namespace jpog

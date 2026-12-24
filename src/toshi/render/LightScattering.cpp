#include "toshi/render/LightScattering.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/render/TAtmosphere.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TSun.h"

#include <algorithm>

namespace jpog
{

using namespace Toshi;

LightScattering GetLightScattering(TRenderContext& context, const TVector3& point, const TVector3& camera)
{
	const TSun& sun = context.GetSun();
	const TAtmosphere& atmosphere = context.GetAtmosphere();
	const float intensity = sun.GetIntensity();
	const TVector4& sunColour = sun.GetColor();
	static const float s_fOneOverLog2 = 1.0f / TMath::Log(2.0f);

	TVector4 toCamera(camera.x - point.x, camera.y - point.y, camera.z - point.z, 0.0f);
	const float distance = TMath::Sqrt(TVector4::DotProduct3(toCamera, toCamera));
	const float oneOverDistance = 1.0f / distance;
	toCamera.x *= oneOverDistance;
	toCamera.y *= oneOverDistance;
	toCamera.z *= oneOverDistance;
	const TVector3& direction = sun.GetDirection();
	const float cosine =
	    std::max(TVector4::DotProduct3(toCamera, TVector4(direction.x, direction.y, direction.z, 1.0f)), 0.0f);
	const float onePlusCosine2 = cosine * cosine + 1.0f;

	// How much light gets through. The fourth part isn't light, and isn't used.
	const TVector4& beta = atmosphere.GetVSC_BETA_1_PLUS_2();
	const auto getDepth = [&](float value) { return value * distance * s_fOneOverLog2; };
	const float throughRed = QuickExp(getDepth(beta.x));
	const float throughGreen = QuickExp(getDepth(beta.y));
	const float throughBlue = QuickExp(getDepth(beta.z));

	// The phase function of Henyey and Greenstein.
	const TVector4& hg = atmosphere.GetVSC_HG();
	const float root = 1.0f / TMath::Sqrt(cosine * hg.z + hg.y);
	const float phase = root * root * root * hg.x;

	const TVector4& mie = atmosphere.GetVSC_BETA_DASH_1();
	const TVector4& rayleigh = atmosphere.GetVSC_BETA_DASH_2();
	const TVector4& oneOverBeta = atmosphere.GetVSC_ONE_OVER_BETA_1_PLUS_2();
	const auto getInscattering = [&](float mie, float rayleigh, float through, float oneOverBeta, float light)
	{
		return (mie * onePlusCosine2 + rayleigh * phase) * (1.0f - through) * oneOverBeta *
		       atmosphere.GetAtmInscatteringMult() * light;
	};
	TVector4 inscattering(getInscattering(mie.x, rayleigh.x, throughRed, oneOverBeta.x, sunColour.x),
	                      getInscattering(mie.y, rayleigh.y, throughGreen, oneOverBeta.y, sunColour.y),
	                      getInscattering(mie.z, rayleigh.z, throughBlue, oneOverBeta.z, sunColour.z),
	                      getInscattering(mie.w, rayleigh.w, getDepth(beta.w), oneOverBeta.w, intensity));
	inscattering.Multiply(intensity);

	// The light of the ground.
	const float extinctionMult = atmosphere.GetAtmExtinctionMult();
	TVector4 extinction(throughRed * 0.138f, throughGreen * 0.113f, throughBlue * 0.08f, 0.0f);
	extinction.Multiply(extinctionMult);
	extinction.Multiply(sunColour);
	extinction.Multiply(intensity);
	extinction.w = extinctionMult;

	// Near and far are parts of the distance to the far plane.
	const float depth = context.GetViewPlanes()[5].d;
	const float start = atmosphere.GetNear() * depth;
	const float end = atmosphere.GetFar() * depth;
	return {inscattering, extinction, start, 1.0f / (end - start)};
}

} // namespace jpog

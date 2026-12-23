#include "toshi/render/TSun.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

namespace Toshi
{

namespace
{

constexpr int TURBIDITY = 2; // how hazy the air is

void UpdateColour(TVector4& colour, TVector4& withIntensity, const TVector4& attenuation, const TVector3& bias,
                  float biasInterp, float intensity)
{
	colour.Lerp3(attenuation, TVector4(bias.x, bias.y, bias.z, 0.0f), biasInterp);
	colour.w = attenuation.w;
	withIntensity.Set(colour.x * intensity, colour.y * intensity, colour.z * intensity, attenuation.w);
}

void UpdateDirection(TVector3& direction, float theta)
{
	direction.x = 0.0f;
	direction.y = static_cast<float>(std::cos(static_cast<double>(theta)));
	direction.z = static_cast<float>(std::sin(static_cast<double>(theta)));
	direction.RotateY(TMath::PI * (1.0f / 180.0f) * 61.965702f);
}

} // namespace

JPOG_DEFINE_CLASS(TSun, TObject)

TSun::TSun()
    : m_fTheta(-0.1f), m_fIntensity(1.0f), m_oDirection(0.0f, 0.0f, 0.0f), m_oAttenuation(0.0f, 0.0f, 0.0f, 0.0f),
      m_oColorWithIntensity(0.0f, 0.0f, 0.0f, 0.0f), m_oBiasColour(1.0f, 1.0f, 1.0f), m_fBiasInterp(0.0f),
      m_oColor(0.0f, 0.0f, 0.0f, 0.0f)
{
	SetTheta(0.0f);
}

// The original leaves the bias undefined, and with an angle of 0 everything else too.
TSun::TSun(float theta, float intensity) : TSun()
{
	m_fIntensity = intensity;
	m_fTheta = theta == 0.0f ? 1.0f : 0.0f; // any other angle, so that everything is computed
	SetTheta(theta);
}

TSun::TSun(const TSun& other) = default;
TSun::~TSun() = default;

void TSun::Set(float theta, float intensity, const TVector3& biasColour, float biasInterp)
{
	m_fTheta = theta;
	m_oBiasColour = biasColour;
	m_fBiasInterp = biasInterp;
	m_fIntensity = intensity;
	ComputeAttenuation(theta, m_oAttenuation, TURBIDITY);
	UpdateColour(m_oColor, m_oColorWithIntensity, m_oAttenuation, m_oBiasColour, m_fBiasInterp, m_fIntensity);
	UpdateDirection(m_oDirection, m_fTheta);
}

void TSun::SetTheta(float theta)
{
	if (m_fTheta != theta)
		Set(theta, m_fIntensity, m_oBiasColour, m_fBiasInterp);
}

void TSun::SetIntensity(float intensity)
{
	if (m_fIntensity == intensity)
		return;
	m_fIntensity = intensity;
	m_oColorWithIntensity.Set(m_oColor.x * intensity, m_oColor.y * intensity, m_oColor.z * intensity, m_oColor.w);
}

void TSun::SetBiasColour(const TVector3& colour, float interp)
{
	m_oBiasColour = colour;
	m_fBiasInterp = interp;
	UpdateColour(m_oColor, m_oColorWithIntensity, m_oAttenuation, m_oBiasColour, m_fBiasInterp, m_fIntensity);
}

// The original computes in x87 registers at 24-bit precision; only the library functions, and what
// is stored as double, are more precise.
void TSun::ComputeAttenuation(float theta, TVector4& colour, int turbidity)
{
	static constexpr float WAVELENGTHS[3] = {0.65f, 0.57f, 0.475f}; // red, green, blue in micrometres

	const float beta = static_cast<float>(turbidity) * 0.04608365822050f + -0.04586025928522f;
	const float angle = theta / TMath::PI * -180.0f + 93.885f;
	const float bend = static_cast<float>(std::pow(static_cast<double>(angle), static_cast<double>(-1.253f)) *
	                                      static_cast<double>(0.15f));
	const double cosine = std::cos(static_cast<double>(theta));
	const float mass = -(1.0f / static_cast<float>(cosine + static_cast<double>(bend)));
	const float mie = beta * mass;
	const float rayleigh = 0.008735f * mass;

	float rgb[3];
	for (int i = 0; i < 3; ++i)
	{
		const double wavelength = static_cast<double>(WAVELENGTHS[i]);
		const float powerR = static_cast<float>(std::pow(wavelength, static_cast<double>(-4.08f)) * rayleigh);
		const float powerM = static_cast<float>(std::pow(wavelength, static_cast<double>(-1.3f)) * mie);
		rgb[i] = static_cast<float>(std::exp(static_cast<double>(powerM)) * std::exp(static_cast<double>(powerR)));
	}
	colour.Set(rgb[0], rgb[1], rgb[2], 1.0f);
}

float TSun::GetTheta() const
{
	return m_fTheta;
}

float TSun::GetIntensity() const
{
	return m_fIntensity;
}

const TVector3& TSun::GetDirection() const
{
	return m_oDirection;
}

const TVector4& TSun::GetColor() const
{
	return m_oColor;
}

const TVector4& TSun::GetColorWithIntensity() const
{
	return m_oColorWithIntensity;
}

void TSun::GetColorAndIntensity(TVector4& colour) const
{
	colour.Set(m_oColor.x, m_oColor.y, m_oColor.z, m_fIntensity);
}

const TVector3& TSun::GetBiasColour() const
{
	return m_oBiasColour;
}

float TSun::GetBiasInterp() const
{
	return m_fBiasInterp;
}

} // namespace Toshi

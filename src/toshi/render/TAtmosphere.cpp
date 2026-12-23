#include "toshi/render/TAtmosphere.h"

#include "toshi/render/DefineClass.h"

#include <bit>
#include <cstdint>

namespace Toshi
{

namespace
{

const TVector3 WHITE(1.0f, 1.0f, 1.0f);

} // namespace

JPOG_DEFINE_CLASS(TAtmosphere, TObject)

// The original leaves the factors undefined.
TAtmosphere::TAtmosphere()
    : m_fNear(-1.0f), m_fFar(1.0f), m_fBetaRayMult(0.0f), m_fBetaMieMult(0.0f), m_fInscatteringMult(0.0f),
      m_fExtinctionMult(0.0f), m_fHGg(0.0f), m_oRayColour(1.0f, 1.0f, 1.0f), m_oMieColour(1.0f, 1.0f, 1.0f)
{
	InitVSConstants();
	CalculateScatteringConstants();
}

TAtmosphere::TAtmosphere(float betaRayMult, float betaMieMult, float inscatteringMult, float extinctionMult, float hgG)
    : TAtmosphere()
{
	SetAll(betaRayMult, betaMieMult, WHITE, WHITE, inscatteringMult, extinctionMult, hgG);
	m_fNear = -10000.0f;
	m_fFar = 10000.0f;
}

TAtmosphere::TAtmosphere(const TAtmosphere& other) = default;
TAtmosphere::~TAtmosphere() = default;

void TAtmosphere::SetAll(float betaRayMult, float betaMieMult, const TVector3& rayColour, const TVector3& mieColour,
                         float inscatteringMult, float extinctionMult, float hgG)
{
	m_fBetaRayMult = betaRayMult;
	m_fBetaMieMult = betaMieMult;
	m_fInscatteringMult = inscatteringMult;
	m_fExtinctionMult = extinctionMult;
	m_oRayColour.Multiply(rayColour, betaRayMult);
	m_oMieColour.Multiply(mieColour, betaMieMult);
	SetAtmHGg(hgG);
	CalculateVSConstants();
}

void TAtmosphere::SetAtmHGg(float g)
{
	m_fHGg = g;
	m_oVSC_HG.Set((1.0f - g) * (1.0f - g), g * g + 1.0f, g * 2.0f, 0.0f);
}

void TAtmosphere::InitVSConstants()
{
	m_oVSC_HG = TVector4::VEC_ZERO; // w is 1
	m_oVSC_OneOverBeta1Plus2.Set(1.0f, 1.0f, 1.0f, 1.0f);
	m_oVSC_Beta1Plus2.Set(1.0f, 1.0f, 1.0f, 1.0f);
	m_oVSC_BetaDash1.Set(1.0f, 1.0f, 1.0f, 1.0f);
	m_oVSC_BetaDash2.Set(1.0f, 1.0f, 1.0f, 1.0f);
}

void TAtmosphere::CalculateScatteringConstants()
{
	// 1 / wavelength of red, green and blue light (650, 570 and 475 nm), and its powers.
	const TVector3 inverse(1.0f / 650e-9f, 1.0f / 570e-9f, 1.0f / 475e-9f);
	const TVector3 squared(inverse.x * inverse.x, inverse.y * inverse.y, inverse.z * inverse.z);
	const TVector3 fourth(squared.x * squared.x, squared.y * squared.y, squared.z * squared.z);

	m_oBetaRayleigh = fourth * std::bit_cast<float>(std::uint32_t{0x111DC049});
	m_oBetaDashRayleigh = fourth * std::bit_cast<float>(std::uint32_t{0x0F16A426});
	m_oBetaDashMie = squared * std::bit_cast<float>(std::uint32_t{0x26226CD1});
	m_oBetaMie = TVector3(squared.x * 0.685f, squared.y * 0.679f, squared.z * 0.67f) *
	             std::bit_cast<float>(std::uint32_t{0x277F22FF});

	m_oVSC_Beta1Plus2.Set(m_oBetaMie.x + m_oBetaRayleigh.x, m_oBetaMie.y + m_oBetaRayleigh.y,
	                      m_oBetaMie.z + m_oBetaRayleigh.z, 1.0f);
	m_oVSC_OneOverBeta1Plus2.Set(1.0f, 1.0f, 1.0f, 1.0f);
	m_oVSC_OneOverBeta1Plus2.Divide(m_oVSC_Beta1Plus2);
}

void TAtmosphere::CalculateVSConstants()
{
	TVector3 mie, rayleigh;
	mie.Multiply(m_oBetaMie, m_oMieColour);
	rayleigh.Multiply(m_oBetaRayleigh, m_oRayColour);
	m_oVSC_Beta1Plus2.Set(mie.x + rayleigh.x, mie.y + rayleigh.y, mie.z + rayleigh.z, 1.0f);
	m_oVSC_OneOverBeta1Plus2.Set(1.0f, 1.0f, 1.0f, 1.0f);
	m_oVSC_OneOverBeta1Plus2.Divide(m_oVSC_Beta1Plus2);
	m_oVSC_BetaDash1.AsVector3().Multiply(m_oBetaDashMie, m_fBetaMieMult);
	m_oVSC_BetaDash2.AsVector3().Multiply(m_oBetaDashRayleigh, m_fBetaRayMult);
}

void TAtmosphere::SetAtmBetaRayMult(float mult)
{
	m_fBetaRayMult = mult;
	CalculateVSConstants();
}

void TAtmosphere::SetAtmBetaMieMult(float mult)
{
	m_fBetaMieMult = mult;
	CalculateVSConstants();
}

void TAtmosphere::SetAtmInscatteringMult(float mult)
{
	m_fInscatteringMult = mult;
	CalculateVSConstants();
}

void TAtmosphere::SetAtmExtinctionMult(float mult)
{
	m_fExtinctionMult = mult;
	CalculateVSConstants();
}

void TAtmosphere::SetNear(float distance)
{
	m_fNear = distance;
}

void TAtmosphere::SetFar(float distance)
{
	m_fFar = distance;
}

float TAtmosphere::GetAtmBetaRayMult() const
{
	return m_fBetaRayMult;
}

float TAtmosphere::GetAtmBetaMieMult() const
{
	return m_fBetaMieMult;
}

float TAtmosphere::GetAtmInscatteringMult() const
{
	return m_fInscatteringMult;
}

float TAtmosphere::GetAtmExtinctionMult() const
{
	return m_fExtinctionMult;
}

float TAtmosphere::GetAtmHGg() const
{
	return m_fHGg;
}

float TAtmosphere::GetNear() const
{
	return m_fNear;
}

float TAtmosphere::GetFar() const
{
	return m_fFar;
}

const TVector3& TAtmosphere::GetBetaRayleigh() const
{
	return m_oBetaRayleigh;
}

const TVector3& TAtmosphere::GetBetaDashRayleigh() const
{
	return m_oBetaDashRayleigh;
}

const TVector3& TAtmosphere::GetBetaMie() const
{
	return m_oBetaMie;
}

const TVector3& TAtmosphere::GetBetaDashMie() const
{
	return m_oBetaDashMie;
}

const TVector4& TAtmosphere::GetVSC_HG() const
{
	return m_oVSC_HG;
}

const TVector4& TAtmosphere::GetVSC_ONE_OVER_BETA_1_PLUS_2() const
{
	return m_oVSC_OneOverBeta1Plus2;
}

const TVector4& TAtmosphere::GetVSC_BETA_1_PLUS_2() const
{
	return m_oVSC_Beta1Plus2;
}

const TVector4& TAtmosphere::GetVSC_BETA_DASH_1() const
{
	return m_oVSC_BetaDash1;
}

const TVector4& TAtmosphere::GetVSC_BETA_DASH_2() const
{
	return m_oVSC_BetaDash2;
}

} // namespace Toshi

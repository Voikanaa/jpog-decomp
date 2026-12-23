#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"

namespace Toshi
{

// How the air of a render context scatters light, for the haze in the distance (TRenderInterface.dll).
// Mie scattering is that of dust, Rayleigh that of the air itself. The model is Hoffman and Preetham,
// "Rendering Outdoor Light Scattering in Real Time" (2002). VSC = vertex shader constant.
class TAtmosphere : public TObject
{
public:
	TAtmosphere();
	TAtmosphere(float betaRayMult, float betaMieMult, float inscatteringMult, float extinctionMult, float hgG);
	TAtmosphere(const TAtmosphere& other);
	~TAtmosphere() override;

	TClass& GetClass() const override;

	void SetAll(float betaRayMult, float betaMieMult, const TVector3& rayColour, const TVector3& mieColour,
	            float inscatteringMult, float extinctionMult, float hgG);
	void SetAtmBetaRayMult(float mult);
	void SetAtmBetaMieMult(float mult);
	void SetAtmInscatteringMult(float mult);
	void SetAtmExtinctionMult(float mult);
	// The g of the Henyey-Greenstein phase function: how much light goes on in its direction.
	void SetAtmHGg(float g);
	void SetNear(float distance);
	void SetFar(float distance);

	float GetAtmBetaRayMult() const;
	float GetAtmBetaMieMult() const;
	float GetAtmInscatteringMult() const;
	float GetAtmExtinctionMult() const;
	float GetAtmHGg() const;
	float GetNear() const;
	float GetFar() const;

	const TVector3& GetBetaRayleigh() const;
	const TVector3& GetBetaDashRayleigh() const;
	const TVector3& GetBetaMie() const;
	const TVector3& GetBetaDashMie() const;

	const TVector4& GetVSC_HG() const;
	const TVector4& GetVSC_ONE_OVER_BETA_1_PLUS_2() const;
	const TVector4& GetVSC_BETA_1_PLUS_2() const;
	const TVector4& GetVSC_BETA_DASH_1() const; // Mie
	const TVector4& GetVSC_BETA_DASH_2() const; // Rayleigh

	TRENDER_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void InitVSConstants();
	void CalculateScatteringConstants();
	void CalculateVSConstants();

	TVector3 m_oBetaMie;
	TVector3 m_oBetaDashMie;
	TVector3 m_oBetaDashRayleigh;
	TVector3 m_oBetaRayleigh;
	float m_fNear;
	float m_fFar;
	float m_fBetaRayMult;
	float m_fBetaMieMult;
	float m_fInscatteringMult;
	float m_fExtinctionMult;
	float m_fHGg;
	TVector3 m_oRayColour;
	TVector3 m_oMieColour;
	TVector4 m_oVSC_HG;
	TVector4 m_oVSC_OneOverBeta1Plus2;
	TVector4 m_oVSC_Beta1Plus2;
	TVector4 m_oVSC_BetaDash1;
	TVector4 m_oVSC_BetaDash2;
};

JPOG_ASSERT_SIZE(TAtmosphere, 0xB8);

} // namespace Toshi

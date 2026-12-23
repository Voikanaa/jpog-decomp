#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"

namespace Toshi
{

// The sun of a render context (TRenderInterface.dll). Its colour follows from its angle: the lower it
// stands, the more air the light passes. The model is Preetham, Shirley and Smits, "A Practical
// Analytic Model for Daylight" (1999).
class TSun : public TObject
{
public:
	TSun();
	TSun(float theta, float intensity);
	TSun(const TSun& other);
	~TSun() override;

	TClass& GetClass() const override;

	void Set(float theta, float intensity, const TVector3& biasColour, float biasInterp);
	// The angle from the zenith in radians.
	void SetTheta(float theta);
	void SetIntensity(float intensity);
	// Mixes the computed colour with this one: 0 is only the sun's, 1 only this one.
	void SetBiasColour(const TVector3& colour, float interp);

	float GetTheta() const;
	float GetIntensity() const;
	const TVector3& GetDirection() const;
	const TVector4& GetColor() const;
	const TVector4& GetColorWithIntensity() const;     // the colour times the intensity
	void GetColorAndIntensity(TVector4& colour) const; // the colour, with the intensity as w
	const TVector3& GetBiasColour() const;
	float GetBiasInterp() const;

	TRENDER_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void ComputeAttenuation(float theta, TVector4& colour, int turbidity);

	float m_fTheta;
	float m_fIntensity;
	TVector3 m_oDirection;
	TVector4 m_oAttenuation;
	TVector4 m_oColorWithIntensity;
	TVector3 m_oBiasColour;
	float m_fBiasInterp;
	TVector4 m_oColor;
};

JPOG_ASSERT_SIZE(TSun, 0x58);

} // namespace Toshi

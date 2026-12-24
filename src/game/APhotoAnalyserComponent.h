#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{
class TVector2;
} // namespace Toshi

class AParams;
class APhotoAnalyser;

// Gives a photo points for one kind of thing in it (SimJP.exe); the base class gives none.
class APhotoAnalyserComponent : public Toshi::TObject
{
public:
	APhotoAnalyserComponent();
	APhotoAnalyserComponent(float range, APhotoAnalyser* owner);
	~APhotoAnalyserComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(); // loads the settings
	virtual float DetermineScore(const Toshi::TVector2& position, const Toshi::TVector2& direction,
	                             const float& fieldOfView);
	virtual void SetAnalyserRange(float range);
	virtual void SetParam(const AParams& params, AParams& result);
	virtual void LoadAnalyserSettings();

	const float& GetScoreMultiplier();
	void SetScoreMultiplier(float multiplier);

protected:
	virtual bool IsLocationInView(const Toshi::TVector2& location, const Toshi::TVector2& position,
	                              const Toshi::TVector2& direction, const float& fieldOfView);
	APhotoAnalyser* GetOwner();

	float m_fRange;
	APhotoAnalyser* m_pOwner;
	float m_fScoreMultiplier;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(APhotoAnalyserComponent, 0x10);

#pragma once

#include "game/APhotoAnalyserComponent.h"

// Points for the landscape in a photo: slopes and trees (SimJP.exe).
class ATerrainAnalyserComponent : public APhotoAnalyserComponent
{
public:
	ATerrainAnalyserComponent();
	ATerrainAnalyserComponent(float range, APhotoAnalyser* owner);
	~ATerrainAnalyserComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	float DetermineScore(const Toshi::TVector2& position, const Toshi::TVector2& direction,
	                     const float& fieldOfView) override;
	void LoadAnalyserSettings() override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ATerrainAnalyserComponent, 0x10);

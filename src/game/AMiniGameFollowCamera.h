#pragma once

#include "game/AFollowCamera.h"

// Follows the vehicle in the park's mini games (SimJP.exe): from closer, and looking anywhere.
class AMiniGameFollowCamera : public AFollowCamera
{
public:
	AMiniGameFollowCamera();
	~AMiniGameFollowCamera() override;

	Toshi::TClass& GetClass() const override;

	bool OnUpdate(float deltaTime) override;
	float ConstMaxDistance() const override;
	float ConstMinDistance() const override;
	float ConstMinPitch() const override;
	float ConstMaxPitch() const override; // less than the minimum, as in the original
	float ConstDefaultPitch() const override;

	const ACamera& operator=(const ACamera& other) override;
	float GetDesiredDist() const override;

	void ClearInterpolateFlag(); // goes to the selected unit at once
	void SetExtraDist(float distance);

	static Toshi::TClass m_sClass;

protected:
	float ConstMinAltitude() const override;
	float ConstMaxAltitude() const override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fExtraDistance;
};

JPOG_ASSERT_SIZE(AMiniGameFollowCamera, 0x3F4);

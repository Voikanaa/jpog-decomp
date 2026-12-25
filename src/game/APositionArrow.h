#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AGameController.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector2.h"

class AAnimatableObject;

namespace Toshi
{
class TVector3;
} // namespace Toshi

// An arrow that moves up and down over a place in the park (SimJP.exe).
class APositionArrow : public Toshi::TObject
{
public:
	APositionArrow(); // not visible
	APositionArrow(const APositionArrow&) = delete;
	APositionArrow& operator=(const APositionArrow&) = delete;
	~APositionArrow() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Update(const float& deltaTime);
	void Render(); // only sets the size again

	bool IsVisible();
	void SetVisible(const bool& isVisible);
	const Toshi::TVector2& GetPosition();
	void SetPosition(const Toshi::TVector2& position);
	void SetPosition(const Toshi::TVector3& position);

	void SetTerrainHeightOffset(const float& offset); // in the middle of the movement
	void SetWaveAmplitude(const float& amplitude);
	void SetWaveFreq(const float& frequency);                                     // in radians per second
	void SetSceneGraphGroup(const AGameController::SCENEGRAPHMODELGROUPS& group); // whose lights it has

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AAnimatableObject* m_pModel = nullptr;
	Toshi::TVector2 m_vPosition;
	float m_fHeightOffset = 2.0f;
	float m_fHeight = 0.0f; // over the ground
	float m_fPhase = 0.0f;
	float m_fWaveFreq = 4.0f;
	float m_fWaveAmplitude = 1.5f;
};

JPOG_ASSERT_SIZE(APositionArrow, 0x24);

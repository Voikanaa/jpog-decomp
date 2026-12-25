#pragma once

#include "game/ABuildingAnimation.h"
#include "game/ANamedAnimation.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TQuaternion;
} // namespace Toshi

class AAnimatableObject;

// A model of its own on a building, such as a flag that shows where the wind blows (SimJP.exe).
class ASeparateAnimation : public ABuildingAnimation
{
public:
	ASeparateAnimation();
	ASeparateAnimation(const ASeparateAnimation&) = delete;
	ASeparateAnimation& operator=(const ASeparateAnimation&) = delete;
	~ASeparateAnimation() override;

	Toshi::TClass& GetClass() const override;
	void Update(float time) override;
	void Play() override;
	void Stop() override;
	void SetLightingNode(Toshi::TLightingNode* node) override;
	void OnRenderChange(bool isRendered) override;

	AAnimatableObject* GetAnimatableObject(); // null if the file names no model
	void PlaySeparateAnimation(int animation, bool isLooped);
	void StopSeparateAnimation(int animation);

	static Toshi::TClass m_sClass;

protected:
	void Create(AUnitBuilding& building, int index, const PProperties* properties) override;
	// Puts the model at the locator, or where the building is. Attached models move with the building's.
	void AttachObject(const Toshi::TQuaternion& rotation, bool isAttached);
	void UpdateWindFacing();

	static constexpr int NUM_ANIMATIONS = 2;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	enum Flags : unsigned int // our names
	{
		FLAG_IDLE = 1, // plays the animations for standing still
		FLAG_WIND = 2
	};

	AAnimatableObject* m_pObject = nullptr;
	ANamedAnimation m_aAnimations[NUM_ANIMATIONS];
	unsigned int m_uiFlags = 0;
	Toshi::TVector3 m_vPosition;
};
JPOG_ASSERT_SIZE(ASeparateAnimation, 0x38);

#pragma once

#include "game/ABuildingAnimation.h"
#include "toshi/kernel/strings/TCStringPool.h"

// Plays when a unit gets on a path of the building, and another animation some time after it has left (SimJP.exe).
class ALinkedAnimation : public ABuildingAnimation
{
public:
	ALinkedAnimation();
	ALinkedAnimation(const ALinkedAnimation&) = delete;
	ALinkedAnimation& operator=(const ALinkedAnimation&) = delete;
	~ALinkedAnimation() override;

	Toshi::TClass& GetClass() const override;
	void Update(float time) override;
	bool DoesMatchAnimationName(const Toshi::TCString& name) override;
	bool CanPathUserEnter(AUnit& unit, int code) override;
	bool CanPathUserExit(AUnit& unit, int code) override; // when the first animation is over
	void PathUserEnter(AUnit& unit, int code) override;
	void PathUserExit(AUnit& unit, int code) override;

	static Toshi::TClass m_sClass;

protected:
	void Create(AUnitBuilding& building, int index, const PProperties* properties) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TPCString m_sName;
	Toshi::TPCString m_sEndName;
	unsigned char m_uiUnused = 0;
	float m_fEndDelay = 0.0f;
	float m_fEndTime = -1.0f; // when the second one starts; negative if it doesn't
};
JPOG_ASSERT_SIZE(ALinkedAnimation, 0x20);

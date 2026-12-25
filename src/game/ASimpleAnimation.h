#pragma once

#include "game/ABuildingAnimation.h"
#include "toshi/kernel/strings/TCStringPool.h"

// An animation of the building's model that plays when told to (SimJP.exe), or always.
class ASimpleAnimation : public ABuildingAnimation
{
public:
	ASimpleAnimation();
	ASimpleAnimation(const ASimpleAnimation&) = delete;
	ASimpleAnimation& operator=(const ASimpleAnimation&) = delete;
	~ASimpleAnimation() override;

	Toshi::TClass& GetClass() const override;
	bool DoesMatchAnimationName(const Toshi::TCString& name) override;
	void Play() override;
	void Stop() override;

	static Toshi::TClass m_sClass;

protected:
	void Create(AUnitBuilding& building, int index, const PProperties* properties) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	enum Flags : unsigned char // of the file; our names
	{
		FLAG_PLAY = 1, // from the start
		FLAG_LOOP = 2  // also if the name has "_lp" in it
	};

	Toshi::TPCString m_sName;
	unsigned char m_uiFlags = 0;
};
JPOG_ASSERT_SIZE(ASimpleAnimation, 0x14);

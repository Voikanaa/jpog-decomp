#pragma once

#include "game/AUnitComponent.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/strings/TCStringPool.h"

// Now and then sends a unit along a path of the building, for decoration (SimJP.exe).
class AAuxAestheticComponent : public AUnitComponent
{
public:
	AAuxAestheticComponent();
	~AAuxAestheticComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;

	void PlayRandomItem();
	void PlayItem(int index);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	class APlayItem
	{
	public:
		Toshi::TPCString m_sUnitType; // our names
		int m_iPath = 0;
	};

	void Imp_UpdateControl(float time) override;
	void PlayItem(APlayItem* item);

	Toshi::TArray<APlayItem> m_aItems;
	float m_fPlayCheckPeriod;
	float m_fPlayCheckChance; // only whether it is above 0 counts
	float m_fLastPlayTime;
};

JPOG_ASSERT_SIZE(AAuxAestheticComponent, 0x2C);

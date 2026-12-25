#pragma once

#include "game/AInteriorNetworkNames.h"
#include "game/AUnitStaticData.h"

class AInteriorPathData;
class AUnitBuilding;

// The paths of one kind in all buildings of a type (SimJP.exe). This class owns them.
class AInteriorNetworkData : public AUnitStaticData
{
public:
	AInteriorNetworkData();
	AInteriorNetworkData(const AInteriorNetworkData&) = delete;
	AInteriorNetworkData& operator=(const AInteriorNetworkData&) = delete;
	~AInteriorNetworkData() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Create(AUnitBuilding& building, int number, const PProperties* properties);

	int GetNumPaths();
	AInteriorPathData* GetPathData(int index);
	int GetNetworkNumber() const;
	AInteriorNetworkNames::NetworkTypes GetNetworkType() const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// The original leaves all of these unset.
	AInteriorPathData** m_apPaths = nullptr;
	int m_iNumPaths = 0;
	int m_iNumber = 0; // in the building
	AInteriorNetworkNames::NetworkTypes m_eType = AInteriorNetworkNames::NETWORK_NONE;
};

JPOG_ASSERT_SIZE(AInteriorNetworkData, 0x14);

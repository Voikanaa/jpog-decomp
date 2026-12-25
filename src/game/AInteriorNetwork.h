#pragma once

#include "common/layout.h"
#include "game/AInteriorNetworkNames.h"
#include "toshi/kernel/TObject.h"

class AInteriorNetworkData;
class AInteriorPath;
class ASaveData;
class AUnitBuilding;
class PProperties;

// The paths of one kind in a building (SimJP.exe): those for visitors, for example. This class owns them.
class AInteriorNetwork : public Toshi::TObject
{
public:
	AInteriorNetwork();
	AInteriorNetwork(const AInteriorNetwork&) = delete;
	AInteriorNetwork& operator=(const AInteriorNetwork&) = delete;
	~AInteriorNetwork() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// The first building of a type also makes the data of the paths.
	void Create(AUnitBuilding& building, int number, const PProperties* properties);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	AInteriorNetworkNames::NetworkTypes GetNetworkType() const;
	AInteriorPath* GetPath(int index);
	int FindPathIndex(AInteriorPath* path); // -1 if it has another one

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void CreatePathArray(int count);
	void SetNetworkName(const char* name);

	AInteriorPath** m_apPaths = nullptr;
	int m_iNumPaths = 0;
	AInteriorNetworkNames::NetworkTypes m_eType = AInteriorNetworkNames::NETWORK_NONE;
	AInteriorNetworkData* m_pData = nullptr; // the unit type owns it
};

JPOG_ASSERT_SIZE(AInteriorNetwork, 0x14);

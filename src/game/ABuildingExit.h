#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AInteriorNetworkNames.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TPCString;
class TVector2;
} // namespace Toshi

class ARoadPoint;
class ASafariPoint;
class AUnitBuilding;
class PProperties;

// A path that starts at an exit of a building.
class AInteriorLink : public Toshi::TNodeList<AInteriorLink>::TNode
{
public:
	int m_iNetwork = 0; // of the building
	int m_iPath = 0;    // in the network
};

// Where a building touches a road (SimJP.exe): the "Exit" sections of the unit's file.
class ABuildingExit : public Toshi::TObject
{
public:
	enum : int // our names, after those in the .ini files
	{
		EXIT_INTERIOR = 0x1, // to a linked building
		EXIT_SNAP_TO_START = 0x2,
		EXIT_MARKER = 0x4, // only shows an arrow, while the player places the building
		EXIT_SAFARI_START = 0x8,
		EXIT_SAFARI_END = 0x10,
		EXIT_SAFARI_REST = 0x20,
		EXIT_ARROW_UP = 0x40,
		EXIT_ARROW_RIGHT = 0x80,
		EXIT_ARROW_DOWN = 0x100,
		EXIT_ARROW_LEFT = 0x200,
		EXIT_BLOCKING = 0x400
	};

	ABuildingExit();
	ABuildingExit(const ABuildingExit&) = delete;
	ABuildingExit& operator=(const ABuildingExit&) = delete;
	~ABuildingExit() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Create(AUnitBuilding& building, int index, const PProperties* properties);
	static void TSTDCALL AddTypeFlags(Toshi::TPCString& type, int& flags);
	static void TSTDCALL AddOptionalFlags(Toshi::TPCString& name, int& flags);

	void AddInteriorLink(AInteriorLink* link); // takes it over
	bool DoesHaveAnyInteriorLinks() const;
	// These give null if there is none. The path is its number in the network.
	AInteriorLink* GetInteriorLinkForNetwork(AUnitBuilding& building, AInteriorNetworkNames::NetworkTypes network,
	                                         int index);
	AInteriorLink* GetInteriorLinkForNetworkPath(AUnitBuilding& building, AInteriorNetworkNames::NetworkTypes network,
	                                             int path);

	void SetPosition(const Toshi::TVector3& position, const Toshi::TVector3& direction);
	const Toshi::TVector3& GetPosition() const;
	const Toshi::TVector3& GetDirection() const;
	void GetRoadPosition(Toshi::TVector2& position); // in blocks of the terrain, from the middle of the building
	void SetRoadPoint(AUnitBuilding* building, ARoadPoint* point, bool);
	ARoadPoint* GetRoadPoint() const;
	void SetSafariPoint(AUnitBuilding* building, ASafariPoint* point);
	ASafariPoint* GetSafariPoint() const;

	void SetFlags(int flags);
	JPOG_CONST_RESULT int GetFlags() const;
	JPOG_CONST_RESULT bool IsFlagInteriorOnly() const;
	JPOG_CONST_RESULT bool IsFlagSnapToStart() const;
	JPOG_CONST_RESULT bool IsFlagMarker() const;
	JPOG_CONST_RESULT bool IsFlagSafariStart() const;
	JPOG_CONST_RESULT bool IsFlagSafariEnd() const;
	JPOG_CONST_RESULT bool IsFlagSafariRest() const;
	JPOG_CONST_RESULT bool IsNormalRoadPoint() const;
	JPOG_CONST_RESULT bool IsSafariRoadPoint() const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TVector3 m_oPosition; // in the park
	Toshi::TVector3 m_oDirection;
	ARoadPoint* m_pRoadPoint = nullptr;
	ASafariPoint* m_pSafariPoint = nullptr;
	int m_iFlags = 0;
	int m_iRoadX = 0;
	int m_iRoadY = 0;
	Toshi::TNodeList<AInteriorLink> m_oLinks;
};

JPOG_ASSERT_SIZE(ABuildingExit, 0x40);

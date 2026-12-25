#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/strings/TCStringPool.h"

struct AModel;
class AUnitFactoryUnitType;
class PProperties;

// A kind of thing next to roads, such as bins and lamps (SimJP.exe), from Data/RoadAdd.ini.
class ARoadAddonType
{
public:
	enum PositionStyle : int // our names: the kind of place on a road
	{
		STYLE_NONE,
		STYLE_STRAIGHT,
		STYLE_T_INTERSECTION, // and corners and ends
		STYLE_CROSSROAD,
		STYLE_COUNT
	};

	ARoadAddonType();
	ARoadAddonType(const ARoadAddonType& other);
	ARoadAddonType& operator=(const ARoadAddonType& other);
	~ARoadAddonType();

	void Initialise(const PProperties* properties);
	Toshi::TPCString GetModelName();
	AModel* GetModelFile(); // loads it first
	PositionStyle GetPositionStyle();
	int GetAutoWeight();                        // how often it appears by itself; 0 for those that the player builds
	int GetParticleType();                      // its lights, see ALensFlareGroupParticles
	AUnitFactoryUnitType* GetUnitFactoryType(); // for those that the player builds

	static float TSTDCALL GetChanceForStyle(PositionStyle style); // that something appears by itself

	static const char* m_aszStyleNames[STYLE_COUNT];

private:
	void LoadModelFile();

	Toshi::TPCString m_sModel;
	AModel* m_pModel;
	PositionStyle m_eStyle;
	int m_iAutoWeight;
	int m_iParticleType;
	AUnitFactoryUnitType* m_pUnitType;
};

JPOG_ASSERT_SIZE(ARoadAddonType, 0x18);

#pragma once

#include "game/AInteriorNetworkNames.h"
#include "game/AUnitStaticData.h"

namespace Toshi
{
class TCString;
class TSkeletonSequence;
} // namespace Toshi

class AUnitBuilding;

// What a path is like in all buildings of a type (SimJP.exe): the "Path" sections of a network in the unit's file.
// A path is a bone that moves through the building in an animation of the building's model.
class AInteriorPathData : public AUnitStaticData
{
public:
	enum PathFlags : int // our names, after those in the .ini files
	{
		PATH_ON_GROUND = 0x1,
		PATH_CANT_QUEUE = 0x2,
		PATH_INVISIBLE = 0x4,
		PATH_INSTANT = 0x8, // starts at the end
		PATH_TO_LINKED_BUILDING = 0x10,
		PATH_HOOKED_TO_ANIMATION = 0x20, // units move with something on the building instead
		PATH_EXPLICIT_TRANSFORMS = 0x40, // units turn with the bone in all directions
		PATH_DIE_AT_END = 0x80,
		PATH_RANDOM_TRANSFORM_OFFSET = 0x100, // see AInteriorSpecialPathData
		PATH_EXIT_EMERGENCY = 0x200,
		PATH_NO_SHADOW = 0x400,
		PATH_SMOOTH_START = 0x800,
		PATH_SMOOTH_END = 0x1000
	};

	AInteriorPathData();
	~AInteriorPathData() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void Create(AUnitBuilding& building, const PProperties* properties, int network,
	                    AInteriorNetworkNames::NetworkTypes type, int path, int numPaths);
	virtual const Toshi::TClass& GetPathClass();

protected:
	friend class AInteriorPath;
	friend class AInteriorAnimatingPath;

	static constexpr int MAX_NEXT_PATHS = 8; // our name

	bool DoesHaveAnimation();
	void SetFlag(PathFlags flag, bool isSet);
	bool GetFlag(PathFlags flag);

	Toshi::TSkeletonSequence* m_pSequence = nullptr;
	int m_iSequence = -1;
	int m_iBone = -1;
	float m_fSpacedDelta = 0.3f;  // seconds between units
	float m_fQueueSpacing = 0.3f; // also in seconds
	unsigned short m_uiFlags = 0;
	unsigned char m_uiMaxUsers = 0;                                               // 0 for any number
	signed char m_aiNextPaths[MAX_NEXT_PATHS] = {-1, -1, -1, -1, -1, -1, -1, -1}; // in the network
	signed char m_iNumNextPaths = 0;
	signed char m_iUnused = -1;
	signed char m_iToExit = -1; // the building's exit; or the path in the linked building
	signed char m_iNetwork = 0;
	signed char m_iAnimation = -1; // the ABuildingAnimation its users wait for
	signed char m_iAnimationCode = -1;
	signed char m_iCountPath = -1; // the path that counts the users of this one
	int m_iFromExit = -1;
	int m_iPath = 0;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetNextPathList(char* list); // numbers with spaces between them
	void SetAnimation(AUnitBuilding& building, const Toshi::TCString& sequence, const Toshi::TCString& bone);
};

JPOG_ASSERT_SIZE(AInteriorPathData, 0x34);

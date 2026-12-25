#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/kernel/math/TVector3.h"

class AUnit;
class AUnitBuilding;

// The parts of fences: each of the first four comes in three sizes. Our names.
enum WALLTYPE : int
{
	WALLTYPE_SECTION,
	WALLTYPE_POST,
	WALLTYPE_CORNER,
	WALLTYPE_CROSSING,
	WALLTYPE_COUNT_PER_SIZE,
	WALLTYPE_MEDIUM_SECTION = WALLTYPE_COUNT_PER_SIZE,
	WALLTYPE_LARGE_SECTION = 2 * WALLTYPE_COUNT_PER_SIZE,
	WALLTYPE_GATE = 3 * WALLTYPE_COUNT_PER_SIZE, // these also have three sizes
	WALLTYPE_VENT = WALLTYPE_GATE + 3,
	WALLTYPE_COUNT = WALLTYPE_VENT + 3
};

// Directions on the terrain, in the order of ABlockPath::m_avDir. Our names.
enum eWallDirEnum : int
{
	WALLDIR_POSZ,
	WALLDIR_NEGX_POSZ,
	WALLDIR_NEGX,
	WALLDIR_NEGX_NEGZ,
	WALLDIR_NEGZ,
	WALLDIR_POSX_NEGZ,
	WALLDIR_POSX,
	WALLDIR_POSX_POSZ,
	WALLDIR_COUNT
};

// A section of a fence, a post between them, or a building in a fence such as a gate (SimJP.exe).
class AWallUnitNode : public Toshi::TQList<AWallUnitNode>::TNode
{
public:
	static constexpr unsigned char NO_FLARE = 0xFF;

	AWallUnitNode();
	AWallUnitNode(const AWallUnitNode& other); // with its links, so the list doesn't know the copy
	AWallUnitNode& operator=(const AWallUnitNode& other);
	~AWallUnitNode();

	// The units that stand for the posts, one for each size.
	static void TSTDCALL CreateStatics();
	static void TSTDCALL DestroyStatics();

	void Init();
	void Destroy(); // the unit or the building

	// The section's own unit. Posts share a unit, which moves to where it is asked for; buildings give null.
	AUnit* GetWallUnit();
	AUnitBuilding* GetAddonUnit();
	bool IsAddon() const;
	const Toshi::TVector3& GetPosition() const;
	void SetPosition(const Toshi::TVector3& position);
	const Toshi::TVector3& GetFacing() const; // along the fence
	void SetFacing(const Toshi::TVector3& facing);
	eWallDirEnum GetDir();

	// Only sections have health.
	float GetHealth() const;
	float GetHealthRatio() const;
	void SetHealth(float health);
	void DecrHealth(float amount);

	WALLTYPE GetType();
	void SetType(WALLTYPE type);      // repairs it
	void UpgradeNode(bool toLargest); // else to the next size

	// The directions in which the fence goes on: a bit for each eWallDirEnum.
	unsigned char GetExits() const;
	void SetExits(unsigned char exits);
	void AddExits(unsigned char exits);
	void DelExits(unsigned char exits);
	int GetNumExits() const;

	bool IsElectric();
	void SetElectric(bool isElectric);
	bool IsBroken(); // posts: a section next to it is missing
	void SetBroken(bool isBroken);
	bool HasBeenChecked() const; // while following a fence
	void SetChecked(bool isChecked);
	unsigned char GetFlareID(); // of the ALensFlareGroupParticles
	void SetFlareID(unsigned char id);

private:
	friend class AWallManager;

	void SetFlag(unsigned int flag, bool isSet);
	void UpgradeAsNonAddon(bool toLargest);
	void UpgradeAsAddon(bool toLargest);

	static AUnit* sm_pPT1Unit;
	static AUnit* sm_pPT2Unit;
	static AUnit* sm_pPT3Unit;

	AUnit* m_pUnit;
	Toshi::TVector3 m_vPosition;
	Toshi::TVector3 m_vFacing;
	WALLTYPE m_eType;
	eWallDirEnum m_eDir;
	AUnitBuilding* m_pAddon;
	unsigned int m_uiFlags; // the exits, the flags and the flare
};

JPOG_ASSERT_SIZE(AWallUnitNode, 0x34);

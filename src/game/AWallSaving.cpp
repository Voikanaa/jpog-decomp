// Saving and loading fences (AWallManager): one byte for each post, then the health of the walls. Buildings such as
// gates are saved with the units, and take the places of their sections when those are loaded.

#include "game/AActiveUnit.h"
#include "game/ABlockPath.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitTraits.h"
#include "game/AWallManager.h"
#include "game/WallNodes.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/file/TFile.h"

#include <algorithm>

using Toshi::TFile;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr unsigned int CELL_SIZE = 8; // ASimJPTerrain::s_uiTerrainUIBlockSize

// A post's byte: its size from 1 to 3, the directions of its walls, and whether a wall is missing.
constexpr unsigned int SIZE_MASK = 0x3;
constexpr unsigned int BROKEN = 0x80;
struct SavedExit
{
	unsigned int uiBit;
	eWallDirEnum eDirection;
};
constexpr SavedExit SAVED_EXITS[] = {
    {0x8, WALLDIR_POSZ}, {0x10, WALLDIR_POSX}, {0x20, WALLDIR_NEGZ}, {0x40, WALLDIR_NEGX}};

// The health of a wall in two bits; four walls share a byte.
constexpr unsigned int FULL_HEALTH = 3;
constexpr unsigned int HEALTH_BITS = 2;
constexpr unsigned int BITS_PER_BYTE = 8;

float GetMaxHealth(const AUnit& unit)
{
	float health = 0.0f;
	unit.GetTypeInfo()->GetUnitAttribute(health, AUnitTraits::GetTraitString(TRAIT_HEALTH), "Traits");
	return health;
}

unsigned int GetSavedHealth(const AWallUnitNode& wall, const AUnit* unit)
{
	const float maxHealth = unit ? GetMaxHealth(*unit) : 0.0f;
	return !unit || wall.GetHealth() >= maxHealth ? FULL_HEALTH
	                                              : static_cast<unsigned int>(wall.GetHealth() / maxHealth * 3.0f);
}

// Calls `function(x, z)` for the centre of each cell.
template <typename Function> void VisitCells(Function function)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	for (unsigned int z = CELL_SIZE / 2; z < terrain.GetSizeZ(); z += CELL_SIZE)
		for (unsigned int x = CELL_SIZE / 2; x < terrain.GetSizeX(); x += CELL_SIZE)
			function(x, z);
}

// Whether the next cell in a direction is part of a fence too.
bool IsFenceInDirection(unsigned int x, unsigned int z, eWallDirEnum direction)
{
	const TVector2& offset = ABlockPath::m_avDir[direction];
	const int step = static_cast<int>(CELL_SIZE);
	return AParkManager::GetTerrain()->IsFence(
	    static_cast<unsigned int>(static_cast<int>(x) + static_cast<int>(offset.x) * step),
	    static_cast<unsigned int>(static_cast<int>(z) + static_cast<int>(offset.y) * step));
}

} // namespace

namespace jpog
{

struct WallLoader
{
	// Only posts are saved: puts the sections at their exits to larger z and smaller x.
	static void CreateWalls(AWallManager& walls, bool checkFence)
	{
		for (AWallUnitNode* post : walls.m_pNodes->GetAllPosts())
		{
			const TVector3 position = post->GetPosition();
			for (const eWallDirEnum direction : {WALLDIR_POSZ, WALLDIR_NEGX})
			{
				if (!(post->GetExits() & 1 << direction))
					continue;
				if (checkFence &&
				    !IsFenceInDirection(static_cast<unsigned int>(static_cast<int>(position.x)),
				                        static_cast<unsigned int>(static_cast<int>(position.z)), direction))
					continue;
				const TVector3& facing = direction == WALLDIR_POSZ ? TVector3::VEC_POSZ : TVector3::VEC_NEGX;
				const int size = post->GetType() / WALLTYPE_COUNT_PER_SIZE;
				AWallUnitNode* wall = walls.AddWall(static_cast<WALLTYPE>(size * WALLTYPE_COUNT_PER_SIZE),
				                                    position + facing * 4.0f, facing);
				wall->SetExits(static_cast<unsigned char>(1 << direction | 1 << (direction + 4)));
				walls.SetFenceHeight(wall);
			}
		}
	}
};

} // namespace jpog

bool AWallManager::Serialise(ASaveData& data)
{
	Toshi::TCString name("wall");
	TFile* file = data.CreateBinarySubFile(name);
	if (!file)
		return false;
	WriteSaveData(file);
	data.AddSaveSize(file);
	TFile::Destroy(file);
	return true;
}

bool AWallManager::Deserialise(ASaveData& data)
{
	DestroyAllUnits();
	Toshi::TCString name("wall");
	TFile* file = data.OpenBinarySubFile(name);
	if (!file)
		return false;
	if (file->GetSize() > 0)
	{
		if (data.GetClassVersionMajor(ASaveData::m_sClass) > 0 && data.GetClassVersionMinor(ASaveData::m_sClass) > 0)
			ReadSaveDataV11(file);
		else
			ReadSaveData(file);
	}
	TFile::Destroy(file);
	return true;
}

void AWallManager::WriteSaveData(TFile* file)
{
	VisitCells(
	    [&](unsigned int x, unsigned int z)
	    {
		    if (!AParkManager::GetTerrain()->IsFence(x, z))
			    return;
		    unsigned int saved = 0;
		    if (AWallUnitNode* post = GetPost(static_cast<int>(x), z))
		    {
			    saved = static_cast<unsigned int>(post->m_eType / WALLTYPE_COUNT_PER_SIZE + 1);
			    for (const SavedExit& exit : SAVED_EXITS)
				    if (post->GetExits() & 1 << exit.eDirection)
					    saved |= exit.uiBit;
			    if (post->IsBroken())
				    saved |= BROKEN;
		    }
		    const auto byte = static_cast<unsigned char>(saved);
		    file->Write(&byte, 1);
	    });

	m_pNodes->SortWalls();
	unsigned char byte = 0;
	unsigned int bits = 0;
	for (const std::unique_ptr<AWallUnitNode>& wall : m_pNodes->GetWalls())
	{
		byte = static_cast<unsigned char>(byte | GetSavedHealth(*wall, wall->m_pUnit) << bits);
		bits += HEALTH_BITS;
		if (bits == BITS_PER_BYTE)
		{
			file->Write(&byte, 1);
			byte = 0;
			bits = 0;
		}
	}
	if (bits > 0)
		file->Write(&byte, 1);
}

void AWallManager::ReadSaveDataV11(TFile* file)
{
	VisitCells(
	    [&](unsigned int x, unsigned int z)
	    {
		    ASimJPTerrain& terrain = *AParkManager::GetTerrain();
		    unsigned char saved = 0;
		    if (!terrain.IsFence(x, z) || file->Read(&saved, 1) == 0 || saved == 0)
			    return;
		    m_eSize = static_cast<WALLSIZE>((saved & SIZE_MASK) - 1);
		    unsigned int exits = 0;
		    eWallDirEnum direction = WALLDIR_POSZ;
		    for (const SavedExit& exit : SAVED_EXITS)
		    {
			    if (!(saved & exit.uiBit) || !IsFenceInDirection(x, z, exit.eDirection))
				    continue;
			    exits |= 1u << exit.eDirection;
			    direction = exit.eDirection;
		    }
		    if (exits == 0)
		    {
			    terrain.SetUIFlags(x, z, 0);
			    return;
		    }
		    AWallUnitNode* post =
		        CreatePostUnit(TVector2(static_cast<float>(x), static_cast<float>(z)), direction, direction, exits);
		    if (saved & BROKEN)
			    post->SetBroken(true);
	    });

	jpog::WallLoader::CreateWalls(*this, true);
	for (AWallUnitNode* post : m_pNodes->GetAllPosts())
	{
		for (int direction = 0; direction < WALLDIR_COUNT; direction += 2)
		{
			const auto exit = static_cast<unsigned char>(1 << direction);
			if (GetWall(static_cast<int>(post->m_vPosition.x), static_cast<int>(post->m_vPosition.z),
			            static_cast<eWallDirEnum>(direction), false))
				post->AddExits(exit);
			else
				post->DelExits(exit);
		}
	}
	ResetAllPostHeights();

	m_pNodes->SortWalls();
	unsigned char byte = 0;
	unsigned int bits = BITS_PER_BYTE;
	for (const std::unique_ptr<AWallUnitNode>& wall : m_pNodes->GetWalls())
	{
		if (bits == BITS_PER_BYTE)
		{
			if (file->Read(&byte, 1) == 0)
				break;
			bits = 0;
		}
		const unsigned int health = static_cast<unsigned int>(byte) >> bits & FULL_HEALTH;
		if (health != FULL_HEALTH)
			wall->SetHealth(0.25f * GetMaxHealth(*wall->m_pUnit) * static_cast<float>(health));
		bits += HEALTH_BITS;
	}
}

// The first version has the shapes of posts and their directions, but no health.
void AWallManager::ReadSaveData(TFile* file)
{
	static constexpr unsigned char SHAPES[] = {0x01, 0x11, 0x41, 0x21, 0x45, 0x55}; // exits, before turning
	VisitCells(
	    [&](unsigned int x, unsigned int z)
	    {
		    ASimJPTerrain& terrain = *AParkManager::GetTerrain();
		    unsigned char saved = 0;
		    if (!terrain.IsFence(x, z) || file->Read(&saved, 1) == 0 || saved == 0)
			    return;
		    m_eSize = static_cast<WALLSIZE>((saved & SIZE_MASK) - 1);
		    const unsigned int shape = std::min(saved >> 2 >> 3, 5);
		    const auto direction = static_cast<eWallDirEnum>(saved >> 2 & 7);
		    const unsigned char exits = RotateExitsFromTop(SHAPES[shape], direction);
		    CreatePostUnit(TVector2(static_cast<float>(x), static_cast<float>(z)), direction, direction, exits);
	    });
	jpog::WallLoader::CreateWalls(*this, false);
	ResetAllPostHeights();
}

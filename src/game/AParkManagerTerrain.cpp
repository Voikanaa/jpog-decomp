// New terrains, and what saves have of a terrain.

#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/terrain/TTerrainSection.h"

#include <array>
#include <cstdint>

using Toshi::TCString;
using Toshi::TFile;

namespace
{

// What stands in the four cells of a section: 5 bits each in the terrain, 4 bits in saves. Anything they have no room
// for, such as the platforms of high buildings, becomes s_uiFreeBuilding.
std::uint16_t PackCells(unsigned int cells)
{
	unsigned int packed = 0;
	for (unsigned int cell = 0; cell < 4; ++cell)
	{
		unsigned int content = (cells >> (5 * cell)) & 0x1F;
		if (content > ASimJPTerrain::s_uiDirtyRoadWithBin)
			content = ASimJPTerrain::s_uiFreeBuilding;
		packed |= content << (4 * cell);
	}
	return static_cast<std::uint16_t>(packed);
}

unsigned int UnpackCells(std::uint16_t packed)
{
	unsigned int cells = 0;
	for (unsigned int cell = 0; cell < 4; ++cell)
		cells |= ((static_cast<unsigned int>(packed) >> (4 * cell)) & 0xF) << (5 * cell);
	return cells;
}

unsigned int GetCellMask()
{
	return (1U << (4 * ASimJPTerrain::s_uiNumBitsPerUI)) - 1;
}

std::uint16_t GetCells(const ASimJPTerrain& terrain, unsigned int x, unsigned int z)
{
	return PackCells((terrain.GetSectionFlags(x, z) >> ASimJPTerrain::s_uiTLUIShift) & GetCellMask());
}

void SetCells(ASimJPTerrain& terrain, unsigned int x, unsigned int z, std::uint16_t packed)
{
	const unsigned int shift = ASimJPTerrain::s_uiTLUIShift;
	const unsigned int others = terrain.GetSectionFlags(x, z) & ~(GetCellMask() << shift);
	terrain.SetSectionFlags(x, z, others | ((UnpackCells(packed) & GetCellMask()) << shift));
	terrain.GetSection(x, z)->SetDirty(true);
}

void RemoveBuildings(ASimJPTerrain& terrain)
{
	const unsigned int cell = ASimJPTerrain::s_uiTerrainUIBlockSize;
	for (unsigned int x = 0; x < terrain.GetSizeX(); x += cell)
		for (unsigned int z = 0; z < terrain.GetSizeZ(); z += cell)
			if (ASimJPTerrain::IsBuildingFlag(terrain.GetUIFlags(x, z)))
				terrain.SetUIFlags(x, z, 0);
}

} // namespace

void AParkManager::GenerateTerrain()
{
	using Field = ASimJPHeightField;
	switch (static_cast<int>(s_eIslandCreationType))
	{
	case 0:
		m_pSimJPTerrain->GenerateCustom(
		    Field::sm_uiDefaultSeed, Field::sm_fDefaultBeachHeight, Field::sm_fDefaultFalloff,
		    Field::sm_fDefaultIslandShapePower, Field::sm_fDefaultHillHeight, Field::sm_iDefaultNoOfMountains,
		    Field::sm_iDefaultMaxMountainRadius, Field::sm_iDefaultMaxMountainHeight, Field::sm_iDefaultNoOfRivers,
		    Field::sm_iDefaultNoOfRiverJoins, Field::sm_fDefaultMinPercentBuildableLand,
		    Field::sm_fDefaultMaxPercentBuildableLand, Field::sm_fDefaultWaterHeight);
		break;
	case 1:
	case 2:
	case 3:
		m_pSimJPTerrain->GenerateIslaNublar();
		break;
	default:
		break;
	}
}

// The heights, and then what stands on them: 32 bits for two sections.
bool AParkManager::SerialiseTerrain(ASaveData& data)
{
	TCString heights("terrain");
	TFile* file = data.CreateBinarySubFile(heights);
	if (!file)
		return false;
	m_pSimJPTerrain->Serialise(file);
	data.AddSaveSize(file);
	TFile::Destroy(file);

	TCString cells("UISave");
	file = data.CreateBinarySubFile(cells);
	if (!file)
		return false;
	const Toshi::THeightField& field = *m_pSimJPTerrain->GetHeightField();
	for (unsigned int z = 0; z < field.GetFieldSectionsZ(); ++z)
	{
		for (unsigned int x = 0; x < field.GetFieldSectionsX(); x += 2)
		{
			std::array<std::uint16_t, 2> pair = {GetCells(*m_pSimJPTerrain, x, z), 0};
			if (x + 1 < field.GetFieldSectionsX())
				pair[1] = GetCells(*m_pSimJPTerrain, x + 1, z);
			file->Write(pair.data(), sizeof(pair));
		}
	}
	data.AddSaveSize(file);
	TFile::Destroy(file);
	return true;
}

bool AParkManager::DeserialiseTerrain(ASaveData& data)
{
	TCString heights("terrain");
	TFile* file = data.OpenBinarySubFile(heights);
	if (!file)
		return false;
	m_pSimJPTerrain->Deserialise(file);
	TFile::Destroy(file);

	TCString cells("UISave");
	file = data.OpenBinarySubFile(cells);
	if (!file)
		return false;
	const Toshi::THeightField& field = *m_pSimJPTerrain->GetHeightField();
	for (unsigned int z = 0; z < field.GetFieldSectionsZ(); ++z)
	{
		for (unsigned int x = 0; x < field.GetFieldSectionsX(); x += 2)
		{
			std::array<std::uint16_t, 2> pair = {};
			file->Read(pair.data(), sizeof(pair));
			SetCells(*m_pSimJPTerrain, x, z, pair[0]);
			if (x + 1 < field.GetFieldSectionsX())
				SetCells(*m_pSimJPTerrain, x + 1, z, pair[1]);
		}
	}
	TFile::Destroy(file);

	AMissionController& missions = *AMissionController::GetInstance();
	if (missions.IsMissionRunning() && !missions.IsMissionSiteB(-1))
		RemoveBuildings(*m_pSimJPTerrain);
	jpog::RefreshMinimap(0, 0, field.GetFieldSizeX() - 1, field.GetFieldSizeZ() - 1);
	return true;
}

#pragma once

// Unit files for the tests, in a folder that looks like the game's. Needs a TestGameKernel.

#include "game/ADiseaseManager.h"
#include "game/AFlockManager.h"
#include "game/AUnitBehaviourMgr.h"
#include "game/AUnitIcons.h"
#include "game/AUnitManager.h"
#include "game/AUnitNNManager.h"
#include "render/GameFiles.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <filesystem>
#include <string>

namespace jpog::test
{

inline Toshi::TPCString Pooled(const char* text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

inline void SetGameFolder(const std::filesystem::path& folder)
{
	Toshi::TFileManager::GetFileManager()->FindFileSystem("local")->SetPrefix(folder.string().c_str());
}

inline void WriteUnit(const TemporaryFolder& folder, const char* name, const std::string& text)
{
	std::filesystem::create_directories(folder.Get() / "Data/Units");
	folder.Write((std::string("Data/Units/") + name).c_str(), Bytes(text.begin(), text.end()));
}

// Gives a unit manager the managers for behaviours, neural nets, herds and icons (without a screen).
struct UnitManagerAccess
{
	static void CreateManagers(AUnitManager& manager)
	{
		manager.m_pNNetManager = new AUnitNNManager;
		manager.m_pNNetManager->Create();
		manager.m_pBehaviourManager = new AUnitBehaviourMgr;
		manager.m_pBehaviourManager->Create();
		manager.m_pFlockManager = new AFlockManager;
		manager.m_pUnitIcons = new AUnitIcons;
	}
	// Without InitialiseUnit, for loading.
	static AUnit* CreateEmptyUnit(AUnitManager& manager, const char* type)
	{
		return manager.CreateNonInitUnit(Pooled(type));
	}
	static void Update(AUnitManager& manager, float time) { manager.OnUpdate(time); }
	// Needs the park's managers.
	static void CreateDiseaseManager(AUnitManager& manager) { manager.m_pDiseaseManager = new ADiseaseManager; }
};

} // namespace jpog::test

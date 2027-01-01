#pragma once

#include "game/ATreeManager.h"
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/math/TVector3.h"

#include <array>
#include <memory>
#include <vector>

class AAnimatableObject;
class ACamera;
class AFlyingModelParticles;
class APuffCloudParticles;
class ASimJPTerrain;

namespace Toshi
{
class TFile;
class TGUITextureSection;
class TLightingNode;
class TPlane;
class TTextureResource;
} // namespace Toshi

namespace jpog
{
struct PreviewAccess;
}

// The small island that turns in the dialog for a new park (SimJP.exe), with trees, birds and clouds around it. It has
// a terrain of its own, but the island on it is made from the same numbers as the one that the game would build.
class ASimJPTerrainPreview
{
public:
	ASimJPTerrainPreview(); // with the numbers of the last island; generates nothing yet
	ASimJPTerrainPreview(const ASimJPTerrainPreview&) = delete;
	ASimJPTerrainPreview& operator=(const ASimJPTerrainPreview&) = delete;
	virtual ~ASimJPTerrainPreview();

	void SetSeed(unsigned int seed);
	void SetIslandShape(float power);
	void SetMountains(unsigned int count);
	void SetRivers(unsigned int count, unsigned int joins);
	void SetTrees(int clumpingPoints, int clumpingDistance, float chanceOutsideClump, float chanceOnFlatGround,
	              float chanceOnSteepGround, float noise, float chanceHigh); // see ATreeManager

	void GenerateTerrain(); // and its trees
	void GenerateTrees();   // only decides where they are
	// Puts models of trees on the island; `isShown` is false to remove them. It makes no texture.
	void GenTextureFromTerrain(bool isShown);
	void ShowTrees(bool isShown);
	void LoadFromTerrainSaveFile(Toshi::TFile* file); // null does nothing

	bool Update(float deltaTime);
	void Render();
	void RenderSky(bool isShown); // behind the GUI
	void RotateIsland(bool isRotating);
	ACamera* GetCamera();

	static bool TSTDCALL OnGUIPaint(ASimJPTerrainPreview* preview, Toshi::TGUIScreen* screen,
	                                Toshi::TGUIScreenPaintEvent* event);

protected:
	void ActivateNextTerrain(); // unused: the island slides away and another one comes

private:
	friend struct jpog::PreviewAccess;

	static constexpr unsigned int NUM_ISLANDS = 2; // but only the first one is used

	void SetDefaultGenerationValuesFromCurrent();
	void AddBirds();
	void CreateClouds(); // empty in the original
	void RenderSky(Toshi::TGUIScreen* screen);
	// The planes of a view from `position`, with half of the angle that it is high.
	void TestCreatePlanes(Toshi::TPlane* const planes, const Toshi::TVector3& position, float nearDistance,
	                      float farDistance, float halfAngle, const Toshi::TVector3& up,
	                      const Toshi::TVector3& forward);
	void ResetTrees();
	void AddTree(const Toshi::TVector3& position, const Toshi::TVector3& scale, float angle); // ignores the scale

	// Our names.
	unsigned int m_uiWorldWidth = 1008; // the size of the island that the game would build
	unsigned int m_uiWorldDepth = 1008;
	unsigned int m_uiSeed;
	float m_fShapePower;
	unsigned char m_uiMountains;
	unsigned char m_uiRivers;
	unsigned char m_uiRiverJoins;
	int m_iClumpingPoints;
	int m_iClumpingDistance;
	float m_fChanceOutsideClump;
	float m_fChanceOnFlatGround;
	float m_fChanceOnSteepGround;
	float m_fNoise;
	float m_fChanceHigh;

	std::array<std::unique_ptr<ASimJPHeightFieldGeneration>, NUM_ISLANDS> m_aHeights;
	std::array<std::unique_ptr<ATreeManager::ATreeRegionsPreview>, NUM_ISLANDS> m_aTreeRegions;
	unsigned int m_uiLastIsland = 0;
	unsigned int m_uiIsland = 0;
	ASimJPTerrain* m_pTerrain = nullptr; // null without SimJPTerrain.dll

	bool m_bRotating = true;
	bool m_bTreesShown = false;
	bool m_bSkyShown = false;
	ACamera* m_pCamera;

	// Two halves of a picture.
	Toshi::TTextureResource* m_apSkyTextures[2] = {};
	Toshi::TGUITextureSection* m_apSkySections[2] = {};
	short m_aiSkyTextureIDs[2] = {-1, -1};
	Toshi::TListener<ASimJPTerrainPreview, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oPaintListener;

	// While the next island comes.
	bool m_bMoving = false;
	bool m_bHalfMoved = false;
	float m_fMoveTime = 0.0f;
	float m_fMoveDuration = 0.7f;
	Toshi::TVector3 m_vOffset;
	Toshi::TVector3 m_vLastOffset;
	Toshi::TVector3 m_vFocalPoint;

	std::vector<std::unique_ptr<AAnimatableObject>> m_aTrees; // the first ones are on the island
	unsigned int m_uiTreesShown = 0;
	unsigned int m_uiTreeModel; // for AModelRepos
	Toshi::TLightingNode* m_pLight;
	AFlyingModelParticles* m_pBirds;
	APuffCloudParticles* m_pClouds;
};

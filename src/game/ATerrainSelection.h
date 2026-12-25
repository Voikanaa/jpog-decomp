#pragma once

#include "common/abi.h"
#include "simjpterrain/ASimJPHeightField.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TMaterial;
class TSysMaterial;
class TSysMesh;
class TTerrainDecal;
} // namespace Toshi

namespace jpog
{
struct FootPrint;
struct SelectionMesh;
namespace test
{
struct TerrainSelectionAccess;
}
} // namespace jpog

// The part of the ground that the player works on: its cursor, its height and a preview of new hills and lakes
// (SimJP.exe).
class ATerrainSelection : public Toshi::TTask
{
public:
	// The shape of the cursor; our names, after the numbers of the AGameController's materials.
	enum eTerrainSelectTypeEnum : int
	{
		SELECT_SQUARE,
		SELECT_CIRCLE,
		SELECT_MATERIAL_B = 3,
		SELECT_MATERIAL_C, // can be animated
		SELECT_MATERIAL_10,
		SELECT_MATERIAL_F,
		SELECT_NONE
	};

	// Our names.
	enum Flags : unsigned char
	{
		FLAG_ANIMATED = 1,
		FLAG_BRIGHTER = 2, // the way the animation goes now
		FLAG_CELLS = 4     // the cursor jumps from cell to cell
	};

	enum eUIRot : int // in quarters; our names
	{
		UIROT_0,
		UIROT_1,
		UIROT_2,
		UIROT_3
	};

	ATerrainSelection();
	ATerrainSelection(const ATerrainSelection&) = delete;
	ATerrainSelection& operator=(const ATerrainSelection&) = delete;
	~ATerrainSelection() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;
	virtual void Render(); // the preview and the pictures on the ground

	// The cursor.
	void SetSelectionType(eTerrainSelectTypeEnum type);
	void SetSelectionType(eTerrainSelectTypeEnum type, const Toshi::TVector2& center, unsigned int width,
	                      unsigned int height);
	void SetSquareSelection(const Toshi::TVector2& center, unsigned int width, unsigned int height);
	void SetSquareSelection(unsigned int width, unsigned int height);
	void SetCircleSelection(const Toshi::TVector2& center, unsigned int width, unsigned int height);
	void SetPathSelection(const Toshi::TVector2& from, Toshi::TVector2& to); // not finished in the original
	bool IsSquareSelection();
	bool IsCircleSelection();
	const Toshi::TVector2& GetCenter();
	void SetCenter(const Toshi::TVector2& center);
	unsigned int GetWidth();
	void SetWidth(unsigned int width);
	unsigned int GetHeight(); // the size along z
	void SetHeight(unsigned int height);
	void SetColour(const Toshi::TVector3& colour);
	void SetFlags(unsigned char flags);
	void ClearFlags(unsigned char flags);

	// Change the ground below a square or circle. False, with a sound, if something is in the way.
	bool Level(float height, bool isUneven);
	bool Level(bool isUneven); // to the height at the center
	bool Raise(float height);
	bool Lower(float height);
	float GetSelectedHeight();    // at the center
	void RefreshTerrainObjects(); // after a change of the terrain's height

	// Shows what ASimJPHeightField::CreateTerrain would make, with a vertex at each step.
	void RenderTerrainMesh(float left, float top, float right, float bottom, float stepX, float stepZ, float height,
	                       float slope, ASimJPHeightField::TERRAIN_TYPE type);
	// Places in the way of it, for all previews until they are cleared. 10 at most.
	void AddTerraformObstruction(unsigned int x, unsigned int z);
	void ClearTerraformObstructions();

	// A square picture on the ground, for one frame.
	void AddUIFootPrint(unsigned int x, unsigned int z, eUIRot rotation, float halfWidth, const Toshi::TVector3& colour,
	                    Toshi::TMaterial* material);

	static const Toshi::TVector3 sm_vStandardCol;
	static const Toshi::TVector3 sm_vValidCol;
	static const Toshi::TVector3 sm_vInvalidCol;
	static const Toshi::TVector3 sm_vValidRoadPointCol;
	static const Toshi::TVector3 sm_vValidSafariPointCol;
	static const unsigned int s_iMaxDim;
	static const unsigned int s_iMinDim;
	static const unsigned int s_iDimStep;

protected:
	bool OnCreate() override;
	void BuildCursor();
	void ClampSelectionCenter();
	void RefreshTrees(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);

private:
	friend struct jpog::test::TerrainSelectionAccess;

	static constexpr unsigned int MAX_OBSTRUCTIONS = 10;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void CreateTexture();
	void RenderMesh();
	void RenderUIMeshes();
	void UnlockUISquareMesh(Toshi::TSysMesh* mesh, unsigned short* indices, int numVertices, int numSquares);

	Toshi::TVector2 m_vCenter;
	Toshi::TVector3 m_vColour;
	unsigned int m_uiWidth;
	unsigned int m_uiHeight;
	float m_fAlpha; // of an animated cursor
	unsigned char m_uiFlags;
	eTerrainSelectTypeEnum m_eType;
	Toshi::TTerrainDecal* m_pDecal; // the cursor
	Toshi::TSysMaterial* m_pMaterial;
	Toshi::TNodeList<jpog::SelectionMesh> m_oFreeMeshes;
	Toshi::TNodeList<jpog::SelectionMesh> m_oUsedMeshes; // in this frame

	// The preview.
	float m_fLeft;
	float m_fTop;
	float m_fRight;
	float m_fBottom;
	float m_fStepX;
	float m_fStepZ;
	float m_fTerrainHeight;
	float m_fSlope;
	bool m_bPreview;
	ASimJPHeightField::TERRAIN_TYPE m_eTerrainType;
	Toshi::TQList<jpog::FootPrint> m_oFootPrints; // by material
	Toshi::TQList<jpog::FootPrint> m_oFreeFootPrints;
	unsigned int m_uiNumObstructions;
	unsigned int m_auiObstructionX[MAX_OBSTRUCTIONS];
	unsigned int m_auiObstructionZ[MAX_OBSTRUCTIONS];
};

JPOG_ASSERT_SIZE(ATerrainSelection, 0x100);

namespace jpog
{

struct SelectionMesh : Toshi::TNodeList<SelectionMesh>::TNode
{
	explicit SelectionMesh(Toshi::TSysMesh* mesh) : pMesh(mesh) {}
	SelectionMesh(const SelectionMesh&) = delete;
	SelectionMesh& operator=(const SelectionMesh&) = delete;
	~SelectionMesh();

	Toshi::TSysMesh* pMesh;
};

struct FootPrint : Toshi::TQList<FootPrint>::TNode
{
	Toshi::TMaterial* pMaterial = nullptr;
	ATerrainSelection::eUIRot eRotation = ATerrainSelection::UIROT_0;
	Toshi::TVector3 vColour;
	float fHalfWidth = 4.0f;
	unsigned short usX = 0;
	unsigned short usZ = 0;
};

} // namespace jpog

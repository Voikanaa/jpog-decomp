#pragma once

#include "common/layout.h"
#include "game/ARoadAddonType.h"
#include "game/ARoadSegment.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

struct AInstanceNode;
class AKinematicsObstructionArray;
class ARoadIntersection;
class AUnitBuilding;
class AVisitorTemptation;
class AVisitorTemptationRef;

namespace Toshi
{
class TGFXFileInstanceObject;
class TLightingNode;
class TTerrainDecal;
} // namespace Toshi

// One of the segments at a point.
class ARoadSegmentRefNode : public Toshi::TNodeList<ARoadSegmentRefNode>::TNode
{
public:
	explicit ARoadSegmentRefNode(ARoadSegment* segment) : m_pSegment(segment) {}

	Toshi::TManagedPtr<ARoadSegment> m_pSegment;
};

// A place on a road (SimJP.exe), in the middle of a cell of the terrain. Segments connect it to its neighbours. Where
// roads meet or have buildings, it is an intersection. A point without segments and buildings deletes itself.
class ARoadPoint : public Toshi::TObject, public Toshi::TNodeList<ARoadPoint>::TNode
{
public:
	struct RoadPosition
	{
		short m_sX; // our names
		short m_sZ;
	};
	enum CONNECTION_FLAGS : int // our names: the directions of the segments and buildings
	{
		CONNECTION_POS_X = 1,
		CONNECTION_POS_X_POS_Z = 2,
		CONNECTION_POS_Z = 4,
		CONNECTION_NEG_X_POS_Z = 8,
		CONNECTION_NEG_X = 0x10,
		CONNECTION_NEG_X_NEG_Z = 0x20,
		CONNECTION_NEG_Z = 0x40,
		CONNECTION_POS_X_NEG_Z = 0x80
	};

	ARoadPoint(int x, int z);
	ARoadPoint(const ARoadPoint&) = delete;
	ARoadPoint& operator=(const ARoadPoint&) = delete;
	~ARoadPoint() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// These two delete the point: always, or only if no building is left.
	void Destroy();
	bool RemoveSegments();
	bool IsValid() const; // false while it is being removed

	Toshi::TVector3 GetPosition3D() const; // at height 0
	Toshi::TVector2 GetPosition2D() const;
	const RoadPosition& GetPosition() const;

	bool AddSegment(ARoadSegment* segment, bool updateAddon); // false if there is one in this direction
	void RemoveSegment(ARoadSegment* segment, bool updateAddon);
	bool IsConnected(ARoadPoint* other) const; // by a segment
	bool DoesConnectionExist(CONNECTION_FLAGS connection);
	int GetNumRoadNeighbours(); // with buildings
	int GetNumSegments() const;
	Toshi::TNodeList<ARoadSegmentRefNode>& GetRoadSegmentList();
	const Toshi::TNodeList<ARoadSegmentRefNode>& GetSegments() const;
	ARoadSegment* GetRandomSegment(const ARoadPoint* except) const;
	// The last segment only if there is no other.
	ARoadSegment* GetRandomNonFullSegment(const ARoadSegment* last, bool onlyDirty) const;
	ARoadSegment* GetOtherSegment(const ARoadSegment& segment) const; // null if there aren't two
	ARoadSegment* GetSegmentForRoadPoint(const ARoadPoint* other) const;

	bool IsIntersection() const;
	ARoadIntersection* GetRoadIntersection() const;
	void AddBuilding(AUnitBuilding* building, bool updateAddon);
	void RemoveBuilding(AUnitBuilding& building);
	bool IsLinkedToBuilding(unsigned int unitID) const;
	int GetNumBuildings() const;
	AKinematicsObstructionArray* GetKinematicsObstructionArray() const;
	void SetToSafariPoint();
	// Attachment buildings leave no space for addons.
	void SetAttachmentBuilding(bool isAttachment);
	bool IsAttachmentBuilding() const;
	bool DoesSatisfyDrive(unsigned char drive) const; // always false

	// What attracts visitors here, only for intersections.
	const AVisitorTemptation* GetTemptation() const; // or null
	void GetDecisionTemptations(AVisitorTemptationRef* const buildings, int& numBuildings,
	                            AVisitorTemptationRef* const roads, int& numRoads) const;
	void SafeDirtyTemptation();
	void SetTemptationChanged();
	bool IsTemptatationChanged(); // the original's spelling
	bool ProcessTemptations();    // always true

	// Rubbish.
	void MakeDirty();
	void MakeClean();
	void StopJustBeingCleaned();
	bool IsDirty() const;
	bool IsClean() const;
	bool HasJustBeenCleaned() const;
	bool ShouldRoadPointBeDirty() const; // random
	static bool TSTDCALL ShouldAnyRoadPointsBeDirty();
	static bool TSTDCALL ShouldAllExistingRoadPointsBeDirty(); // stay dirty

	// The pictures on the ground.
	void BuildDecals();
	void SetSelectionInvalid();
	void SetSelectionNone();

	// The thing next to the road, such as a bin or a lamp.
	void SetAutomaticAddonPiece();                      // a random one, always the same for a place
	void SetAddonPiece(int type, AInstanceNode* model); // the model can be null
	void UpdateAddonPosition();
	void ClearAddonPiece();
	int GetAddonIndex() const; // the type; -1 for none
	ARoadAddonType* GetAddonType();
	Toshi::TGFXFileInstanceObject* GetAddonObject();
	// Chooses the style if it is STYLE_NONE. The offset is in x and z.
	void DetermineAddonPosition(int* const offset, Toshi::TVector3& direction, ARoadAddonType::PositionStyle& style);
	void DetermineCurrentAddonActualPosition(Toshi::TVector3& position, Toshi::TVector3& direction);
	void ConvertOffsetToPosition(const int* const offset, Toshi::TVector3& position);

	// Only the addons that are rendered between these calls have a model.
	static void TSTDCALL StartUpdateRenderPoints();
	void RenderAddon();
	static void TSTDCALL EndUpdateRenderPoints();
	static void TSTDCALL DestroyAllAddonModels();
	void Draw(); // empty in the original

protected:
	ARoadPoint();

private:
	friend class ADemolishState;

	class ARoadAddonNode : public Toshi::TNodeList<ARoadAddonNode>::TNode
	{
	public:
		AInstanceNode* m_pModel = nullptr;
		signed char m_iType = -1;
		signed char m_iFlare = -1; // its lights; -1 for none
	};

	enum : unsigned char // our names
	{
		FLAG_TEMPTATION_CHANGED = 1,
		FLAG_INVALID = 2,
		FLAG_SAFARI_POINT = 4,
		FLAG_DIRTY = 8,
		FLAG_JUST_CLEANED = 0x10,
		FLAG_ATTACHMENT_BUILDING = 0x20,
		FLAG_EXIT_OR_SAFE_DROPPED = 0x80 // attracts less than before
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool GetFlag(unsigned char flag);
	void SetFlag(unsigned char flag);
	void SetFlag(unsigned char flag, bool isSet);
	void ClearFlag(unsigned char flag);
	void ClearTemptationChanged();
	void DeleteAllSegments();
	void RemoveAllBuildings();
	void AddIntersectionIfNeeded(bool force);
	void RemoveIntersectionIfNotNeeded();
	void CheckRemoveCausesEmpty(); // marks the point if it is about to delete itself
	bool RemoveEmptySelf();
	void GetHighestTemptations(AVisitorTemptation& temptation);
	void GetHighestRoadTemptations(AVisitorTemptation& temptation);
	void GetHighestBuildingTemptations(AVisitorTemptation& temptation);
	void MarkNeighboursAsChanged();
	unsigned char GetSegmentDir(ARoadSegment* segment); // CONNECTION_FLAGS
	unsigned char GetBuildingDir(AUnitBuilding* building);
	void CreateAddonPiece(int type, const int* const offset, const Toshi::TVector3& direction, AInstanceNode* model);
	void SetAddonPosition(const int* const offset, const Toshi::TVector3& direction);
	bool IsBinOnRoadPoint() const;
	int GetDistToBin(int limit, const ARoadPoint* from) const; // in segments; TMath::MAXINT if there is none
	void SetLights(Toshi::TLightingNode* models, Toshi::TLightingNode* ground);
	// Not used by the game. Directions are eighths of a turn.
	void GetSegmentDirection(signed char index, Toshi::TVector2& direction);
	void GetSegmentNormal(signed char index, Toshi::TVector2& normal);
	void CreateBisectingPlane(signed char first, signed char second, Toshi::TVector3& plane);

	static const int scm_iBuildingEffectDist;
	static const int scm_iMaxSegments;
	// The addons with a model: those of the last pictures and those of the current ones.
	static int m_iActiveVisibleList;
	static Toshi::TNodeList<ARoadAddonNode> m_aoVisibleAddons[2];
	static Toshi::TNodeList<ARoadAddonNode> m_oFreeNodes; // those without

	Toshi::TNodeList<ARoadSegmentRefNode> m_oSegments;
	RoadPosition m_oPosition;
	ARoadIntersection* m_pIntersection; // or null
	Toshi::TTerrainDecal* m_pRoadDecal; // always null, the sections of the terrain have the roads
	Toshi::TTerrainDecal* m_pSelectionDecal;
	Toshi::TTerrainDecal* m_apOtherDecals[6]; // always null
	ARoadAddonNode* m_pAddon;
	unsigned char m_uiFlags;
	unsigned char m_uiConnections;
};

JPOG_ASSERT_SIZE(ARoadPoint, 0x50);

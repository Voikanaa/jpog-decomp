#pragma once

#include "game/APrimShapes.h"
#include "game/ATransform.h"
#include "game/AWallUnitNode.h"

#include <array>

class AWallManager;

// The shape of all fences for collisions (SimJP.exe): a box for each section.
class APrimWallManagerPlugin : public APrimPlugin
{
public:
	APrimWallManagerPlugin(); // without fences
	explicit APrimWallManagerPlugin(AWallManager* walls);
	APrimWallManagerPlugin(const APrimWallManagerPlugin& other);
	APrimWallManagerPlugin& operator=(const APrimWallManagerPlugin& other) = default;
	~APrimWallManagerPlugin() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void GetBoundingSphere(Toshi::TSphere& sphere) const override; // empty: there is no use for one
	bool FindIntersect(const ATransform* transform, const APrim* other, const ATransform* otherTransform,
	                   APrimIntersectResult* result) const override;
	float FindRayIntersect(const ATransform* transform, const Toshi::TVector3& origin, const Toshi::TVector3& direction,
	                       RayIntersectList& list, float maxDistance, int maxCount) const override;
	// Gives the section too, null if there is none and the result is negative.
	float FindRayIntersect_WallNode(const ATransform* transform, const Toshi::TVector3& origin,
	                                const Toshi::TVector3& direction, RayIntersectList& list, float maxDistance,
	                                int maxCount, AWallUnitNode*& wall) const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int GetWallSize(int type) const;
	void AddPoint(const Toshi::TVector3& point, Toshi::TVector3& min, Toshi::TVector3& max) const;

	static const APrim* sm_cvWallPrim[3];
	static const Toshi::TVector3 sm_cvWallOffset[3];

	std::array<ATransform, WALLDIR_COUNT> m_aRotations; // for each direction
	AWallManager* m_pManager;
};

JPOG_ASSERT_SIZE(APrimWallManagerPlugin, 0x20C);

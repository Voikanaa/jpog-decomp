#pragma once

#include "common/abi.h"
#include "common/layout.h"

class ARoadPoint;
class ARoadSegment;
class AUnitBuilding;

// How strongly a place attracts visitors, for each thing it offers: 0 to 255 (SimJP.exe).
class AVisitorTemptation
{
public:
	enum TYPES : int // our names, after m_szTemptationCodeNames
	{
		TYPE_REST,
		TYPE_WASTE,
		TYPE_FOOD,
		TYPE_DINO_VIOLENT,
		TYPE_DINO_NON_VIOLENT,
		TYPE_DINO_ENVIRONMENTAL,
		TYPE_EXIT,
		TYPE_SAFE,
		TYPE_SHOP,
		TYPE_COUNT
	};

	AVisitorTemptation(); // none
	AVisitorTemptation(const AVisitorTemptation& other);
	AVisitorTemptation& operator=(const AVisitorTemptation& other);

	static unsigned char TSTDCALL GetMaxValue();

	void Clear();
	int GetValue(TYPES type) const;
	void SetValue(TYPES type, int value); // limited to 0 to 255
	void SetValueIfHigher(TYPES type, int value);
	void SetValueIfHigher(TYPES type, float value); // 0 to 1

	// Raises the values to those of a place this far away. Returns whether any has changed.
	bool AddEffect(const AVisitorTemptation& other, int distance, bool ignoreExitAndSafe);
	// Copies the values. Returns whether any has changed, and in the argument whether the exit or safety attracts
	// less than before.
	bool Set(const AVisitorTemptation& other, bool& hasExitOrSafeDropped);
	void DebugPrint() const; // empty in the original

	static const char m_szTemptationCodeNames[TYPE_COUNT][30]; // as in Data/
	static const unsigned char scm_iMaxValue;

private:
	void Assign(const AVisitorTemptation& other);

	static const float scm_fOOMetresPerUnitDroppoff;

	unsigned char m_aValues[TYPE_COUNT];
};

// A temptation and where it is: a building, or a point on a road.
class AVisitorTemptationRef
{
public:
	AVisitorTemptationRef();

	void AssignBuildingTemptation(const AVisitorTemptation* temptation, AUnitBuilding* building);
	void AssignRoadTemptation(const AVisitorTemptation* temptation, ARoadSegment* segment, ARoadPoint* point,
	                          int distance);

	bool IsNullTemptation() const;
	const AVisitorTemptation* GetTemptation() const;
	AUnitBuilding* GetBuilding() const;
	ARoadSegment* GetRoadSegment() const;
	ARoadPoint* GetRoadPoint() const;
	int GetDistance() const; // 1 for buildings

private:
	const AVisitorTemptation* m_pTemptation;
	AUnitBuilding* m_pBuilding;
	ARoadSegment* m_pRoadSegment;
	ARoadPoint* m_pRoadPoint;
	int m_iDistance;
};

static_assert(sizeof(AVisitorTemptation) == 9);
JPOG_ASSERT_SIZE(AVisitorTemptationRef, 0x14);

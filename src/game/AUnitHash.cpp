#include "game/AUnitHash.h"

#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/AUnitManager.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AUnitHash, TObject)

unsigned int AUnitHash::m_uCurrentTimeStamp = 0;

AUnitHash::AUnitHash()
    : m_pCount(nullptr), m_b3D(false), m_uiMax(0), m_afPosition{}, m_fRadius(0.0f), m_bIsFull(false),
      m_pManager(nullptr), m_fWidth(0.0f), m_fDepth(0.0f), m_iColumns(0), m_iRows(0), m_fSquareWidth(0.0f),
      m_fSquareDepth(0.0f), m_fInverseSquareWidth(0.0f), m_fInverseSquareDepth(0.0f), m_aResults{}
{
}

AUnitHash::~AUnitHash() = default;

void AUnitHash::Create(AUnitManager& manager, float width, float depth, int columns, int rows)
{
	m_pManager = &manager;
	m_fWidth = width;
	m_fDepth = depth;
	m_iColumns = columns;
	m_iRows = rows;
	m_fSquareWidth = width / static_cast<float>(columns);
	m_fSquareDepth = depth / static_cast<float>(rows);
	m_fInverseSquareWidth = 1.0f / (width / static_cast<float>(columns));
	m_fInverseSquareDepth = 1.0f / (depth / static_cast<float>(rows));
}

AUnitHashRef* AUnitHash::UnitHash(AUnit& unit, bool)
{
	UnitRelease(unit);

	const TVector3 position = unit.GetSteer().GetPosition();
	const float radius = unit.GetSteer().GetCollisionRadius();
	const int firstColumn = InitHashMapX(-radius + position.x);
	const int lastColumn = InitHashMapX(position.x + radius);
	const int firstRow = InitHashMapY(-radius + position.z);
	const int lastRow = InitHashMapY(position.z + radius);

	AUnitHashRef* chain = nullptr;
	for (int row = firstRow; row <= lastRow; ++row)
	{
		for (int column = firstColumn; column <= lastColumn; ++column)
		{
			AUnitHashRef* ref = CreateHashUnitRef(unit, chain);
			m_aSquares[HashMapX(column)][HashMapY(row)].InsertTail(ref);
			chain = ref;
		}
	}
	unit.SetUnitHashRef(chain);
	return chain;
}

void AUnitHash::UnitRelease(AUnit& unit)
{
	for (AUnitHashRef* ref = unit.GetUnitHashRef(); ref; ref = ref->m_pNext)
	{
		ref->List()->Remove(ref);
		m_oFree.InsertHead(ref);
	}
	unit.SetUnitHashRef(nullptr);
}

AUnitHashRef* AUnitHash::CreateHashUnitRef(AUnit& unit, AUnitHashRef* next)
{
	AUnitHashRef* ref = m_oFree.Begin();
	if (ref != m_oFree.End())
		m_oFree.Remove(ref);
	else
		ref = new AUnitHashRef;
	ref->m_pUnit = &unit;
	ref->m_pNext = next;
	return ref;
}

AProxUnit* AUnitHash::UnitHashCompare(AUnit& unit, unsigned int& count, bool is3D, unsigned int max, Filter filter)
{
	const unsigned int time = UpdateTimeStamp();
	count = 0;
	const TVector3 position = unit.GetSteer().GetPosition();
	const float radius = unit.GetSteer().GetCollisionRadius();
	unit.SetHashTimeStamp(time); // it isn't near itself

	AUnitHashRef* chain = unit.GetUnitHashRef();
	if (!chain || chain->List() == &m_oExceptions)
	{
		UnitHashCompareExplicit(position, radius, count, is3D, max, filter);
		return m_aResults;
	}

	for (AUnitHashRef* ref = m_oExceptions.Begin(); ref != m_oExceptions.End(); ref = ref->Next())
	{
		if ((!filter || filter(ref->m_pUnit)) && !UnitHashCompareUnit(ref->m_pUnit, position, radius, is3D, count, max))
			return m_aResults;
	}
	for (; chain; chain = chain->m_pNext)
	{
		const auto* square = chain->List();
		for (AUnitHashRef* ref = square->Begin(); ref != square->End(); ref = ref->Next())
		{
			if ((!filter || filter(ref->m_pUnit)) &&
			    !UnitHashCompareUnit(ref->m_pUnit, position, radius, is3D, count, max))
				return m_aResults;
		}
	}
	return m_aResults;
}

AProxUnit* AUnitHash::VicinityHashCompare(const TVector3& position, float radius, unsigned int& count, bool is3D,
                                          unsigned int max, bool isExplicit, Filter filter)
{
	UpdateTimeStamp();
	count = 0;
	if (isExplicit)
	{
		UnitHashCompareExplicit(position, radius, count, is3D, max, filter);
		return m_aResults;
	}

	for (AUnitHashRef* ref = m_oExceptions.Begin(); ref != m_oExceptions.End(); ref = ref->Next())
	{
		if ((!filter || filter(ref->m_pUnit)) && !UnitHashCompareUnit(ref->m_pUnit, position, radius, is3D, count, max))
			return m_aResults;
	}
	const int firstColumn = InitHashMapX(-radius + position.x);
	const int lastColumn = InitHashMapX(position.x + radius);
	const int firstRow = InitHashMapY(-radius + position.z);
	const int lastRow = InitHashMapY(position.z + radius);
	for (int row = firstRow; row <= lastRow; ++row)
	{
		for (int column = firstColumn; column <= lastColumn; ++column)
		{
			const auto& square = m_aSquares[HashMapX(column)][HashMapY(row)];
			for (AUnitHashRef* ref = square.Begin(); ref != square.End(); ref = ref->Next())
			{
				if ((!filter || filter(ref->m_pUnit)) &&
				    !UnitHashCompareUnit(ref->m_pUnit, position, radius, is3D, count, max))
					return m_aResults;
			}
		}
	}
	return m_aResults;
}

bool AUnitHash::UnitHashCompareUnit(AUnit* unit, const TVector3& position, float radius, bool is3D, unsigned int& count,
                                    unsigned int max)
{
	if (m_uCurrentTimeStamp == unit->GetHashTimeStamp())
		return true;
	unit->SetHashTimeStamp(m_uCurrentTimeStamp);

	TVector3 unitPosition(0.0f, 0.0f, 0.0f);
	unit->GetSteer().GetPosition(unitPosition);
	const float unitRadius = unit->GetSteer().GetCollisionRadius();
	const float x = -position.x + unitPosition.x;
	const float z = -position.z + unitPosition.z;
	float distance = x * x + z * z;
	if (is3D)
	{
		const float y = -position.y + unitPosition.y;
		distance = x * x + y * y + z * z;
	}
	const float reach = (radius + unitRadius) * (radius + unitRadius);
	if (!(distance < reach))
		return true;

	m_aResults[count].m_pUnit = unit;
	m_aResults[count].m_fReach = -(unitRadius * unitRadius) + reach;
	++count;
	return count != max;
}

void AUnitHash::UnitHashCompareExplicit(const TVector3& position, float radius, unsigned int& count, bool is3D,
                                        unsigned int max, Filter filter)
{
	m_pCount = &count;
	m_b3D = is3D;
	m_uiMax = max;
	m_afPosition[0] = position.x;
	m_afPosition[1] = position.y;
	m_afPosition[2] = position.z;
	m_fRadius = radius;
	m_bIsFull = false;

	const auto& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && (!filter || filter(unit)) &&
		    !UnitHashCompareUnit(unit, position, radius, is3D, count, max))
		{
			m_bIsFull = true;
			return;
		}
	}
}

void AUnitHash::UnitHashCompareExplicitR(Toshi::TTask*)
{
}

JPOG_CONST_RESULT unsigned int AUnitHash::UpdateTimeStamp()
{
	++m_uCurrentTimeStamp;
	if (m_uCurrentTimeStamp == 0)
	{
		m_uCurrentTimeStamp = 1;
		if (m_pManager)
			m_pManager->SetAllUnitTimeStamps(0);
	}
	return m_uCurrentTimeStamp;
}

JPOG_CONST_RESULT unsigned int AUnitHash::GetTimeStamp() const
{
	return m_uCurrentTimeStamp;
}

JPOG_CONST_RESULT int AUnitHash::InitHashMapX(float x) const
{
	const float column = x * m_fInverseSquareWidth;
	return static_cast<int>(column < 0.0f ? -1.0f + column : column);
}

JPOG_CONST_RESULT int AUnitHash::InitHashMapY(float z) const
{
	const float row = z * m_fInverseSquareDepth;
	return static_cast<int>(row < 0.0f ? -1.0f + row : row);
}

JPOG_CONST_RESULT int AUnitHash::HashMapX(int column)
{
	return column & (GRID_SIZE - 1);
}

JPOG_CONST_RESULT int AUnitHash::HashMapY(int row)
{
	return row & (GRID_SIZE - 1);
}

bool AUnitHash::AllUnitsValid(AUnit*)
{
	return true;
}

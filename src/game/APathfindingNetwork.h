#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{
class TVector2;
} // namespace Toshi

class AZone;

// The base class of the networks that units find their way in, such as roads (SimJP.exe).
class APathfindingNetwork : public Toshi::TObject
{
public:
	APathfindingNetwork();
	~APathfindingNetwork() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	APathfindingNetwork(const APathfindingNetwork& other);
	APathfindingNetwork& operator=(const APathfindingNetwork&) = delete;

	virtual void Recompute() = 0;
	virtual void Draw() = 0;
	virtual void StepRecompute() = 0;
	virtual void AddObstacle(Toshi::TVector2* points, int count, bool) = 0;
	virtual void AddObstacle(AZone& zone) = 0;
	virtual void BuildBaseZone() = 0;

	void SetParent(APathfindingNetwork* parent);
	APathfindingNetwork* GetParent();

	static const float PATHFINDING_EPSILON;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	APathfindingNetwork* m_pParent;
};

JPOG_ASSERT_SIZE(APathfindingNetwork, 8);

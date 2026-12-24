#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{
class TCString;
class TVector3;
} // namespace Toshi

class ASaveData;
class AUnit;

// What a unit knows about its surroundings (SimJP.exe); ADinoPerception does it for dinosaurs. How well something is
// available is 0 to 1. The filters return whether the second unit counts.
class APerception : public Toshi::TObject
{
public:
	enum AvailabilityType : int // our names, after those in the scripts
	{
		AVAILABILITY_FRIEND,
		AVAILABILITY_FOOD,
		AVAILABILITY_WATER,
		AVAILABILITY_MATE,
		AVAILABILITY_PLAY,
		AVAILABILITY_COMPETITOR,
		AVAILABILITY_AGGRESSOR,
		AVAILABILITY_TOILET,
		AVAILABILITY_WASTE,
		AVAILABILITY_SATISFACTION,
		AVAILABILITY_LURE,
		AVAILABILITY_COUNT
	};
	using Filter = bool(TSTDCALL*)(const AUnit& self, const AUnit& other, const AUnit* previous, bool& isLast);

	APerception();
	~APerception() override;

	Toshi::TClass& GetClass() const override;

	virtual void ForceRefresh();
	virtual float GetDanger(AvailabilityType type, const AUnit& self, AUnit** other) = 0; // `other` can be null
	virtual float GetTerritoryRating(const AUnit& self) const = 0;
	virtual float GetHighestAvailability(AvailabilityType type, const AUnit& self) = 0;
	// The ids of units; 0 for none.
	virtual unsigned int GetHighestUnitUID(AvailabilityType type, const AUnit& self) = 0;
	virtual unsigned int GetHighestUnitUID(AvailabilityType type, const AUnit& self, Filter filter);
	virtual unsigned int GetHighestUnitUID(const AUnit& self, Filter filter);
	virtual unsigned int GetHighestUnitUID_PosOffset(AvailabilityType type, const AUnit& self,
	                                                 const Toshi::TVector3& position);
	virtual int GetAvailabilityCount(AvailabilityType type);
	virtual bool GetHighestAvailabilityPos(AvailabilityType type, const AUnit& self, Toshi::TVector3& position);
	virtual bool GetClosestWaterHeight(const AUnit& self, Toshi::TVector3& position, float height);
	virtual float GetSpeciesCrowding(const AUnit& self) = 0;
	virtual void AddUnitToPerception(const AUnit& self, const AUnit& other, bool);
	virtual void ExcludeUnitTemporary(const AUnit& self, const AUnit& other);
	virtual int GetUnitCount(const AUnit& self, Filter filter);
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	virtual void PrintDebugData();

	static AvailabilityType TSTDCALL GetAvailabilityTypeFromName(const Toshi::TCString& name); // COUNT if unknown

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const Toshi::TCString m_aAvailabilityNames[AVAILABILITY_COUNT];
};

JPOG_ASSERT_SIZE(APerception, 4);

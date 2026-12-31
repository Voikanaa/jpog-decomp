#pragma once

#include "game/APerception.h"
#include "game/AUnitNNManager.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

// What a dinosaur knows about its surroundings (SimJP.exe): up to 25 units that it can see, the closest water and a
// lure. Looks around again when something that it remembers is out of date.
class ADinoPerception : public APerception
{
	JPOG_DECLARE_GAME_CLASS()

public:
	static constexpr int NUM_UNIT_TYPES = NNPERCEPTION_NONE; // our name

	// Something that the dinosaur has seen.
	struct APUnitAnalysisCacheData : public Toshi::TNodeList<APUnitAnalysisCacheData>::TNode
	{
		unsigned int m_uiUnitUID = 0;
		float m_fDistanceSq = 0.0f;
		NNPERCEPTION_OUTPUTS m_eType = NNPERCEPTION_NONE; // what it is for the dinosaur
		bool m_bCounted = false;                          // in the interest of a visitor (AVisitorInterface)
		float m_fMagnitude = 0.0f;
		float m_fTime = 0.0f; // when it was seen
		float m_fValidity = 0.0f;
	};

	ADinoPerception();
	ADinoPerception(const ADinoPerception&) = delete;
	ADinoPerception& operator=(const ADinoPerception&) = delete;
	~ADinoPerception() override;

	void ForceRefresh() override;
	float GetDanger(AvailabilityType type, const AUnit& self, AUnit** other) override;
	float GetTerritoryRating(const AUnit& self) const override; // always 0
	float GetHighestAvailability(AvailabilityType type, const AUnit& self) override;
	unsigned int GetHighestUnitUID(AvailabilityType type, const AUnit& self) override;
	unsigned int GetHighestUnitUID(AvailabilityType type, const AUnit& self, Filter filter) override;
	unsigned int GetHighestUnitUID(const AUnit& self, Filter filter) override;
	unsigned int GetHighestUnitUID_PosOffset(AvailabilityType type, const AUnit& self,
	                                         const Toshi::TVector3& position) override;
	int GetAvailabilityCount(AvailabilityType type) override;
	bool GetHighestAvailabilityPos(AvailabilityType type, const AUnit& self, Toshi::TVector3& position) override;
	bool GetClosestWaterHeight(const AUnit& self, Toshi::TVector3& position, float height) override;
	float GetSpeciesCrowding(const AUnit& self) override;
	void AddUnitToPerception(const AUnit& self, const AUnit& other, bool isSeen) override;
	void ExcludeUnitTemporary(const AUnit& self, const AUnit& other) override; // does nothing
	int GetUnitCount(const AUnit& self, Filter filter) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PrintDebugData() override; // does nothing

	static void TSTDCALL DeactivateUnitCache(const Toshi::TNodeList<APUnitAnalysisCacheData>& units);

protected:
	// The closest one, or null. If `position` isn't null, the one closest to it.
	const APUnitAnalysisCacheData* GetHighestUnit(AvailabilityType type, const AUnit& self, Filter filter,
	                                              const Toshi::TVector3* position);
	bool IsDetectable(const AUnit& self, const AUnit& other); // if they look at each other
	// Water under `height` (as in the height field), if it isn't null.
	const APUnitAnalysisCacheData* GetClosestWater(const AUnit& self, Filter filter, float* height);
	const APUnitAnalysisCacheData* GetClosestLure(const AUnit& self, Filter filter);

private:
	// The units that the dinosaur has seen. The original doesn't export this class: our names.
	class UnitCache
	{
	public:
		static constexpr int MAX_UNITS = 25;

		UnitCache();
		UnitCache(const UnitCache&) = delete;
		UnitCache& operator=(const UnitCache&) = delete;
		~UnitCache();

		bool Refresh(const AUnit& self, float time); // whether it knows any units
		// `distances` gets how far away the units of each type are; null if the unit has to be added anyway.
		void Add(const AUnit& self, AUnit& unit, float time, float distance, float* distances);
		bool CanAdd(const AUnit& self, const AUnit& unit) const;
		const APUnitAnalysisCacheData* GetClosest(NNPERCEPTION_OUTPUTS type, const AUnit& self, Filter filter);
		const APUnitAnalysisCacheData* GetClosestTo(NNPERCEPTION_OUTPUTS type, const AUnit& self, Filter filter,
		                                            const Toshi::TVector3& position);
		const APUnitAnalysisCacheData* GetClosestOfAnyType(const AUnit& self, Filter filter);
		int Count(const AUnit& self, Filter filter) const;
		float GetSpeciesCrowding(const AUnit& self) const;
		void Serialise(ASaveData& data) const;
		void Deserialise(ASaveData& data);

		void CheckTime(const APUnitAnalysisCacheData& data, float time);
		APUnitAnalysisCacheData* TakeFree(); // moves one to the units; null if there is none

		APUnitAnalysisCacheData m_aData[MAX_UNITS];
		Toshi::TNodeList<APUnitAnalysisCacheData> m_oUnits;
		Toshi::TNodeList<APUnitAnalysisCacheData> m_oFree;
		bool m_bRefresh;
		float m_fTimeStamp; // when a refresh was needed
		int m_aiCounts[NUM_UNIT_TYPES];
	};

	static bool TSTDCALL DefaultCmpFn(const AUnit& self, const AUnit& other, const AUnit* previous, bool& isLast);

	UnitCache m_oCache;
	APUnitAnalysisCacheData m_oWater;
	APUnitAnalysisCacheData m_oLure;
	Toshi::TVector3 m_vWaterPosition;
	float m_fWaterValidity;
};

JPOG_ASSERT_SIZE(ADinoPerception::APUnitAnalysisCacheData, 0x28);
JPOG_ASSERT_SIZE(ADinoPerception, 0x488);

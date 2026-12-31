#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AAccessor.h"
#include "game/AGameController.h"
#include "game/AParkManager.h"
#include "game/AUnitProxy.h"
#include "game/AVisitorTypeInfo.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

class AHeadOfficePerformanceData;
class AParkEntranceComponent;
class ASaveData;
class AUnitBuilding;
class AVisitorInterface;

namespace Toshi
{
class TLString;
}

// The visitors of the park: how many come, what they think, and the rating of the park (SimJP.exe). Also sends the
// hints for new players.
class AParkInfo : public Toshi::TObject
{
public:
	class ParkRatingChangeEvent
	{
	public:
		ParkRatingChangeEvent(int newRating, int oldRating);
		ParkRatingChangeEvent& operator=(const ParkRatingChangeEvent& other);

		int GetOld10Rating();
		int GetNew10Rating();

	private:
		int m_iNewRating;
		int m_iOldRating;
	};

	class HumanFatalityEvent
	{
	public:
		enum HumanType : int // our names
		{
			HUMAN_VISITOR,
			HUMAN_STAFF
		};

		HumanFatalityEvent(const Toshi::TManagedPtr<AUnitProxy>& unit, int moneyCost, HumanType type);
		HumanFatalityEvent(const HumanFatalityEvent& other);
		HumanFatalityEvent& operator=(const HumanFatalityEvent& other);
		~HumanFatalityEvent();

		AUnit* GetUnit(); // null if it doesn't exist anymore
		int GetMoneyCost();
		HumanType GetHumanType();

	private:
		Toshi::TManagedPtr<AUnitProxy> m_pUnit;
		int m_iMoneyCost;
		HumanType m_eHumanType;
	};

	enum MsgTypes : int // our names: what visitors complain about
	{
		MESSAGE_DINO_EXPERIENCE,
		MESSAGE_SATISFACTION,
		MESSAGE_SECURITY,
		MESSAGE_LEFT_SOON,
		MESSAGE_THOUGHT_17, // of the visitor
		MESSAGE_CROWDED,
		MESSAGE_FATALITY
	};
	enum CleanerVisitorLevel : int // our names
	{
		CLEANERS_MANY_TOO_MANY,
		CLEANERS_TOO_MANY,
		CLEANERS_ENOUGH,
		CLEANERS_TOO_FEW,
		CLEANERS_MUCH_TOO_FEW
	};

	AParkInfo();
	~AParkInfo() override;

	Toshi::TClass& GetClass() const override;

	void Create();
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	void TimeUpdate(float time, AParkManager::ParkState parkState); // time since the park opened
	void UpdateParkState(AParkManager::ParkState parkState);
	void UpdateFinancialQuarter(); // at its end
	void UpdateThroughput();       // how many visitors come, and when

	// The park's rating (ESAT, from 0 to 1): what visitors thought of it when they left.
	float GetCurrentESAT() const;
	void ForceSetEsat(float esat);
	void ForceModifyEsat(float change);
	static int TSTDCALL ConvertTo10Rating(float esat); // half stars
	int GetCurrent10Rating() const;
	int GetHighest10Rating() const;
	Toshi::TEmitter<AParkInfo, ParkRatingChangeEvent>& GetParkRatingChangeEmitter();

	// How safe visitors feel, from 0 to 1.
	float GetAverageSec() const;
	void SetAverageSec(float security);
	void ChangeSecurity(float security); // limits it to the range
	float GetAveragePop() const;         // always 0
	float GetParkDensity();              // of the people, from 0 to 1

	void VisitorEnteredPark(AVisitorInterface& visitor);
	void VisitorLeavingPark(AVisitorInterface& visitor, int thought);
	void VisitorChangedThought(int oldThought, int newThought, AVisitorInterface& visitor); // -1 for none
	int GetVisitorPopulation();
	int GetCurrentMaxPopulation();
	void CauseMessage(MsgTypes type);
	Toshi::TEmitter<AParkInfo, HumanFatalityEvent>& GetFatalityEmitter();
	void ToggleCheatNoFatalityCost();
	// So that messages about fatalities don't come too often.
	bool CanHaveVisitorFatalityMailTime(float time);
	void SetVisitorFatalityMailTime(float time);
	// What the next visitor comes to see, depending on what the park is known for.
	AVisitorTypeInfo::VisitorExperienceType GetRandomVisitorExperienceType();
	CleanerVisitorLevel GetCleanerVisitorLevel();

	// Whether the player would earn more from the gate with a fee that is `change` lower or higher.
	bool IsGatePriceTooExpensive(int change);
	bool IsGatePriceTooCheap(int change);

	void AddParkEntrance(AParkEntranceComponent* entrance);
	void RemoveParkEntrance(AParkEntranceComponent* entrance);
	int GetNumParkEntrances();
	bool DoesParkEntranceExist();
	bool IsAnyArrivalOccurring() const;
	float GetNextArrivalTime() const;
	void SetNextArrivalTime(float time);

	// The institute, of which there can only be one.
	void AddJPIBuilding(AUnitBuilding* building);
	void RemoveJPIBuilding();
	AUnitBuilding* GetJPIBuilding();
	bool DoesJPIBuildingExist();
	bool CanBuildType(const Toshi::TCString& type, Toshi::TLString& reason); // the reason why not

	void SetParkOpened(const int& month, const int& year); // for its birthday
	void HaveHadTornado();
	void HaveHadTornadoFatality();
	void HaveHadHerbivoreSlaughter();
	AHeadOfficePerformanceData* GetHeadOfficePerformanceData();
	void ClearPerformanceData();
	void SendVisitorsNow() { m_fNextArrivalTime = 0.0f; } // our name

	// For the GUI.
	AAccessorTable* GetAccessorTable();
	void GetParkEntryFee(PPropertyValue& value);
	void CanModifyParkEntryFee(bool& canDecrease, bool& canIncrease);
	void ModifyParkEntryFee(const PPropertyValue& value); // less than 0 for lower
	void GetParkStatus(PPropertyValue& value);
	void CanModifyParkStatus(bool& canDecrease, bool& canIncrease);
	void ModifyParkStatus(const PPropertyValue& value); // opens or closes the park
	void GetParkPopulation(PPropertyValue& value);
	void GetParkCapacity(PPropertyValue& value);
	void GetParkDensity(PPropertyValue& value);
	void GetBreakoutsTotal(PPropertyValue& value);
	void GetBreakoutsRecent(PPropertyValue& value); // in this quarter
	void GetVisFatalityTotal(PPropertyValue& value);
	void GetVisFatalityRecent(PPropertyValue& value);
	void GetStaffFatalityTotal(PPropertyValue& value);
	void GetStaffFatalityRecent(PPropertyValue& value);
	void GetParkSecurityRating(PPropertyValue& value);
	int GetNumWaitingTasksCleaner();
	int GetNumWaitingTasksRanger();
	void GetTopVisitorThought(int* const indices, int count, PPropertyValue& value);
	int GetVisitorNeutralPopulation();
	int GetVisitorViolentPopulation();
	int GetVisitorNonViolentPopulation();
	int GetVisitorEnvironmentalPopulation();
	void GetVisitorNeutralThoughtDesc(PPropertyValue& value);
	void GetVisitorViolentThoughtDesc(PPropertyValue& value);
	void GetVisitorNonViolentThoughtDesc(PPropertyValue& value);
	void GetVisitorEnvironmentalThoughtDesc(PPropertyValue& value);
	float GetVisitorNeutralSat();
	float GetVisitorViolentSat();
	float GetVisitorNonViolentSat();
	float GetVisitorEnvironmentalSat();
	float GetVisitorNeutralSec();
	float GetVisitorViolentSec();
	float GetVisitorNonViolentSec();
	float GetVisitorEnvironmentalSec();
	float GetVisitorNeutralDExp();
	float GetVisitorViolentDExp();
	float GetVisitorNonViolentDExp();
	float GetVisitorEnvironmentalDExp();

	static bool TSTDCALL OnMovieFinished(AParkInfo* info, AGameController* controller,
	                                     AGameController::MovieFinishedEvent* event);

	static Toshi::TClass m_sClass;

private:
	static constexpr int NUM_VISITOR_TYPES = 4; // our name, as the next ones
	static constexpr int NUM_THOUGHTS = 57;
	static constexpr int NUM_TOP_THOUGHTS = 3;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
	void ChangeESAT(float esat, bool isShown);
	float CalculateThroughput(unsigned int entryFee); // visitors per month
	float CalculateDensity();
	float CalculateParkVDistStaticAnalysisOffset(int type); // always 0
	AParkEntranceComponent* ChooseFreeParkEntrance();
	void NewVisitorArrival(float time);
	void UpdateDensity();
	void UpdateAverageVisitorDrives();
	void UpdateTopVisitorThoughts();
	void UpdateVDistFinalWeights();
	void UpdateMonthStats();
	void SendInitialMail();
	void SendHintMail();
	bool IsVisitorThoughtValidFromIndex(int thought);
	void GetVisitorThoughtFromIndex(int thought, int rank, PPropertyValue& value);

	static const float sm_fFatalityMailPeriod;
	static const int MAX_BUILDING_ENTRANCES_ALLOWED;
	static int sm_cpszEvent[7]; // the park's events for the MsgTypes

	float m_fEsat;
	float m_fDisplayedEsat; // changes later, so that the stars don't flicker
	int m_iVisitorPopulation;
	int m_aiTypePopulation[NUM_VISITOR_TYPES]; // by VisitorExperienceType, like all arrays of this size
	float m_fVisitorThroughput;                // per month
	float m_fAverageSec;
	float m_fAveragePop;
	float m_fHeliLoading; // visitors per helicopter
	float m_fHeliPeriod;
	float m_fNextArrivalTime;
	bool m_bHaveHadArrival;
	float m_fTerrainScore; // never set, except by old saves
	float m_fDensityScore;
	float m_fNextVDistUpdateTime;
	Toshi::TNodeList<AParkEntranceComponent> m_oParkEntrances;
	Toshi::TManagedPtr<AUnitProxy> m_pJPIBuilding;
	AAccessorTable m_oAccessorTable;
	// How likely each type of visitors is. The weights move slowly to the final ones, which change now and then.
	float m_afVDistWeights[NUM_VISITOR_TYPES];
	float m_afVDistWeightsFinal[NUM_VISITOR_TYPES];
	float m_afVDistOffsetAdv[NUM_VISITOR_TYPES]; // never set, except by old saves
	int* m_piThoughtCounts;                      // of the visitors
	int m_aiTopThoughts[NUM_TOP_THOUGHTS];
	int* m_apiTypeThoughtCounts[NUM_VISITOR_TYPES];
	int m_aiTypeTopThought[NUM_VISITOR_TYPES];
	float m_afTypeSatisfaction[NUM_VISITOR_TYPES];
	float m_afTypeSecurity[NUM_VISITOR_TYPES];
	float m_afTypeDinoExperience[NUM_VISITOR_TYPES];
	float m_fNextFossilMarketTime;
	Toshi::TEmitter<AParkInfo, ParkRatingChangeEvent> m_oRatingChangeEmitter;
	Toshi::TEmitter<AParkInfo, HumanFatalityEvent> m_oFatalityEmitter;
	// What has happened already, as it comes only once.
	bool m_bBirthdayEvent;
	bool m_bFatalityEvent;
	bool m_bOneStarEvent;
	bool m_bThreeStarEvent;
	bool m_bFiveStarEvent;
	bool m_bHasFinancialWarning; // never set
	bool m_bInitialMailSent;
	int m_iParkOpenedMonth; // -1 before
	int m_iParkOpenedYear;
	AHeadOfficePerformanceData* m_pPerformanceData;
	// The original connects it to the AGameController, but the callback does nothing.
	Toshi::TListener<AParkInfo, AGameController, AGameController::MovieFinishedEvent> m_oMovieFinishedListener;
	bool m_bCheatNoFatalityCost;
	int m_iCurrent10Rating;
	int m_iHighest10Rating;
	float m_fLastFatalityMailTime;
};

JPOG_ASSERT_SIZE(AParkInfo::ParkRatingChangeEvent, 8);
JPOG_ASSERT_SIZE(AParkInfo::HumanFatalityEvent, 0xC);
JPOG_ASSERT_SIZE(AParkInfo, 0x150);

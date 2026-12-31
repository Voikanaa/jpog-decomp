#pragma once

#include "common/abi.h"
#include "game/ADinoConstants.h"
#include "game/AHQualities.h"
#include "game/AUnitManager.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/math/TVector3.h"

class ASaveData;
class AUnitDinosaur;
class AVisitorInterface;

// Rates what visitors see of the dinosaurs around a building or a vehicle (SimJP.exe), and says what happened last.
class AEnclosureAnalyser : public Toshi::TObject
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AEnclosureAnalyser();
	~AEnclosureAnalyser() override;

	// The minimum is that of the qualities. Gives whether the unit is in the park.
	bool Create(AUnit& owner, float radius, float minQuality);
	bool OnUpdate(float time);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	void SetOwner(AUnit* owner);
	float GetPerceptionRadius();
	void SetPerceptionRadius(float radius);
	void SetPerceptionDirection(const Toshi::TVector3& direction); // only sees what is in front
	void SetOnlyDetectActiveDinos(bool isOnlyActive);              // neither asleep nor sedated
	void FixQualities(bool isFixed);                               // nothing changes them any more

	JPOG_CONST_RESULT unsigned int GetPerceivedDinosaurs() const; // a bit for each species
	const AHQualities& GetCurrentQualities() const;
	float GetExperienceScore(); // of the chosen quality, or the average
	bool DetectedAnyDinosaurs();
	int GetTotalNumDinosaursDetected();
	int GetTotalWorthDinosaursDetected();
	// Of what it sees, for each of the four classes of dinosaurs.
	void GetClassSpeciesCount(int* const counts);
	void GetClassIndividualCount(int* const counts);
	int GetClassIndividualCountSingle(int dinoClass);
	Toshi::TLString GetLastDinosaurEvent();

	// Someone watches for this time.
	void UpdateVisitorExperience(AVisitorInterface& visitor, float time) const;
	// One of the living dinosaurs in a direction, by chance, or null. The angle is around the vertical axis.
	AUnitDinosaur* FindDinosaur(const Toshi::TVector3& direction, float angle, float maxHeightDifference);
	void FindPerceivedUnits(AProxUnit*& units, unsigned int& count); // the living dinosaurs within the radius

	static bool TSTDCALL OnAUnitActionEvent(AEnclosureAnalyser* analyser, AUnitManager* manager,
	                                        AUnitManager::AUnitActionEvent* event);

private:
	enum Flags : int // our names
	{
		FLAG_FIXED = 1,
		FLAG_ONLY_ACTIVE = 2,
		FLAG_DIRECTED = 4
	};

	virtual bool Create(); // false: it needs an owner

	void SetFlag(Flags flag, bool isSet);
	bool GetFlag(Flags flag) const;
	AUnit& GetOwner() const;
	bool IsValidDirection(const Toshi::TVector3& offset) const;
	void ResetEvent(); // our name

	void UpdateDinosaurPerception();
	void UpdateHabitatFinalLevels();
	void GetDefaultEventString(Toshi::TLString& text); // about sick or crowded dinosaurs, else empty

	// From how many species of the same age there are, and from the ground and what stands on it.
	float GetAreaAuthenticity();
	void ScaleAuthenticityForSurroundings(float& authenticity) const;

	float GetActionMagnitude(const AUnitManager::AUnitActionEvent& event, AQualities::QualityTypes type,
	                         float proximity) const;
	float GetProximity(const AUnitManager::AUnitActionEvent& event) const; // unused; 1 is near
	float GetEventUnitSize(const AUnitManager::AUnitActionEvent& event) const;
	float GetVisibility(const AUnitManager::AUnitActionEvent& event) const; // 1

	static int TSTDCALL GetBestDinoScore(unsigned int speciesMask); // the stars of the best species

	static const unsigned int s_ui32Max_UnitsToPerceive;
	static const float s_fPerceiveRefreshDelay;

	static constexpr int NUM_EVENT_VALUES = 2; // our name

	AHQualities m_oQualities;
	Toshi::TManagedPtr<AUnitProxy> m_pOwner;
	float m_fPerceptionRadius = 0.0f;
	unsigned char m_aucClassIndividualCount[ADinoConstants::DINO_CLASS_COUNT] = {};
	float m_fPerceptionRefreshTime = 0.0f; // until it looks again
	float m_fLocalTerrainScore = 0.0f;     // unused
	float m_fMinQualityValue = 0.0f;
	int m_iNameModifier = -1; // unused
	int m_iFlags = 0;
	int m_aiDinoEraCount[ADinoConstants::PERIOD_COUNT] = {}; // species
	Toshi::TVector3 m_vPerceptionDirection = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	int m_iSickCount = 0;
	float m_fCrowding = 0.0f;
	Toshi::TLString m_sEvent;
	Toshi::TLString m_sEventFormat; // for ALocale::FormatTags, with the names of who did it and to whom
	Toshi::TLString m_asEventValues[NUM_EVENT_VALUES];
	int m_iEventParts = 0;     // of a new event: the format and its values
	float m_fEventTime = 0.0f; // how long it stays the last event
	Toshi::TListener<AEnclosureAnalyser, AUnitManager, AUnitManager::AUnitActionEvent> m_oActionListener;
};

JPOG_ASSERT_SIZE(AEnclosureAnalyser, 0x90);

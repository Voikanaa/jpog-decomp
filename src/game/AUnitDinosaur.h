#pragma once

#include "game/AActiveUnit.h"
#include "game/ADinoInfo.h"
#include "game/ADiseaseManager.h"
#include "game/AMessagePopupState.h"
#include "game/ASteerTraits.h"
#include "game/AWeatherManager.h"

// A dinosaur (SimJP.exe): it ages, falls ill, and its needs grow with the time and the weather. The player can give the
// rangers orders for it.
class AUnitDinosaur : public AActiveUnit
{
	friend class ADinoMoveState; // which updates its looks

public:
	enum EDINOAGECATEGORY : int // our names, after the constants below
	{
		AGE_JUVENILE = 2,
		AGE_YOUNG_ADULT,
		AGE_MATURE_ADULT,
		AGE_OLD_ADULT
	};
	enum EDINOWEATHERBIAS : int // our names
	{
		WEATHER_BIAS_DRY,
		WEATHER_BIAS_WET,
		WEATHER_BIAS_NONE
	};
	enum EMUSTERPRIORITY : int;
	enum KillCause : unsigned int // our names, after m_szKillCause
	{
		KILL_CAUSE_NONE,
		KILL_CAUSE_NATURAL,
		KILL_CAUSE_RETIRED,
		KILL_CAUSE_DINO,
		KILL_CAUSE_DISEASE,
		KILL_CAUSE_ELECTRIC,
		KILL_CAUSE_MALNUTRITION,
		KILL_CAUSE_DISASTER,
		KILL_CAUSE_STRESS,
		KILL_CAUSE_COUNT
	};

	AUnitDinosaur();
	~AUnitDinosaur() override;

	Toshi::TClass& GetClass() const override;
	AUnitOrders* GetOrders() override;
	AGameDialog* GetDialog() const override;
	void GetStats(Statistic* statistics, float* values, unsigned int* flags, int count) const override;
	void GetStatsEx(Statistic* statistics, float* values, unsigned int* flags, int count) const override;
	bool ShowDetailsIfInfoState() override;
	const ASteerTraits* GetUnitSteerTraits() override; // its own ones
	void SetSize(float size) override;
	void SetSizeDeltaIncr(float delta, float max) override;
	void SetSizeDeltaDecr(float delta, float min) override;
	float GetKillExpScore() const override;
	int GetTraitIndex(const Toshi::TCString& name) override;
	int GetNumTraits() const override;
	bool DoesHaveUnitCountIdentifier() override;
	void SetUnitCountIdentifier(unsigned int identifier) override;
	unsigned int GetUnitCountIdentifier() override;
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override; // kills it if the amount is negative
	void HealUnit(float amount, UnitHealType type, AUnit* healer) override;   // fully if it is negative
	float GetMusterRange() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	bool MakeSick(unsigned int disease, float severity) override;
	bool IsSick() const override;
	bool UpdateSickness(float time) override;
	bool OnCreate() override;
	void OnDestroy() override;
	void BloodCallback(const AAnimBreakpoint* breakpoint) override;
	const Toshi::TSphere& GetBoundingSphere() const override;
	bool WantKilledEvent() const override;
	// The first cause stays. Overloads in the order of AActiveUnit.
	bool SetKillCause(unsigned int cause) override;
	bool SetKillCause(const Toshi::TCString& cause) override;
	bool IsEnraged() const override;
	void SetStuckFlag(bool isStuck) override;
	AParam AddKillExperience(const AParams& params) override;
	AParam SetMusterSteering(const AParams& params) override;
	AParam HasTickInfestation(const AParams& params) override;
	AParam HasBumbleFoot(const AParams& params) override;

	virtual void SubdueDino(float amount);
	virtual void HealDino(float share); // of its full health
	virtual void Vaccinate(unsigned int disease);
	virtual int GetKillCount() const;
	virtual bool GetStuckFlag() const;

	unsigned int GetKillCause() const;
	const AGeneticMod& GetDNAMod() const;
	int GetDinoIndex(); // in the ADinoList

	static AUnitOrders* TSTDCALL StaticGetOrders();
	void MusterUnit(const Toshi::TVector3& position, const AUnit& unit, EMUSTERPRIORITY priority);

	bool ExecuteOrder_Move();
	bool IsOrderAllowed_Subdue();
	bool ExecuteOrder_Subdue();
	bool IsOrderAllowed_Retire();
	bool ExecuteOrder_Retire();
	bool IsOrderAllowed_Analyse();
	bool IsOrderAllowed_Heal();
	bool ExecuteOrder_Heal();
	bool IsOrderAllowed_Vaccinate();
	bool ExecuteOrder_Vaccinate();
	bool IsOrderAllowed_Serum();
	bool IsOrderAllowed_LethalGene();
	bool ExecuteOrder_SpeciesInfo();

	bool IsVaccinated(DISEASE_TYPES disease) const;
	static int TSTDCALL GetNumSickDinosaurs(); // alive

	// What the dialogs show.
	void GetUserNameA(PPropertyValue& value); // "Triceratops #2"
	void GetSpeciesEra(PPropertyValue& value);
	void GetActivity(PPropertyValue& value);
	void GetHealth(PPropertyValue& value);
	void GetDiseaseName(PPropertyValue& value); // or what it died of

	static void TSTDCALL SetWeatherBias(AWeatherManager::WEATHERTYPE weather); // how the weather changes the needs
	bool AddKillExpScore(int kills, float score, bool isShown);
	void ClearComatose();
	bool IsComatose() const;
	void EnableShadow(bool isEnabled);

	static bool TSTDCALL MatchIsLiveDinosaur(AUnit* unit);
	static bool TSTDCALL MatchIsLiveHerbivoreDinosaur(AUnit* unit);
	static bool TSTDCALL MatchIsLiveCarnivoreDinosaur(AUnit* unit);
	static bool TSTDCALL MatchIsLiveSickDinosaur(AUnit* unit);
	static bool TSTDCALL MatchIsLiveSickHerbivoreDinosaur(AUnit* unit);
	static bool TSTDCALL MatchIsLiveSickCarnivoreDinosaur(AUnit* unit);
	static bool TSTDCALL MatchIsLiveEnragedDinosaur(AUnit* unit);
	static bool TSTDCALL MatchIsLiveEnragedHerbivoreDinosaur(AUnit* unit);
	static bool TSTDCALL MatchIsLiveEnragedCarnivoreDinosaur(AUnit* unit);
	static void TSTDCALL ToggleDinoDebugDialogs();
	static bool TSTDCALL MatchIsDinosaur(AUnit* unit);

	bool SetHealthFlash(); // its health flashes in the dialogs
	bool DecreaseRampageTime(float time);
	float GetRampageTime();
	bool SetMaxRampageTime(float time);
	bool SetRampageTime(float time);
	const char* GetKillCauseString(unsigned int cause);

	void GetExperience(PPropertyValue& value);
	void GetDNA(PPropertyValue& value);
	void GetLifespan(PPropertyValue& value);
	void GetAge(PPropertyValue& value);
	void GetSpeciesRating(PPropertyValue& value);
	void GetSpeciesName(PPropertyValue& value);

	unsigned int GetCurrentSerum() const;
	void UseSerum(unsigned int serum);
	bool HasLethalGene() const;
	float GetVaccinationEndTime(DISEASE_TYPES disease) const;
	unsigned int GetDisease() const;

	bool IsOrderAllowed_SpeciesInfo();
	bool ExecuteOrder_LethalGene();
	bool ExecuteOrder_Monitor();
	bool IsOrderAllowed_Monitor();
	bool ExecuteOrder_Serum();
	bool ExecuteOrder_Analyse();
	bool IsOrderAllowed_Move();

	void SetTreeUpdateNeeded(bool isNeeded);
	bool IsTreeUpdateQueued();
	void SetSurroungTreeMag(float magnitude); // how much forest there is around it
	float GetSpeciesCrowding() const;
	void MakeStressed();
	bool IsCarnivore() const;
	float GetLifespan();           // seconds
	bool IsProperDinosaur() const; // not one of the small animals
	const ADinoInfo* GetDinoInfo() const;
	float GetAgeInYears() const;
	float GetDinosaurSize() const;

	static Toshi::TClass m_sClass;

protected:
	void Imp_UpdateControl(float time) override;
	void Imp_UpdateAesthetics(float time) override;
	Toshi::TLString Imp_GetScreenName() const override;
	AAccessorTable* GetAccessorTable() override;
	Toshi::TClass& GetSteerClass() const override;
	void SetAnimBreakpoints() override; // none
	void SetMass(float mass) override;
	void SetRadius(float radius) override;
	virtual void UpdateUnitVariables(float time);
	virtual void UpdateAge(float time);
	virtual void SetAgeCategory();
	virtual void UpdateDinoSize(); // these two do nothing
	virtual void OnAgeChange(EDINOAGECATEGORY from, EDINOAGECATEGORY to);

	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	static void TSTDCALL InsertOrders();
	static bool TSTDCALL OnRetireConfirmMsgBoxHandler(AUnitDinosaur* dinosaur, AMessagePopupState* popup,
	                                                  AMessagePopupState::ResponseEvent* event);

	static AUnitOrders* ms_poUnitOrders;

private:
	enum DinoFlag : unsigned char // our names
	{
		DINO_LETHAL_GENE_AVAILABLE = 0x1,
		DINO_COUNTED = 0x2, // in the park's statistics, while it is alive
		DINO_KILLED_BY_UNIT = 0x4,
		DINO_LETHAL_GENE_USED = 0x8,
		DINO_TREE_UPDATE_QUEUED = 0x10,
		DINO_STUCK = 0x20
	};
	using PopupListener = Toshi::TListener<AUnitDinosaur, AMessagePopupState, AMessagePopupState::ResponseEvent>;

	void SetDNAModData(bool isNew); // takes the genes of the species if it is new
	float GetGeneRatio(float value, float base, float scale, float down, float up);
	void SetNaturalKillCause();
	void ShowVaccinationDialog();
	void ShowRetireDialog();
	static bool TSTDCALL OnVaccinationMsgBoxHandler(AUnitDinosaur* dinosaur, AMessagePopupState* popup,
	                                                AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnBadWeatherMsgBoxHandler_Retire(AUnitDinosaur* dinosaur, AMessagePopupState* popup,
	                                                      AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnBadWeatherMsgBoxHandler_Vaccinate(AUnitDinosaur* dinosaur, AMessagePopupState* popup,
	                                                         AMessagePopupState::ResponseEvent* event);

	bool HasDinoFlag(DinoFlag flag) const { return (m_uiDinoFlags & flag) != 0; } // our names
	void SetDinoFlag(DinoFlag flag, bool isSet)
	{
		m_uiDinoFlags = static_cast<unsigned char>(isSet ? m_uiDinoFlags | flag : m_uiDinoFlags & ~flag);
	}
	bool IsHuntNeedLow() const;             // our name
	void RemoveFromStatistics();            // our name
	const float* GetDriveModifiers() const; // our name; for the weather

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const unsigned int m_auKillCauseIDs[KILL_CAUSE_COUNT]; // texts
	static const char* m_szKillCause[KILL_CAUSE_COUNT];
	static bool m_bDinoDebugDialogs;
	static const float ms_fFixedStartingAge;
	static const float ms_fInitialSizeRatio;
	static const float ms_fJuvenileAge; // years
	static const float ms_fYoungAdultAge;
	static const float ms_fMatureAdultAge;
	static EDINOWEATHERBIAS sm_eWeatherBias;
	static float sm_fDriveModifers[2][3][VAR_COUNT]; // of herbivores and carnivores, by the weather
	static float sm_fTreeNeedRates[2][3];            // of small and large herbivores
	static AAccessorTable sm_oAccessorTable;

	float m_fMaxSize;
	signed char m_iDNALevel;
	int m_iDinoIndex;
	unsigned int m_uiCountIdentifier;
	EDINOAGECATEGORY m_eAgeCategory;
	float m_fWalkSpeed;
	float m_fRunSpeed;
	unsigned char m_uiDinoFlags;
	unsigned int m_uiDisease;
	float m_fSeverity;
	float m_afVaccineEndTimes[DISEASE_COUNT]; // -1 is for ever
	float m_fExpScore;
	int m_iKills;
	unsigned int m_uiKillCause;
	int m_iMusterPriority;
	float m_fHealthFlashTime;
	float m_fHealAmount; // in this update
	unsigned int m_uiSerum;
	float m_fSerumEndTime;
	float m_fRampageTime;
	float m_fInvMaxRampageTime;
	AGeneticMod m_oDNAMod;
	ASteerTraits m_oSteerTraits;
	unsigned char m_uiTreeMagnitude;
	PopupListener m_oVaccinationListener;
	PopupListener m_oRetireListener;
	PopupListener m_oBadWeatherVaccinateListener;
	PopupListener m_oBadWeatherRetireListener;
};

JPOG_ASSERT_SIZE(AUnitDinosaur, 0x304);

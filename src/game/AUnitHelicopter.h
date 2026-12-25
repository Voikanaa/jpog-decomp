#pragma once

#include "game/AUnitStaff.h"
#include "game/AWeatherManager.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

class AHelicopterSteer;
class ALensFlareLocatorParticles;

// A helicopter (SimJP.exe): its fuel, passengers, sounds and lights, and how its model tilts and sways in the wind.
// AHelicopterSteer flies it.
class AUnitHelicopter : public AUnitStaff
{
public:
	AUnitHelicopter();
	AUnitHelicopter(const AUnitHelicopter&) = delete;
	AUnitHelicopter& operator=(const AUnitHelicopter&) = delete;
	~AUnitHelicopter() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void GetStats(Statistic* statistics, float* values, unsigned int* count, int max) const override; // the fuel
	void InitialiseUnit(const Toshi::TVector3& position, const Toshi::TVector3& facing) override;
	bool IsUnitDead() const override; // never
	float GetMusterRange() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void SetRender(bool isOn) override;
	void CmdLand(const AUnitBuilding& building) override;

	virtual bool AssignTask(const AServiceTarget* target); // null if there is nothing to do
	virtual void CmdUserControlled();
	virtual void CmdIslandArrival(float time); // hidden until then
	// See AHelicopterSteer for these.
	virtual void CmdFlyTo(AUnit& target, float distance, float angle);
	virtual void CmdFlyTo(AUnit& target, float distance);
	virtual void CmdFlyTo(const Toshi::TVector3& target, float distance, float angle);
	virtual void CmdFlyTo(const Toshi::TVector3& target, float distance);
	virtual void CmdFlyToStrafe(AUnit& target, float distance, float angle, float minDistance, float maxDistance);
	virtual void CmdFlyAway(const Toshi::TVector3& target); // the target isn't used
	virtual void CmdHover();
	virtual void SetInCopterView(bool isOn); // the player looks out of it
	virtual void ShowPlayerCost(int cost);
	virtual bool AddPassenger(const Toshi::TManagedPtr<AUnitProxy>& unit); // false if it is full
	virtual void RemovePassenger(const Toshi::TManagedPtr<AUnitProxy>& unit);
	virtual void UpdatePassengers() const; // they move with it

	bool HasArrivedAtIsland() const;
	void GetFlyingCoordinate(Toshi::TVector3& position); // sets its height
	bool IsFuelUsedUp() const;
	bool IsInfiniteFuel() const;
	float GetFuelRemaining() const;
	float GetFuelTankSize() const;
	void SetFuelTankSize(float size); // without a limit if it is negative
	void SetDefaultFuelTankSize();
	const Toshi::TManagedPtr<AUnitProxy>& GetPassenger(int index) const;
	int GetPassengerCount() const;
	int GetMaxPassengerCount() const;

protected:
	bool OnCreate() override;
	void OnDestroy() override;
	void Imp_UpdateControl(float time) override;
	void Imp_UpdateAesthetics(float time) override;
	Toshi::TClass& GetSteerClass() const override;
	virtual void ArrivalNotification();
	virtual bool OnWeatherChanged(AWeatherManager* weather, AWeatherManager::AWeatherChangedEvent* event);

	AHelicopterSteer& GetCopterSteer();
	void DestroyAllPassengers(); // they leave the park
	void UpdateVisuals(float time);
	float RefillTank(float amount); // all of it if it is negative. Returns how much it took.
	void UpdateWeatherFeatures();
	float GetTerrainHeight(const Toshi::TVector3& position) const;

	bool m_bInfiniteFuel;
	float m_fDefaultFuelTankSize;
	float m_fFuelTankSize; // in seconds of flight
	Toshi::TArray<Toshi::TManagedPtr<AUnitProxy>> m_aPassengers;
	int m_iMaxPassengers;
	bool m_bInCopterView;
	bool m_bFlyAway;
	int m_iOutsideSound; // channels, or -1
	int m_iInsideSound;
	Toshi::TVector3 m_vRotorOffset; // from the rotor to the middle of the model
	float m_fRotorDistance;
	Toshi::TVector2 m_vNoisePosition; // in the noise that makes it sway
	Toshi::TVector2 m_vNoiseSpeed;
	Toshi::TVector2 m_vSwaySize; // to the sides (an angle) and up
	Toshi::TVector2 m_vSway;
	float m_fFuelRemaining;
	int m_iUnusedE0;
	ALensFlareLocatorParticles* m_pLensFlares; // in the rain
	float m_fTimeUntilArrival;
	bool m_bArrived;
	bool m_bHotWeather;
	Toshi::TListener<AUnitHelicopter, AWeatherManager, AWeatherManager::AWeatherChangedEvent> m_oWeatherListener;

private:
	float GetFuelRatio() const;
	static bool TSTDCALL OnWeatherChangedHandler(AUnitHelicopter* helicopter, AWeatherManager* weather,
	                                             AWeatherManager::AWeatherChangedEvent* event);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const Toshi::TCString m_scoRotorLocatorName;
};

JPOG_ASSERT_SIZE(AUnitHelicopter, 0x104);

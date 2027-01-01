#pragma once

// The buildings of Units.dll that it doesn't export. Most only give their type a name; the components from the type's
// file do the rest.

#include "game/AUnitBuilding.h"
#include "game/DeclareClass.h"

class AUnitHelicopterCommon;

namespace jpog
{

// Keeps dinosaurs away.
class AUnitAvoidBeacon : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	float GetMusterRange() override;
};

class AUnitCarnFoodDisp : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()
};

class AUnitDinoLure : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool IsCarnivoreLure() override { return m_eLureType == LURE_CARNIVORES; }
	bool IsHerbivoreLure() override { return m_eLureType == LURE_HERBIVORES; }
	void SetLureType(LureType type) override { m_eLureType = type; }

private:
	LureType m_eLureType = LURE_NONE;
};

class AUnitHerbFoodDisp : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()
};

class AUnitKiosk : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool AreVisitorsAllowed() override { return true; }
};

class AUnitMaintenanceDepot : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()
};

class AUnitPicnicArea : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()
};

// Has a helicopter with the rangers.
class AUnitRangerDepot : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitRangerDepot();

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

protected:
	bool OnCreate() override;
	AAccessorTable* GetAccessorTable() override;
	void OnDamagedStopWorkingStateChanged(bool isWorking) override;

private:
	AUnitHelicopterCommon& GetHelicopter();

	// Values for the research and the dialog (our names). The upgrades apply to all rangers.
	void SetHeavyDutyBattery(const PPropertyValue& value);
	void SetGyroStabiliser(const PPropertyValue& value);
	void SetRetire(const PPropertyValue& value);
	void SetLethalGene(const PPropertyValue& value); // does nothing
	void GetTask(PPropertyValue& value);
	void GetComment(PPropertyValue& value);
	void CanViewVaccines(bool& canDecrease, bool& canIncrease);
	void ViewVaccines(const PPropertyValue& value);

	static AAccessorTable sm_oAccessorTable;
};

class AUnitSafariDepot : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitOrders* GetOrders() override;
	bool Deserialise(ASaveData& data) override;
	// As the component wants for the visitors.
	bool HasPostCreatedGameState() override;
	void SwitchToPostCreatedGameState() override;

protected:
	bool OnCreate() override;

private:
	static AUnitOrders* ms_poOrders;
};

class AUnitSecurityCamera : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	void SetLightingNode(Toshi::TLightingNode* node) override; // also of the camera on it
};

class AUnitToilet : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool AreVisitorsAllowed() override { return true; }
};

class AUnitTurret : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	void SetLightingNode(Toshi::TLightingNode* node) override; // also of the gun on it
};

class AUnitViewingPlatform : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool AreVisitorsAllowed() override { return true; }
};

class AUnitViewingVent : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitOrders* GetOrders() override;

private:
	static AUnitOrders* ms_poOrders;
};

class AUnitWelcomeCentre : public AUnitBuilding
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool AreVisitorsAllowed() override { return true; }
};

} // namespace jpog

#pragma once

#include "game/AMessagePopupState.h"
#include "game/AUnit.h"
#include "game/AWallManager.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

namespace jpog
{

// A section or a post of a fence (Units.dll). The wall manager has what it needs to know of the fences; the unit is
// what the player selects and dinosaurs attack. Its type's name says which one: the first letter is a 'w' for some
// sections and the third one the size, from 1 to 3.
class AUnitWall : public AUnit
{
	JPOG_DECLARE_GAME_CLASS()

public:
	~AUnitWall() override;

	AUnitOrders* GetOrders() override;
	void SetSimLOD(AUnitLOD) override {}
	AUnitLOD GetSimLOD() const override { return static_cast<AUnitLOD>(0); }
	unsigned char GetCurrentDrive() const override { return 0; }
	bool DoesSatisfyDrive(unsigned char) const override { return false; }
	bool DoesSatisfyAnyDrives(unsigned char) const override { return false; }
	void SetUnitHashRef(AUnitHashRef*) override {}
	void SetHashTimeStamp(unsigned int) override {}
	JPOG_CONST_RESULT unsigned int GetHashTimeStamp() const override { return 0; }
	AUnitHashRef* GetUnitHashRef() const override { return nullptr; }
	AUnitNNPerception* GetNNPerception() const override { return nullptr; }
	bool IsHashExclude() const override { return true; }
	AUnitHashException SetHashException(AUnitHashException) override { return static_cast<AUnitHashException>(0); }
	bool IsHashException() const override { return true; }
	bool LoadUnitVariables() override;
	// Its only variable is the health, whatever the index.
	JPOG_CONST_RESULT float GetVar(unsigned int) const override { return m_fHealth; }
	void SetVar(unsigned int, float value) override { m_fHealth = value; }
	float GetTrait(unsigned int index) const override; // from the type
	bool IsUnitDead() const override { return false; }
	bool IsSerialiseable() override { return false; }
	bool Serialise(ASaveData&) override { return true; }
	bool Deserialise(ASaveData&) override { return true; }
	void BreakWall(const Toshi::TVector3& position, const Toshi::TVector3& direction) override;

	bool IsOrderAllowed_TestFence();
	bool ExecuteOrder_TestFence(); // shows the weakest section of the fence
	bool IsOrderAllowed_Maintenance();
	bool ExecuteOrder_Maintenance();
	bool IsOrderAllowed_Upgrade();
	bool ExecuteOrder_Upgrade();

protected:
	bool OnCreate() override;
	void Imp_UpdateControl(float) override {}
	bool Imp_UpdateMovement(float) override { return true; }
	void Imp_UpdateAesthetics(float) override {}
	void DeleteComponents() override {}

	virtual bool MoveTo(const Toshi::TVector3& position); // our name

private:
	using ResponseEvent = AMessagePopupState::ResponseEvent;
	static bool TSTDCALL OnUpgradeResponse(AUnitWall* wall, AMessagePopupState* popup, ResponseEvent* event);
	static bool TSTDCALL OnMaintenanceResponse(AUnitWall* wall, AMessagePopupState* popup, ResponseEvent* event);
	static bool TSTDCALL OnGapResponse(AUnitWall* wall, AMessagePopupState* popup, ResponseEvent* event);

	AWallUnitNode* GetPostAhead(); // of a section
	AWallUnitNode* GetPost();
	AWallManager::WALLSIZE GetSize() const;
	bool MustUpgradeToLargest() const;

	static AUnitOrders* ms_poOrders;
	static Toshi::TListener<AUnitWall, AMessagePopupState, ResponseEvent> ms_oPopupListener;

	bool m_bIsBroken = false;
	float m_fHealth = 0.0f; // the original leaves it undefined
};

} // namespace jpog

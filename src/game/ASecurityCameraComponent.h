#pragma once

#include "common/layout.h"
#include "game/AAccessor.h"
#include "game/AUnitComponent.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

class ALocator;
class AUnitBuilding;
class AUnitDinosaur;
class AVisibleUnit;
class PPropertyValue;

// A camera on a building that looks around, follows people and reports dinosaurs (SimJP.exe). Its model is a unit of
// its own.
class ASecurityCameraComponent : public AUnitComponent
{
public:
	enum DinoState : int // our names
	{
		DINO_ENRAGED,
		DINO_SICK,
		DINO_ANY_STATE
	};
	enum DinoType : int // our names
	{
		DINO_CARNIVORE,
		DINO_HERBIVORE,
		DINO_ANY_TYPE
	};

	ASecurityCameraComponent();
	~ASecurityCameraComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	void OnPostCreate() override;
	AAccessorTable* GetAccessorTable() override;
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();

	// False if it is too far away, or the last message is too new.
	virtual bool AlertBreakout(const Toshi::TVector2& position, const Toshi::TManagedPtr<AUnitProxy>& unit);

	// For the accessors: whether it sends messages, and the view of the camera.
	virtual void GetBreakoutDetectedState(PPropertyValue& value);
	virtual void CanChangeBreakoutDetectedState(bool& canDecrease, bool& canIncrease);
	virtual void ModifyBreakoutDetectedState(const PPropertyValue& value);
	virtual void CanViewCameraVision(bool& canDecrease, bool& canIncrease);
	virtual void ViewCameraVision(const PPropertyValue& value);
	virtual void GetDinoEnragedState(PPropertyValue& value);
	virtual void CanChangeDinoEnragedState(bool& canDecrease, bool& canIncrease);
	virtual void ModifyDinoEnragedState(const PPropertyValue& value);

	Toshi::TVector2 CameraFacingRelativeToLocatorFacing();
	const Toshi::TVector2& CameraFacing();
	AVisibleUnit* GetCameraUnit();
	void ShowCameraAttachment();
	void HideCameraAttachment();
	void ForceFacingUpdate(bool isForced); // also while it isn't drawn
	void SetMaxCameraRange(const float& angle);

protected:
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	void Imp_UpdateControl(float time) override;

	// Someone that it can see: a dinosaur, else a vehicle, else a visitor.
	virtual AUnit* FindVisitorInArea();
	virtual Toshi::TVector3 GetRandomLookAtTarget();
	// The first dinosaur that it sees. Without the filter `state` only tells which state that has.
	virtual AUnitDinosaur* ScanForSickOrEnragedDino(DinoState& state, DinoType type, bool isFiltered,
	                                                bool isSightChecked);
	virtual void LookAtTarget(const Toshi::TVector3& target);
	virtual void SetFollowTarget(AUnit* unit);
	virtual void UpdateLookAt(float time);
	virtual void UpdateVisitorSecurity(); // makes visitors feel safe, and has lost ones rescued
	virtual void CreateCameraObject();

	AUnitBuilding* GetOwnerBuilding();
	void ResetMinMailTimeElapsed_Breakout();
	bool HasMinMailTimeElapsed_Breakout();
	void ResetMinMailTimeElapsed();
	bool HasMinMailTimeElapsed();

	static float m_fCameraTurnRate;
	static float m_fCameraGoalTolerance;
	static float m_fDinoScanDelta;
	static float m_fVisitorSecurityDelta;
	static float m_fVisitorSecurityOffset;
	static AAccessorTable sm_oAccessorTable;

	enum TriggerState : int // our names
	{
		TRIGGER_OFF,
		TRIGGER_ON
	};
	enum LookState : int // our names
	{
		LOOK_FOLLOW,
		LOOK_TURN,
		LOOK_WAIT
	};

	TriggerState m_eTriggerOnEnragedDino;
	TriggerState m_eTriggerOnBreakoutDetected;
	int m_iCameraLookState;
	float m_fVisionRangeSquared;
	float m_fVisionRange;
	float m_fDSinceLastRandomLook;
	Toshi::TVector3 m_vDesiredFacing3D;
	Toshi::TVector2 m_vDesiredFacing;
	Toshi::TVector2 m_vCurrentFacing;
	Toshi::TVector3 m_vTarget;
	Toshi::TVector3 m_vLocatorFacing;
	float m_fYaw;
	float m_fPitch;
	float m_fDLastDinoSearch;
	float m_fDLastMailPost;
	float m_fDLastBreakoutMailPost;
	float m_fMailInterval;
	float m_fDLastVisitorSecurity;
	ALocator* m_pLocator; // where the camera is on the building
	Toshi::TManagedPtr<AUnitProxy> m_pCameraUnit;
	Toshi::TManagedPtr<AUnitProxy> m_pFollowedUnit;
	float m_fMaxTurnAngle; // to each side; 0 for all around
	float m_fFollowTargetRange;
	int m_i8C;
	bool m_bIsFacingForced;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ASecurityCameraComponent, 0x94);

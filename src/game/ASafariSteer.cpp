#include "game/ASafariSteer.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ADefaultState.h"
#include "game/AGeom.h"
#include "game/AGeomResults.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APhotoAlbum.h"
#include "game/APrimShapes.h"
#include "game/ARootStateController.h"
#include "game/ASafariNetwork.h"
#include "game/ASafariPoint.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteerTraits.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/AUnitVehicle.h"
#include "game/AVibrationManager.h"
#include "game/AVisitorInterface.h"
#include "game/AWallManager.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/Truncation.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector2;
using Toshi::TVector3;
using Toshi::TVector4;

using Types = AConstantTypes;

// ?m_sClass@ASafariSteer@@2VTClass@Toshi@@A
JPOG_DEFINE_CLASS_WITH_VERSION(ASafariSteer, ASteer, 0x10002)

float ASafariSteer::m_fWheelTurnRate = 0.9f;
float ASafariSteer::m_fHashRadius = 20.0f;
float ASafariSteer::m_fDockingDistanceSq = 200.0f;
float ASafariSteer::sm_fImpassableMountainHeight = -3.0f;
float ASafariSteer::sm_fImpassableWaterDepth = 1.2f;
float ASafariSteer::sm_fStopAndWaitTime = 4.0f;
float ASafariSteer::sm_fMinimumHornWaitTime = 3.0f;
float ASafariSteer::sm_fMinimumHornWaitTimeTolerance = 2.0f;
float ASafariSteer::m_fFuelDrainRate_AmpPerSecond = 0.7f;
float ASafariSteer::m_fFuelIdleDecay = 0.2f;
float ASafariSteer::sm_fMinDockingAngle = TMath::HALF_PI / 4.0f;
float ASafariSteer::m_fDirectionTolerance = TMath::PI / 8.0f;
float ASafariSteer::m_fDinoFOVTolerance = TMath::PI / 4.0f;
float ASafariSteer::m_fVisitorFOVTolerance = TMath::PI / 8.0f;

namespace
{

constexpr float GEAR_RATIOS[] = {0.1f, 0.2f, 0.4f, 0.7f};

} // namespace

const float* const ASafariSteer::sm_afGearRatios = GEAR_RATIOS;
const float ASafariSteer::sm_fGarageDoorOpenTime = 2.0f;
const float ASafariSteer::m_fRPM_AUTOSTEER_SOUNDPITCH_MODIFIER = 0.6f;
const float ASafariSteer::m_fRPM_MANUALSTEER_SOUNDPITCH_MODIFIER = 1.8f;

namespace
{

constexpr int SOUND_CRASH = 0x2C4;
constexpr int EVENT_USER_CONTROL = 0x89;
constexpr int HURT_ACCIDENT = 0;
constexpr int HURT_BY_CAR = 10;

constexpr float MAX_UPDATE = 0.1f;
constexpr float MAX_STEP = 0.02f;
constexpr float MIN_STEP = 0.0001f;

constexpr float CLOSE_DISTANCE_SQ = 64.0f;
constexpr float SLOW_SPEED = 4.0f;

constexpr float GARAGE_WIDTH = 6.0f;
constexpr float GARAGE_LENGTH = 12.0f;
constexpr float GARAGE_WALL = 2.3f;

float Constant(AConstantTypes::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

float GetFrameTime()
{
	return jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
}

float Abs(float value)
{
	return static_cast<float>(std::fabs(static_cast<double>(value)));
}

// Updates in steps of up to 0.02 seconds, and gives the time that is too short for a step. Quirk `safari-last-step`:
// the last step can be too long: the original compares the whole time with the longest step, not what is left of it.
template <class Step> float UpdateInSteps(float time, Step step)
{
	const float length = time < MAX_STEP ? time : MAX_STEP;
	for (float done = 0.0f; done < time; done += length)
	{
		if (length < MIN_STEP)
			return length;
		step(length);
	}
	return 0.0f;
}

void PlayRandomVoice(const int* sounds, int count)
{
	ASoundManager::GetInstance()->PlaySound(sounds[jpog::GetGameRandom().GetInt(0, count)]);
}

unsigned int ToMap(float position)
{
	return jpog::TruncateLow32(position);
}

} // namespace

ASafariSteer::ASafariSteer()
    : m_vPosition(TVector3::VEC_ZERO), m_vFacing(TVector3::VEC_POSX), m_fGradient(0.0f), m_fGrip(1.0f), m_fRPM(0.0f),
      m_aiUnused3C(), m_fGarageDoorTime(0.0f), m_fStopTime(0.0f), m_vSourceWaypoint(TVector2::VEC_ZERO),
      m_vDestWaypoint(TVector2::VEC_ZERO), m_vSteeringFacing(TVector3::VEC_POSX), m_vUnused74(TVector3::VEC_POSX),
      m_vDesiredFacing(TVector3::VEC_ZERO), m_vDesiredPosition(TVector3::VEC_ZERO), m_fAngularSpeed(0.0f),
      m_fLastAngularSpeed(0.0f), m_fSpeed(0.0f), m_fUserTurnRate(0.0f), m_pTraits(nullptr), m_bDoSteer(false),
      m_bReachedDestination(true), m_pNetwork(nullptr), m_pNextPoint(nullptr), m_pPreviousPoint(nullptr),
      m_bRideComplete(false), m_vRestPoint(TVector3::VEC_ZERO), m_eSteerState(STATE_PARKED),
      m_eAvoidState(AVOID_NOTHING), m_eStateBeforeUser(0), m_uiFlags(FLAG_NEW), m_iCurrentWaypoint(0),
      m_fFuelLeft(180.0f), m_fFuelSize(Constant(Types::JeepFuelLimit)), m_bUnusedE8(false), m_bUnusedE9(false),
      m_fCollisionDamage(Constant(Types::JeepCollisionDamage)), m_vUnusedF0(TVector2::VEC_ZERO), m_aiUnusedF8(),
      m_bUnused100(false), m_bDepotDoorOpen(false), m_iUnused324(-1), m_fCollisionTime(0.0f), m_fHornWaitTime(0.0f),
      m_bHasTurned(false), m_bHasTranslated(false), m_fRestTime(0.0f)
{
}

ASafariSteer::~ASafariSteer() = default;

AUnitVehicle& ASafariSteer::GetVehicle() const
{
	return static_cast<AUnitVehicle&>(GetParentUnit());
}

// Saving

bool ASafariSteer::Serialise(ASaveData& data, AUnit& unit, int lod)
{
	ASteer::Serialise(data, unit, lod);
	data.PutValue("Pos", m_vPosition);
	data.PutValue("Facing", m_vFacing);
	data.PutValue("C_Grad", m_fGradient);
	data.PutValue("m_fGrip", m_fGrip);
	data.PutValue("D_Facing", m_vDesiredFacing);
	data.PutValue("D_Pos", m_vDesiredPosition);
	data.PutValue("AngSpeed", m_fAngularSpeed);
	data.PutValue("LastAngSpeed", m_fLastAngularSpeed);
	data.PutValue("Vel", m_fSpeed);
	data.PutValue("Ride_Complete", m_bRideComplete);
	data.PutValue("RestPos", m_vRestPoint);
	data.PutValue("SteerState", m_eSteerState);
	data.PutValue("AvoidState", m_eAvoidState);
	data.PutValue("Flags16", m_uiFlags);
	data.PutValue("DoSteer", m_bDoSteer);
	data.PutValue("ReachedDest", m_bReachedDestination);
	data.PutValue("CurrentWaypoint", m_iCurrentWaypoint);
	data.PutValue("m_vSourceWaypoint", m_vSourceWaypoint);
	data.PutValue("m_vDestWaypoint", m_vDestWaypoint);
	data.PutValue("m_vSteeringFacing", m_vSteeringFacing);
	data.PutValue("m_fFuelLeft_AmpHours", m_fFuelLeft);
	data.PutValue("m_fFuelSize_AmpHours", m_fFuelSize);
	data.PutValue("m_fGarageDoorWaitTime", m_fGarageDoorTime);
	data.PutValue("m_bDepotDoorOpen", m_bDepotDoorOpen);
	return true;
}

bool ASafariSteer::Deserialise(ASaveData& data, AUnit& unit, int lod)
{
	ASteer::Deserialise(data, unit, lod);
	const bool isCreated = Imp_Create(*unit.GetUnitSteerTraits(), TVector3::VEC_ZERO, 0);
	data.GetValue("Pos", m_vPosition);
	data.GetValue("Facing", m_vFacing);
	data.GetValue("C_Grad", m_fGradient);
	data.GetValue("m_fGrip", m_fGrip);
	data.GetValue("D_Facing", m_vDesiredFacing);
	data.GetValue("D_Pos", m_vDesiredPosition);
	data.GetValue("AngSpeed", m_fAngularSpeed);
	data.GetValue("LastAngSpeed", m_fLastAngularSpeed);
	data.GetValue("Vel", m_fSpeed);
	data.GetValue("Ride_Complete", m_bRideComplete);
	data.GetValue("RestPos", m_vRestPoint);
	data.GetValue("SteerState", m_eSteerState);
	data.GetValue("AvoidState", m_eAvoidState);
	if (data.GetClassVersionMinor(m_sClass) > 0)
	{
		data.GetValue("Flags16", m_uiFlags);
	}
	else
	{
		unsigned char flags = 0;
		data.GetValue("Flags", flags);
		m_uiFlags = flags;
	}
	data.GetValue("DoSteer", m_bDoSteer);
	data.GetValue("ReachedDest", m_bReachedDestination);
	data.GetValue("CurrentWaypoint", m_iCurrentWaypoint);
	data.GetValue("m_vSourceWaypoint", m_vSourceWaypoint);
	data.GetValue("m_vDestWaypoint", m_vDestWaypoint);
	data.GetValue("m_vSteeringFacing", m_vSteeringFacing);
	data.GetValue("m_fFuelLeft_AmpHours", m_fFuelLeft);
	data.GetValue("m_fFuelSize_AmpHours", m_fFuelSize);
	if (data.GetClassVersionMinor(m_sClass) <= 1)
	{
		bool isGivingWay = false;
		int state = 0;
		TVector2 point;
		data.GetValue("m_bGivingWayToOtherVehicle", isGivingWay);
		data.GetValue("m_iState", state);
		data.GetValue("m_vGateEntryPoint", point);
		data.GetValue("m_vGateExitPoint", point);
		data.GetValue("m_vStartPosition", point);
	}
	data.GetValue("m_fGarageDoorWaitTime", m_fGarageDoorTime);
	data.GetValue("m_bDepotDoorOpen", m_bDepotDoorOpen);
	m_pTraits = unit.GetTypeInfo()->GetSteerTraits();
	return isCreated;
}

// Creation

bool ASafariSteer::Imp_Create(ASteer&, int)
{
	return true;
}

bool ASafariSteer::Imp_Create(const ASteerTraits& traits, const TVector3& position, int)
{
	m_pTraits = &traits;
	m_vFacing = TVector3::VEC_ZERO;
	m_vDesiredFacing = TVector3::VEC_ZERO;
	m_vPosition = position;
	m_vDesiredPosition = position;
	const auto size = static_cast<float>(ASimJPTerrain::s_uiTerrainUIBlockSize);
	m_oTerrainBlock.CreateBoundingBox(TVector2(0.0f, 0.0f), TVector2(0.0f, 1.0f), size, size);
	if (!GetParentUnit().GetTypeInfo()->GetUnitAttribute(m_fUserTurnRate, "UserControlledNHRate", "UnitSpecific"))
		m_fUserTurnRate = 0.5f;
	LoadUnitSpecificData();
	ResetFuel();
	for (int i = 0; i < 5; ++i)
		m_oFreeNodes.InsertTail(new NearbyBuilding);
	return true;
}

void ASafariSteer::LoadUnitSpecificData()
{
	AUnitFactoryUnitType& type = *GetParentUnit().GetTypeInfo();
	type.GetUnitAttribute(sm_fStopAndWaitTime, "StopAndWaitTime", "UnitSpecific");
	type.GetUnitAttribute(sm_fMinimumHornWaitTime, "MinHornDelta", "UnitSpecific");
	type.GetUnitAttribute(sm_fMinimumHornWaitTimeTolerance, "MinHornDeltaTolerance", "UnitSpecific");
}

void ASafariSteer::ReloadUnitSpecificData()
{
	AConstants::Initialise();
	AUnitManager::GetUnitManager()->GetUnitFactory()->ReloadIniFiles();
	LoadUnitSpecificData();
}

// The garage around the rest point. Its sides are along the facing of the depot.
void ASafariSteer::CreateGarageColliders()
{
	TVector2 middle;
	middle.SetXZFromVector3(m_vRestPoint);
	TVector2 facing;
	facing.SetXZFromVector3(GetVehicle().GetDepot()->GetSteerPointer()->GetFacingDir());
	TVector2 side = facing;
	side.SetPerpendicular();

	const TVector2 behind = middle + (side * GARAGE_LENGTH) * 0.5f;
	const TVector2 door = middle - (side * GARAGE_LENGTH) * 0.5f;
	const TVector2 right = middle + (facing * GARAGE_WIDTH) * 0.5f;
	const TVector2 left = middle - (facing * GARAGE_WIDTH) * 0.5f;
	const float wallLength = GARAGE_LENGTH + 4.0f;
	m_aoGarageWalls[2].CreateBoundingBox(behind, facing, GARAGE_WALL, GARAGE_WIDTH);
	m_aoGarageWalls[0].CreateBoundingBox(door, facing, GARAGE_WALL, GARAGE_WIDTH);
	m_aoGarageWalls[1].CreateBoundingBox(left, side, GARAGE_WALL, wallLength);
	m_aoGarageWalls[3].CreateBoundingBox(right, side, GARAGE_WALL, wallLength);
	m_oGarageArea.CreateBoundingBox(middle, side, GARAGE_WIDTH + 2.0f, GARAGE_LENGTH + 8.0f);
	m_oParkingPlace.CreateBoundingBox(middle + side * 1.0f, side, -(GARAGE_WALL * 0.5f) + GARAGE_WIDTH, 1.5f);
	m_oDoorArea.CreateBoundingBox(door - side * 4.0f, side, 16.0f, 28.0f);
}

void ASafariSteer::SetRestPoint(TVector3& position)
{
	m_vRestPoint = position;
	CreateGarageColliders();
}

// The ride

void ASafariSteer::AssignSafariNetwork(ASafariNetwork* network)
{
	m_pNetwork = network;
	m_pNextPoint = network->GetSafariPoint(m_iCurrentWaypoint);
	m_pPreviousPoint = m_iCurrentWaypoint > 0 ? m_pNetwork->GetSafariPoint(m_iCurrentWaypoint - 1) : nullptr;
}

void ASafariSteer::PrepareRide()
{
	m_bReachedDestination = false;
	m_bRideComplete = false;
	m_bDoSteer = true;
	m_pPreviousPoint = nullptr;
	m_iCurrentWaypoint = 0;
	m_pNextPoint = m_pNetwork->GetSafariPoint(0);
	const TVector2& start = m_pNextPoint->GetPosition();
	TVector3 position(start.x, 0.0f, start.y);
	jpog::PutOnGround(position);
	SetDesiredPosition(position);
	m_vSourceWaypoint.Set(m_vRestPoint.x, m_vRestPoint.z);
	m_vDestWaypoint = start;
	m_fFuelLeft = m_fFuelSize;
	m_bUnusedE9 = false;
	m_bUnusedE8 = false;
	m_eAvoidState = AVOID_NOTHING;
	m_eSteerState = STATE_RIDE;
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_RETURN_TO_DEFAULT_STATE);
}

void ASafariSteer::SetDepotDoor(bool isOpen)
{
	GetVehicle().SignalGarageDoor(isOpen);
	m_bDepotDoorOpen = isOpen;
}

void ASafariSteer::ReturnToDefaultState()
{
	ARootStateController& states = jpog::GetRootStateController();
	if (!states.GetCurrentGameState().IsA(ADefaultState::m_sClass))
		states.ReturnToState(ADefaultState::m_sClass);
}

// The photos are only for one ride, unless a mission needs them.
void ASafariSteer::OnReturnToDepot()
{
	APhotoAlbum& album = *AParkManager::GetPhotoAlbum();
	if (!album.IsPhotoAlbumDialogEnabled() && !jpog::IsMissionRunning())
		album.ResetAlbum(true);
}

void ASafariSteer::SteerVehicle(float time)
{
	TVector2 direction;
	direction.SetXZFromVector3(GetFacingDir());
	bool isPastEnd = false;
	bool isOffPath = false;
	if (m_eSteerState == STATE_TO_END)
	{
		m_fGarageDoorTime = m_fGarageDoorTime + time;
		if (m_fGarageDoorTime < sm_fGarageDoorOpenTime)
		{
			Brake();
			m_fAngularSpeed = 0.0f;
			m_fLastAngularSpeed = 0.0f;
			ApplyVelocity(time);
			return;
		}
		TVector2 inwards;
		inwards.SetXZFromVector3(GetVehicle().GetDepot()->GetSteerPointer()->GetFacingDir());
		inwards.Rotate(-TMath::PI / 2.0f);
		isOffPath =
		    CalcPathFollowSteer2D(isPastEnd, direction, m_vSourceWaypoint, m_vDestWaypoint + inwards * 2.0f, 1.5f);
	}
	else
	{
		isOffPath = CalcPathFollowSteer2D(isPastEnd, direction, m_vSourceWaypoint, m_vDestWaypoint, 1.7f);
	}
	AdjustDirection(isOffPath ? -GetRelativeToVehicle2D(direction).x : 0.0f, time);

	if (isPastEnd && m_eSteerState == STATE_TO_END)
	{
		m_bRideComplete = true;
		m_fSpeed = 0.0f;
		m_eSteerState = STATE_PARKED;
		GetVehicle().SoundState_StopEngine();
		if (IsFlagSet(FLAG_RETURN_TO_DEFAULT_STATE))
		{
			RemoveFlag(FLAG_RETURN_TO_DEFAULT_STATE);
			ReturnToDefaultState();
		}
		OnReturnToDepot();
	}
	else if (isPastEnd)
	{
		if (m_iCurrentWaypoint == 1)
			GetVehicle().SignalGarageDoor(false);
		m_vSourceWaypoint = m_vDestWaypoint;
		++m_iCurrentWaypoint;
		if (m_iCurrentWaypoint == m_pNetwork->GetWaypointCount())
		{
			m_vDestWaypoint.Set(m_vRestPoint.x, m_vRestPoint.z);
			m_eSteerState = STATE_TO_END;
			GetVehicle().SignalGarageDoor(true);
			m_fGarageDoorTime = 0.0f;
		}
		else
		{
			m_bUnusedE9 = false;
			m_bUnusedE8 = false;
			m_pPreviousPoint = m_pNextPoint;
			m_pNextPoint = m_pNetwork->GetSafariPoint(m_iCurrentWaypoint);
			m_vDestWaypoint = m_pNextPoint->GetPosition();
		}
	}
	AdjustVelocity(false, time, true, 1.0f);
	ApplyDirection(time);
	ApplyVelocity(time);
}

// Updates

bool ASafariSteer::Imp_Update(float time)
{
	m_fHornWaitTime = -time + m_fHornWaitTime;
	const bool hasFuel = HasFuelLeft();
	const float step = time < MAX_UPDATE ? time : MAX_UPDATE;
	const bool isUser = IsUserControlled();
	if (!hasFuel || (isUser && !IsFlagSet(FLAG_USER_MAY_CONTROL)))
	{
		if (hasFuel)
		{
			UpdateFuel(step);
		}
		else
		{
			GetVehicle().SetInactiveReason(AUnitVehicle::REASON_NO_FUEL);
			GetVehicle().SoundState_StopEngine();
		}
		m_fAngularSpeed = 0.0f;
		Brake();
		ApplyVelocity(step);
		return true;
	}

	if (isUser)
	{
		if (!m_bHasTurned)
			SlowTurn(step);
		if (!m_bHasTranslated)
			Brake();
	}
	const float total = step + m_fRestTime;
	m_fRestTime = UpdateInSteps(total,
	                            [&](float part)
	                            {
		                            if (isUser)
			                            ManualSteer(part);
		                            else
			                            AutoSteer(part);
	                            });
	if (m_eSteerState == STATE_PARKED)
		m_fSpeed = 0.0f;
	else
		UpdateFuel(step);
	m_bHasTurned = false;
	m_bHasTranslated = false;
	return true;
}

void ASafariSteer::AutoSteer(float time)
{
	if (IsFlagSet(FLAG_WANTS_USER_CONTROL) && TVector3::DistanceSq(GetPosition(), m_vRestPoint) > 256.0f)
	{
		Brake();
		m_fAngularSpeed = 0.0f;
		SetUserControlled(true);
		AParkManager::GetParkEventSystem()->AddUnitEvent(EVENT_USER_CONTROL, jpog::GetUnitProxy(GetVehicle()));
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_WANTS_USER_CONTROL | FLAG_USER_MAY_CONTROL);
		ApplyVelocity(time);
	}
	m_fStopTime = m_fStopTime + time;
	if (m_eSteerState != STATE_PARKED && m_bDoSteer)
		AvoidUnits();
	if (m_bDoSteer || m_eSteerState == STATE_PARKED)
	{
		if (!m_bReachedDestination && m_eSteerState != STATE_PARKED)
			SteerVehicle(time);
		return;
	}
	AdjustVelocity(true, time, true, 1.0f);
	ApplyVelocity(time);
	Brake();
}

void ASafariSteer::ManualSteer(float time)
{
	if (m_eSteerState != STATE_PARKED && m_eSteerState != STATE_TO_END && m_bDoSteer)
		AvoidUnits();
	ApplyVelocity(time);
	ApplyDirection(time);
	if (m_bDepotDoorOpen)
		m_fGarageDoorTime = m_fGarageDoorTime + time;
}

// The battery: it lasts longer at a low speed.
void ASafariSteer::UpdateFuel(float time)
{
	if (GetVehicle().GetInactiveReason() == AUnitVehicle::REASON_BROKEN_DOWN)
		return;
	if (Abs(m_fSpeed) <= TMath::FLOATEPSILON && m_fFuelLeft < Constant(Types::JeepFuelLimit))
	{
		m_fFuelLeft = m_fFuelLeft + m_fFuelIdleDecay * time;
		return;
	}
	static const float s_fSpeedToShare = 1.0f / m_pTraits->m_fMaxSpeed;
	const float share = Abs(m_fSpeed) * s_fSpeedToShare;
	m_fFuelLeft = -((share * m_fFuelDrainRate_AmpPerSecond) * time) + m_fFuelLeft;
}

float ASafariSteer::GetNormalisedFuelLeft()
{
	return m_fFuelLeft > 0.0f ? m_fFuelLeft / m_fFuelSize : 0.0f;
}

void ASafariSteer::ResetFuel()
{
	m_fFuelLeft = m_fFuelSize;
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_FUEL_WARNING);
}

bool ASafariSteer::HasFuelLeft()
{
	return m_fFuelLeft > 0.0f;
}

// Moving

void ASafariSteer::SetCurrentGradient(const float& gradient)
{
	m_fGradient = gradient;
	TMath::Clip(m_fGradient, -1.0f, 1.0f);
	const bool isForwards = GetSpeed() >= 0.0f;
	const bool isUp = m_fGradient >= 0.0f;
	m_fGrip = isForwards == isUp ? -Abs(m_fGradient) + 1.0f : 1.0f;
}

void ASafariSteer::Brake()
{
	const float frameTime = GetFrameTime();
	if (m_fSpeed < 0.0f)
		m_fSpeed = frameTime * m_pTraits->m_fDeceleration + m_fSpeed;
	else if (m_fSpeed > 0.0f)
		m_fSpeed = m_fSpeed - frameTime * m_pTraits->m_fDeceleration;
	// Compares a speed with a deceleration.
	if (Abs(m_fSpeed) <= m_pTraits->m_fDeceleration)
		m_fSpeed = 0.0f;
}

void ASafariSteer::Command_Rotate(float amount)
{
	if (IsFlagSet(FLAG_USER_MAY_CONTROL) && GetVehicle().AreFrontTyresOnGround())
		AdjustDirection(amount, GetFrameTime());
}

void ASafariSteer::Command_Translate(const TVector2& amount)
{
	if (m_eAvoidState == AVOID_STOP || Abs(amount.y) <= TMath::FLOATEPSILON || !IsFlagSet(FLAG_USER_MAY_CONTROL) ||
	    !m_bDoSteer || !HasFuelLeft() || !IsUserControlled())
		return;
	constexpr float THROTTLE = 2.7f;
	m_bHasTranslated = true;
	const bool isForwards = amount.y > 0.0f;
	const float size = isForwards ? amount.y : Abs(amount.y);
	const bool isUphill = m_fGradient >= 0.0f ? isForwards : !isForwards;
	const float throttle = isUphill ? (size * THROTTLE) * m_fGrip : size * THROTTLE;

	static float s_fRestTime = 0.0f; // too short for a step
	const float frameTime = GetFrameTime();
	const float time = s_fRestTime + (frameTime < MAX_UPDATE ? frameTime : MAX_UPDATE);
	s_fRestTime = UpdateInSteps(time, [&](float part) { AdjustVelocity(false, part, isForwards, throttle); });
}

void ASafariSteer::AdjustVelocity(bool isBraking, float time, bool isForwards, float throttle)
{
	if (isBraking)
	{
		Brake();
		return;
	}
	const float ratio = Constant(Types::SafariJeepDamageToSpeedRatio);
	float speed = (((GetVehicle().GetUnitHealth() * 0.01f) * ratio + ratio) * throttle) * m_pTraits->m_fMaxSpeed;
	switch (m_eAvoidState)
	{
	case AVOID_NOTHING:
		if (m_eSteerState == STATE_TO_END || m_eSteerState == STATE_4)
			speed = SLOW_SPEED;
		break;
	case AVOID_STOP:
		if (!IsUserControlled() && m_fHornWaitTime <= 0.0f)
		{
			GetVehicle().BeepHorn();
			m_fHornWaitTime =
			    jpog::GetGameRandom().GetFloat2() * sm_fMinimumHornWaitTimeTolerance + sm_fMinimumHornWaitTime;
		}
		Brake();
		return;
	case AVOID_SLOW:
		if (!IsUserControlled())
			speed = speed * 0.5f;
		break;
	case AVOID_FLEE:
		speed = speed + speed;
		break;
	default:
		break;
	}
	if (isForwards)
		IncreaseVelocity(speed, time);
	else
		DecreaseVelocity(speed, time);
}

void ASafariSteer::IncreaseVelocity(float speed, float time)
{
	if (m_fSpeed <= speed)
		m_fSpeed = time * m_pTraits->m_fAcceleration + m_fSpeed;
	else
		m_fSpeed = -(time * m_pTraits->m_fDeceleration) + m_fSpeed;
}

void ASafariSteer::DecreaseVelocity(float speed, float time)
{
	if (-speed <= m_fSpeed)
		m_fSpeed = -(time * m_pTraits->m_fAcceleration) + m_fSpeed;
	else
		m_fSpeed = time * m_pTraits->m_fDeceleration + m_fSpeed;
}

void ASafariSteer::AdjustDirection(float amount, float time)
{
	m_fLastAngularSpeed = m_fAngularSpeed;
	if (Abs(amount) <= TMath::FLOATEPSILON)
	{
		if (!IsUserControlled())
			SlowTurn(time);
		return;
	}
	const float maxRate = MaxTurnRate();
	const float change = (maxRate * 1.0f) * time;
	if (amount > 0.0f)
	{
		if (m_fAngularSpeed < maxRate)
			m_fAngularSpeed = m_fAngularSpeed + change;
	}
	else if (m_fAngularSpeed > -maxRate)
	{
		m_fAngularSpeed = m_fAngularSpeed - change;
	}
	if (Abs(m_fAngularSpeed) > maxRate)
		m_fAngularSpeed = m_fAngularSpeed > 0.0f ? maxRate : -maxRate;
	m_bHasTurned = true;
}

void ASafariSteer::SlowTurn(float time)
{
	const float size = Abs(m_fAngularSpeed);
	if (size <= TMath::FLOATEPSILON)
		return;
	const float limit = (MaxTurnRate() * 2.0f) * time;
	const float change = limit <= size ? limit : size;
	m_fAngularSpeed = m_fAngularSpeed - (m_fAngularSpeed > 0.0f ? change : -change);
	if (Abs(m_fAngularSpeed) < m_fWheelTurnRate)
		m_fAngularSpeed = 0.0f;
}

void ASafariSteer::ApplyDirection(float time)
{
	if (Abs(m_fAngularSpeed) < TMath::FLOATEPSILON || Abs(m_fSpeed) < TMath::FLOATEPSILON)
		return;
	const float share = IsUserControlled() ? m_fSpeed / m_pTraits->m_fMaxSpeed : 1.0f;
	m_vFacing.RotateY(share * (m_fAngularSpeed * time));
	m_vFacing.Normalise();
}

void ASafariSteer::ApplyVelocity(float time)
{
	const bool isUser = IsUserControlled();
	if (isUser ? !IsFlagSet(FLAG_USER_MAY_CONTROL) : m_eAvoidState == AVOID_STOP)
		Brake();
	const TVector3 destination = m_vPosition + (m_vFacing * m_fSpeed) * time;
	if (!isUser)
	{
		Imp_SetPosition(destination);
		return;
	}

	TVector2 position;
	position.SetXZFromVector3(destination);
	TVector2 direction;
	direction.SetXZFromVector3(GetFacingDir());
	if (m_fSpeed < 0.0f)
		direction.Negate();
	CollisionType type = COLLISION_OTHER;
	if (!DetectCollision(position, direction, time, type))
	{
		Imp_SetPosition(destination);
		m_fCollisionTime = -time + m_fCollisionTime;
		if (IsFlagSet(FLAG_HAS_COLLIDED) && m_fCollisionTime <= 0.0f)
			RemoveFlag(FLAG_HAS_COLLIDED);
	}
	else
	{
		TVector3 facing = GetFacingDir();
		facing.Normalise();
		const TVector3 back = facing * 0.01f;
		Imp_SetPosition(m_fSpeed < 0.0f ? m_vPosition + back : m_vPosition - back);
		m_fSpeed = 0.0f;
		if (type == COLLISION_WALL && StartCollisionEffects(0.0f))
		{
			static const float s_fSpeedToShare = 1.0f / m_pTraits->m_fMaxSpeed;
			// Of the speed that is already 0.
			const float damage = (Abs(m_fSpeed) * s_fSpeedToShare) * m_fCollisionDamage;
			GetVehicle().HurtUnit(damage, static_cast<AUnit::UnitHurtType>(HURT_ACCIDENT), nullptr);
			EndCollisionSoundAfter(2.0f);
			DoBuildingCollisionVoiceOver();
		}
	}

	position.SetXZFromVector3(GetPosition());
	if (!m_oParkingPlace.IsInsideBox(position, 0.0f, direction))
		return;
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_WANTS_USER_CONTROL | FLAG_USER_MAY_CONTROL);
	m_eSteerState = STATE_PARKED;
	SetDepotDoor(false);
	m_bRideComplete = true;
	m_fSpeed = 0.0f;
	GetVehicle().SoundState_StopEngine();
	RemoveFlag(FLAG_RETURN_TO_DEFAULT_STATE);
	ReturnToDefaultState();
	SteerEvent event = {SteerEvent::BACK_AT_DEPOT};
	GetSteerEvent().Throw(&event);
	OnReturnToDepot();
}

float ASafariSteer::MaxTurnRate()
{
	return IsUserControlled() ? m_fUserTurnRate : m_pTraits->m_fMaxTurnRate;
}

// Collisions

bool TSTDCALL ASafariSteer::IsMountain(const unsigned int& x, const unsigned int& z, float& height)
{
	TVector3 position(static_cast<float>(x), 0.0f, static_cast<float>(z));
	jpog::PutOnGround(position);
	height = position.y;
	return height <= ImpassableMountainHeight();
}

bool TSTDCALL ASafariSteer::IsDeepWater(const unsigned int& x, const unsigned int& z, float& height)
{
	TVector3 position(static_cast<float>(x), 0.0f, static_cast<float>(z));
	jpog::PutOnGround(position);
	height = position.y;
	return height >= ImpassableWaterDepth();
}

JPOG_CONST_RESULT float TSTDCALL ASafariSteer::ImpassableWaterDepth()
{
	return Constant(Types::JeepMinAltitude);
}

JPOG_CONST_RESULT float TSTDCALL ASafariSteer::ImpassableMountainHeight()
{
	return -Constant(Types::JeepMaxAltitude);
}

bool ASafariSteer::IsAreaObstructed(TVector3& position)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const unsigned int x = ToMap(position.x);
	const unsigned int z = ToMap(position.z);
	return terrain.IsBuilding(x, z) || terrain.IsTree(x, z) || terrain.IsFence(x, z);
}

// Opens and closes the garage when the car is near it.
bool ASafariSteer::DetectCollision(const TVector2& position, const TVector2& direction, const float&,
                                   CollisionType& type)
{
	type = COLLISION_OTHER;
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const float radius = m_pTraits->m_fRadius;
	const TVector2 front = position + direction * radius;

	bool isAtDoor = m_oDoorArea.IsInsideBox(front, radius, direction);
	if (isAtDoor && jpog::IsMissionRunning() && (jpog::IsMissionSafari(-1) || jpog::IsMissionAction(-1)))
		isAtDoor = false;
	if (isAtDoor && !m_bDepotDoorOpen)
	{
		SetDepotDoor(true);
		m_fGarageDoorTime = 0.0f;
	}
	else if (!isAtDoor && m_bDepotDoorOpen && m_fGarageDoorTime > 20.0f)
	{
		SetDepotDoor(false);
	}
	if (m_oGarageArea.IsInsideBox(front, radius, direction))
	{
		const bool isDoorOpen = m_bDepotDoorOpen && m_fGarageDoorTime > sm_fGarageDoorOpenTime;
		return std::any_of(std::begin(m_aoGarageWalls) + (isDoorOpen ? 1 : 0), std::end(m_aoGarageWalls),
		                   [&](ACollider2D& wall) { return wall.IsInsideBox(front, radius, direction); });
	}

	const unsigned int x = ToMap(front.x);
	const unsigned int z = ToMap(front.y);
	const bool isBuilding = terrain.IsBuilding(x, z);
	float mountainHeight = 0.0f;
	float waterHeight = 0.0f;
	const bool isMountain = IsMountain(x, z, mountainHeight);
	const bool isWater = IsDeepWater(x, z, waterHeight);
	if (isBuilding || isMountain || isWater)
	{
		// It may leave deep water and mountains.
		float height = 0.0f;
		IsDeepWater(ToMap(m_vPosition.x), ToMap(m_vPosition.z), height);
		if ((isWater && waterHeight <= height) || (isMountain && mountainHeight >= height))
			return false;
		if (isMountain)
			type = COLLISION_MOUNTAIN;
		else if (isWater)
			type = COLLISION_WATER;
		// Fences only count where there is something else.
		const bool isFence = terrain.IsFence(x, z);
		if (!isFence && !isBuilding)
		{
			const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
			const TVector2 middle(static_cast<float>(x + size / 2 - (x & (size - 1))),
			                      static_cast<float>(z + size / 2 - (z & (size - 1))));
			return m_oTerrainBlock.IsInsideBox(front - middle, radius, direction);
		}
		if (IsAnythingOnGroundHit(position, isFence, isBuilding))
			return true;
	}
	return !(front.x > 0.0f && front.y > 0.0f && front.x < static_cast<float>(terrain.GetSizeX()) &&
	         front.y < static_cast<float>(terrain.GetSizeZ()));
}

// With two spheres, one at each end of the car.
bool ASafariSteer::IsAnythingOnGroundHit(const TVector2& position, bool isFence, bool isBuilding)
{
	static const APrimSphere s_oSphere(1.7f);
	static const TVector3 s_vFront(0.0f, -1.0f, 1.2f);
	static const TVector3 s_vBack(0.0f, -1.0f, -1.2f);
	TQuaternion rotation;
	rotation.SetVectorDirection(GetFacingDir(), TQuaternion::VEC3_ZERO_ROTATION);
	TMatrix44 matrix;
	matrix.SetFromQuaternion(rotation);
	matrix.SetTranslate(position.x, GetPosition().y, position.y);
	const auto makeSphere = [&](const TVector3& offset)
	{
		TMatrix44 place(matrix);
		place.Translate(offset);
		return ATransform(place);
	};
	const AGeom front(&s_oSphere, makeSphere(s_vFront));
	const AGeom back(&s_oSphere, makeSphere(s_vBack));
	AGeomIntersectResult result;
	const auto isHit = [&](const AGeom& geom)
	{ return geom.FindIntersect(&front, result) || geom.FindIntersect(&back, result); };
	if (isFence && isHit(*AParkManager::GetWallManager()->GetCollisionGeom()))
		return true;
	if (isBuilding)
	{
		for (NearbyBuilding* it = m_oNearbyBuildings.Begin(); it != m_oNearbyBuildings.End(); it = it->Next())
		{
			AUnit* building = AUnit::GetUnitFromProxy(it->m_pUnit);
			if (building && isHit(*building->GetCollisionGeom()))
				return true;
		}
	}
	return false;
}

bool ASafariSteer::StartCollisionEffects(float innerRadius)
{
	if (IsFlagSet(FLAG_HAS_COLLIDED))
		return false;
	SetFlag(FLAG_HAS_COLLIDED);
	ASoundManager::GetInstance()->PlaySound3D(SOUND_CRASH, GetPosition());
	const TVector3& camera = jpog::GetCameraManager()->GetActiveCamera()->GetPosition();
	AVibrationManager::GetVibrationManager()->AddVibration(TVector4(camera.x, camera.y, camera.z, 1.0f), 128.0f, 1.0f,
	                                                       innerRadius, 60.0f, 1);
	return true;
}

void ASafariSteer::DoBuildingCollisionVoiceOver()
{
	static constexpr int SOUNDS[] = {618, 619, 620};
	PlayRandomVoice(SOUNDS, 3);
}

void ASafariSteer::DoDinoCollisionVoiceOver()
{
	static constexpr int SOUNDS[] = {618, 619, 620, 621};
	PlayRandomVoice(SOUNDS, 4);
}

void ASafariSteer::DoVisitorCollisionVoiceOver()
{
	static constexpr int SOUNDS[] = {618, 619};
	PlayRandomVoice(SOUNDS, 2);
}

// Pushes the car back from a unit and hurts both, if it is a dinosaur.
void ASafariSteer::DoHardCollisions_Unit(AUnit* unit)
{
	static const float s_fRadius = m_pTraits->m_fRadius * 0.8f;
	const float unitRadius = unit->GetTrait(TRAIT_RADIUS);
	const TVector3 toUnit = unit->GetSteerPointer()->GetPosition() - GetPosition();
	const float distanceSq = toUnit.MagnitudeSq();
	const float reach = s_fRadius + unitRadius;
	if (reach * reach < distanceSq)
		return;
	TVector3 direction = toUnit;
	direction.Normalise();
	const TVector3 overlap = (direction * s_fRadius + direction * unitRadius) - toUnit;
	Imp_SetPosition(m_vPosition - overlap * 1.001f);
	m_fSpeed = m_fSpeed * 0.4f;
	if (!unit->IsDinosaur())
		return;

	static const float s_fSpeedToShare = 1.0f / m_pTraits->m_fMaxSpeed;
	const float share = Abs(m_fSpeed) * s_fSpeedToShare;
	const float damage = (unit->GetTrait(TRAIT_SIZE) * 0.1f) * (m_fCollisionDamage * share);
	GetVehicle().HurtUnit(damage, static_cast<AUnit::UnitHurtType>(HURT_ACCIDENT), nullptr);
	unit->HurtUnit(damage, static_cast<AUnit::UnitHurtType>(HURT_BY_CAR), &GetVehicle());
	if (StartCollisionEffects(10.0f))
		EndCollisionSoundAfter(0.25f);
}

// Units around

void ASafariSteer::AvoidUnits()
{
	if (Abs(m_fSpeed) <= TMath::FLOATEPSILON && IsUserControlled())
	{
		m_eAvoidState = AVOID_NOTHING;
		return;
	}
	if (m_eAvoidState == AVOID_STOP && !IsUserControlled() && m_fStopTime < sm_fStopAndWaitTime)
		return;
	while (!m_oNearbyBuildings.IsEmpty())
	{
		NearbyBuilding* node = m_oNearbyBuildings.Last();
		m_oNearbyBuildings.Remove(node);
		m_oFreeNodes.InsertTail(node);
	}

	unsigned int count = 0;
	const float hornRadius = IsFlagSet(FLAG_HORN) ? 10.0f : 0.0f;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    m_vPosition, hornRadius + m_fHashRadius, count, false, 500, false, nullptr);
	m_eAvoidState = AVOID_NOTHING;
	AUnitVehicle& vehicle = GetVehicle();
	int numDinosaurs = 0;
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (unit == &vehicle)
			continue;
		if (unit->IsDinosaur())
		{
			auto* dinosaur = static_cast<AUnitDinosaur*>(unit);
			AvoidDinosaur(dinosaur);
			++numDinosaurs;
			if (!dinosaur->IsUnitDead() && IsFlagSet(FLAG_HORN))
				dinosaur->MusterUnit(dinosaur->GetSteerPointer()->GetPosition() - m_vPosition, vehicle,
				                     static_cast<AUnitDinosaur::EMUSTERPRIORITY>(1));
		}
		else if (unit->IsActiveUnit())
		{
			AvoidActiveUnit(static_cast<AActiveUnit*>(unit));
		}
		else if (unit->IsVisitor())
		{
			AvoidVisitor(static_cast<AVisitorInterface*>(unit));
		}
		else if (unit->IsVehicle())
		{
			AvoidOtherVehicle(unit);
		}
		else if (unit->IsStaff())
		{
			AvoidOtherObject(unit);
		}
		else if (unit->IsBuilding())
		{
			NearbyBuilding* node = m_oFreeNodes.IsEmpty() ? new NearbyBuilding : m_oFreeNodes.Last();
			if (!m_oFreeNodes.IsEmpty())
				m_oFreeNodes.Remove(node);
			node->m_pUnit = jpog::GetUnitProxy(*unit);
			m_oNearbyBuildings.InsertTail(node);
		}
	}
	RemoveFlag(FLAG_HORN);
	if (numDinosaurs <= 0)
		RemoveFlag(FLAG_FLEES);
}

void ASafariSteer::AvoidVisitor(AVisitorInterface* visitor)
{
	if (visitor->GetCurrentlyInsideBuilding())
		return;
	TVector3 position = visitor->GetSteerPointer()->GetPosition();
	TVector3 ahead = m_fSpeed > 0.0f ? position - m_vPosition : m_vPosition - position;
	const float angle = CalculateAngleToTarget2D(ahead);
	if (angle < m_fVisitorFOVTolerance && angle > -m_fVisitorFOVTolerance &&
	    DistanceToTarget(position) < CLOSE_DISTANCE_SQ)
		StopAndWait();
	visitor->GetSteerPointer()->Command_SetAvoidUnit(GetVehicle(), 5.0f, false);
	if (IsUserControlled())
		DoHardCollisions_Unit(visitor);
}

// Whether the car ran over the unit, which is right in front of it.
bool ASafariSteer::HitSmallUnit(AActiveUnit& unit, const TVector3& toUnit, float distanceSq)
{
	const float reach = Imp_GetCollisionRadius() + 1.0f;
	if (distanceSq >= reach * reach)
		return false;
	TVector3 direction = toUnit;
	direction.Normalise();
	if (TVector3::DotProduct(direction, m_vFacing) <= 0.67f)
		return false;
	unit.HurtUnit(50.0f, static_cast<AUnit::UnitHurtType>(HURT_BY_CAR), &GetVehicle());
	unit.SquashUnit();
	return true;
}

void ASafariSteer::AvoidDinosaur(AUnitDinosaur* dinosaur)
{
	if (dinosaur->IsUnitDead())
		return;
	TVector3 position = dinosaur->GetSteerPointer()->GetPosition();
	TVector3 toDinosaur = position - m_vPosition;
	const float distanceSq = DistanceToTarget(position);
	if (IsUserControlled() && dinosaur->IAmSmall(AParams()).GetBool())
	{
		if (HitSmallUnit(*dinosaur, toDinosaur, distanceSq) && StartCollisionEffects(10.0f))
		{
			EndCollisionSoundAfter(0.25f);
			AParkManager::GetPhotoAlbum()->AdjustPenalty(25.0f, false);
			DoDinoCollisionVoiceOver();
		}
		return;
	}
	if (m_fSpeed < 0.0f)
		toDinosaur.Negate();
	const float angle = CalculateAngleToTarget2D(toDinosaur);
	if (m_eAvoidState != AVOID_STOP && m_eAvoidState != AVOID_FLEE)
		m_eAvoidState = AVOID_SLOW;
	if (IsFlagSet(FLAG_FLEES))
		m_eAvoidState = AVOID_FLEE;
	if (angle < m_fDinoFOVTolerance && angle > -m_fDinoFOVTolerance && distanceSq < CLOSE_DISTANCE_SQ)
		StopAndWait();
	if (IsUserControlled())
		DoHardCollisions_Unit(dinosaur);
}

void ASafariSteer::AvoidActiveUnit(AActiveUnit* unit)
{
	if (unit->IsUnitDead() || !unit->CanBeSquashed())
		return;
	TVector3 position = unit->GetSteerPointer()->GetPosition();
	const TVector3 toUnit = position - m_vPosition;
	const float distanceSq = DistanceToTarget(position);
	if (IsUserControlled() && unit->IAmSmall(AParams()).GetBool() && HitSmallUnit(*unit, toUnit, distanceSq) &&
	    StartCollisionEffects(10.0f))
		EndCollisionSoundAfter(0.25f);
}

// The one with the higher number has the right of way.
void ASafariSteer::AvoidOtherObject(AUnit* unit)
{
	TVector3 position = unit->GetSteerPointer()->GetPosition();
	TVector3 toUnit = position - m_vPosition; // also when it drives backwards
	const float angle = CalculateAngleToTarget2D(toUnit);
	if (angle < m_fDinoFOVTolerance && angle > -m_fDinoFOVTolerance && DistanceToTarget(position) < CLOSE_DISTANCE_SQ &&
	    unit->GetUID() < GetVehicle().GetUID())
		StopAndWait();
}

void ASafariSteer::AvoidOtherVehicle(AUnit* unit)
{
	const TVector3 position = unit->GetSteerPointer()->GetPosition();
	TVector3 toUnit = position - m_vPosition;
	if (Abs(CalculateAngleToTarget2D(toUnit)) >= m_fDinoFOVTolerance ||
	    TVector3::DistanceSq(m_vPosition, position) >= CLOSE_DISTANCE_SQ)
		return;
	if (static_cast<ASafariSteer*>(unit->GetSteerPointer())->IsUserControlled() ||
	    unit->GetUID() < GetVehicle().GetUID())
		StopAndWait();
}

float ASafariSteer::CalculateAngleToTarget2D(TVector3& target)
{
	const TVector2 facing(m_vFacing.x, m_vFacing.z);
	const TVector2 direction(target.x, target.z);
	const float dot = TVector2::DotProduct(direction, facing);
	const float cross = TVector2::CrossProduct(facing, direction);
	return static_cast<float>(std::atan2(static_cast<double>(cross), static_cast<double>(dot)));
}

float ASafariSteer::DistanceToTarget(TVector3& target)
{
	return (target - m_vPosition).MagnitudeSq();
}

void ASafariSteer::StopAndWait()
{
	m_eAvoidState = AVOID_STOP;
	m_fStopTime = 0.0f;
}

// Commands and events

void ASafariSteer::SetUserControlled(bool isControlled)
{
	if (!isControlled)
	{
		m_eSteerState = STATE_PARKED;
		return;
	}
	m_eStateBeforeUser = m_eSteerState;
	m_eSteerState = STATE_USER_CONTROL;
}

bool ASafariSteer::Command_SetUserControl(bool isAllowed)
{
	if (isAllowed)
		SetFlag(FLAG_USER_MAY_CONTROL);
	else
		RemoveFlag(FLAG_USER_MAY_CONTROL);
	return true;
}

void ASafariSteer::WantsUserControl(bool isWanted)
{
	if (isWanted)
		SetFlag(FLAG_WANTS_USER_CONTROL);
	else
		RemoveFlag(FLAG_WANTS_USER_CONTROL);
}

bool ASafariSteer::Command_SetTargetPoint(const TVector3& target, const TVector3* facing)
{
	return Imp_Command_SetTargetPoint(target, facing);
}

bool ASafariSteer::Imp_Command_SetTargetPoint(const TVector3& target, const TVector3*)
{
	m_vDesiredPosition = target;
	m_bReachedDestination = false;
	return true;
}

void ASafariSteer::ThrowEvent_JeepDestroyed()
{
	SteerEvent event = {SteerEvent::JEEP_DESTROYED};
	GetSteerEvent().Throw(&event);
}

void ASafariSteer::StartSteer()
{
	Imp_StartSteeringEffect();
	m_bRideComplete = false;
}

void ASafariSteer::StopSteer()
{
	Imp_StopSteeringEffect();
}

void ASafariSteer::StopSteeringEffect()
{
	StopSteer();
}

void ASafariSteer::Imp_StartSteeringEffect()
{
	m_bDoSteer = true;
}

void ASafariSteer::Imp_StopSteeringEffect()
{
	m_bDoSteer = false;
}

// Values

const TVector3& ASafariSteer::GetRestPoint()
{
	return m_vRestPoint;
}

void ASafariSteer::SetAvoidState(const int& state)
{
	m_eAvoidState = state;
}

void ASafariSteer::SetSteerState(const int& state)
{
	m_eSteerState = state;
}

bool ASafariSteer::IsAvoidState(const int& state)
{
	return m_eAvoidState == state;
}

bool ASafariSteer::IsSteerState(const int& state)
{
	return m_eSteerState == state;
}

bool ASafariSteer::IsAtRestPoint()
{
	return IsSteerState(STATE_PARKED);
}

bool ASafariSteer::IsHeadingForEndPoint()
{
	return m_eSteerState == STATE_TO_END;
}

bool ASafariSteer::IsHeadingForStartPoint()
{
	return m_eSteerState == STATE_TO_START;
}

bool ASafariSteer::IsRideComplete()
{
	return m_bRideComplete;
}

bool ASafariSteer::IsFlagSet(JeepFlags flag)
{
	return (static_cast<unsigned int>(flag) & m_uiFlags) != 0;
}

void ASafariSteer::RemoveFlag(JeepFlags flag)
{
	m_uiFlags &= ~static_cast<unsigned int>(flag);
}

void ASafariSteer::SetFlag(JeepFlags flag)
{
	m_uiFlags |= static_cast<unsigned int>(flag);
}

void ASafariSteer::SetFleeState()
{
	SetFlag(FLAG_FLEES);
}

const float& ASafariSteer::GetRPMs()
{
	return m_fRPM;
}

float ASafariSteer::GetNormalisedRPMs()
{
	return m_fRPM;
}

const float& ASafariSteer::GetCurrentTraction()
{
	return m_fGrip;
}

ASteer::ASteerType ASafariSteer::GetVehicleType()
{
	return static_cast<ASteerType>(0);
}

void ASafariSteer::SetPosition(TVector3& position)
{
	Imp_SetPosition(position);
}

bool ASafariSteer::Imp_SetPosition(const TVector3& position)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	if (position.x > 0.0f && position.z > 0.0f && position.x < static_cast<float>(terrain.GetSizeX()) &&
	    position.z < static_cast<float>(terrain.GetSizeZ()))
		m_vPosition = position;
	return true;
}

void ASafariSteer::GetPosition(TVector3& position)
{
	position = m_vPosition;
}

TVector3 ASafariSteer::GetPosition()
{
	return m_vPosition;
}

void ASafariSteer::SetFacingDir(TVector3& direction)
{
	m_vFacing = direction;
}

void ASafariSteer::Imp_SetFacing(const TVector3& facing)
{
	m_vFacing = facing;
}

void ASafariSteer::GetFacingDir(TVector3& direction)
{
	direction = m_vFacing;
}

TVector3 ASafariSteer::GetFacingDir()
{
	return m_vFacing;
}

void ASafariSteer::GetVelocity(TVector3& velocity)
{
	velocity = m_vFacing * m_fSpeed;
}

TVector3 ASafariSteer::GetVelocity()
{
	return m_vFacing * m_fSpeed;
}

void ASafariSteer::GetMovementDir(TVector3& direction)
{
	direction.Set(0.0f, 0.0f, 0.0f);
}

TVector3 ASafariSteer::GetMovementDir()
{
	return TVector3(0.0f, 0.0f, 0.0f);
}

float ASafariSteer::GetSpeed()
{
	return m_fSpeed;
}

const ASteerTraits& ASafariSteer::GetTraits()
{
	return *m_pTraits;
}

float ASafariSteer::GetAngularVelocity()
{
	return m_fAngularSpeed;
}

void ASafariSteer::SetDesiredPosition(TVector3& position)
{
	m_vDesiredPosition = position;
	m_bReachedDestination = false;
}

TVector3 ASafariSteer::GetDesiredPosition()
{
	return m_vDesiredPosition;
}

float ASafariSteer::Imp_GetCollisionRadius()
{
	return m_pTraits->m_fRadius;
}

// What does nothing for cars

float ASafariSteer::GetSpeedRatio()
{
	return 0.0f;
}

bool ASafariSteer::SetSeekOffset(float)
{
	return false;
}

float ASafariSteer::GetSpeedFromModifier(float)
{
	return 0.0f;
}

void ASafariSteer::SetSpeed(float)
{
}

void ASafariSteer::SetDesiredSpeed(float)
{
}

bool ASafariSteer::SeekConstant()
{
	return false;
}

bool ASafariSteer::Imp_HasArrived() const
{
	return false;
}

bool ASafariSteer::Imp_Command_WanderPathfindingSpecific()
{
	return false;
}

bool ASafariSteer::Imp_Command_WanderLines()
{
	return false;
}

bool ASafariSteer::Imp_Command_SeekRandomly()
{
	return false;
}

bool ASafariSteer::Imp_Command_StandStill()
{
	return true;
}

bool ASafariSteer::Imp_Command_None()
{
	return false;
}

bool ASafariSteer::Imp_Command_SetTargetUnit(AUnit&, bool, bool, bool)
{
	return false;
}

bool ASafariSteer::Imp_Command_SetAvoidUnit(AUnit&, float, bool)
{
	return true;
}

bool ASafariSteer::Imp_Command_MaintainDistance(AUnit&, float)
{
	return false;
}

bool ASafariSteer::Imp_Command_SeekActionPoint(const AUnit&, const AActionPoint&, bool)
{
	return false;
}

bool ASafariSteer::Imp_Command_SeekDrive(unsigned char)
{
	return false;
}

bool ASafariSteer::Imp_Command_FaceDirection(const TVector3&)
{
	return false;
}

bool ASafariSteer::Imp_Command_SetPushed(const TVector3&, float)
{
	return true;
}

void ASafariSteer::Imp_Draw()
{
}

void ASafariSteer::Imp_ChangedLOD(int)
{
}

void ASafariSteer::Imp_ClearTarget()
{
}

int ASafariSteer::Imp_GetMaxLOD() const
{
	return 0;
}

void ASafariSteer::Imp_SetLockToGround(bool)
{
}

bool ASafariSteer::Imp_IsInBuilding(const AUnit&) const
{
	return false;
}

bool ASafariSteer::Imp_IsOnRoadSegment(const ARoadSegment&) const
{
	return false;
}

void ASafariSteer::Imp_RoadSegmentInvalidated(const ARoadSegment*)
{
}

void ASafariSteer::Imp_RoadPointInvalidated(const ARoadPoint*)
{
}

TVector3 ASafariSteer::CalculateVehicleMomentum(const float&)
{
	return TVector3::VEC_ZERO; // the original gives something undefined
}

void ASafariSteer::DetermineGearSpeeds(const float&)
{
}

void ASafariSteer::UpdateRPM()
{
}

void ASafariSteer::ClipToTerrain(TVector3&)
{
}

#include "game/ADinoMoveState.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimationRef.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AFeatureInfo.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ARootStateController.h"
#include "game/ARopeParticles.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitTraits.h"
#include "game/AWorldCamera.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TScene.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(ADinoMoveState)
JPOG_DEFINE_CLASS_COMMON(ADinoMoveState, AScrollingState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);
constexpr int TEXT_CARRYING = 0x2C2B;
constexpr int SOUND_BLOCKED = 0xB;
constexpr int SOUND_HELICOPTER = 0x2DA;
constexpr float HELICOPTER_PITCH = 0.75f;
constexpr unsigned int MATERIAL_PLACE = 0xC;
constexpr unsigned char CELL_BLOCKED = 0xFD; // in the map of the ways

constexpr float SMALL_CAGE_SIZE = 5.0f; // dinosaurs below this fit in
constexpr float MEDIUM_CAGE_SIZE = 9.5f;
constexpr float START_HEIGHT = 20.0f;
constexpr float CARRY_HEIGHT = 20.0f;
constexpr float SPEED = 5.0f;
constexpr float GROUND_DISTANCE = 0.3f; // how deep the cage stands in the ground
constexpr float SLOW_DISTANCE = -2.5f;  // where it slows down before that
constexpr float ROPE_LENGTH = 30.0f;
constexpr float ROPE_WIDTH = 0.5f;

const char* GetCageModel(float size, const TCString& species)
{
	constexpr const char* SMALL = "Data/Models/Cage_Sm";
	constexpr const char* MEDIUM = "Data/Models/Cage_Md";
	constexpr const char* LARGE = "Data/Models/Cage_Lg";
	const auto is = [&species](const char* name) { return species.CompareNoCase(name, -1) == 0; };
	if (size < SMALL_CAGE_SIZE)
		return SMALL;
	if (size < MEDIUM_CAGE_SIZE)
		return is("pachy") ? SMALL : is("camara") ? LARGE : MEDIUM;
	return is("para") || is("edmont") ? MEDIUM : LARGE;
}

// False if there is no such bone.
bool SetLocator(ALocator& locator, AAnimatableObject& object, const TCString& boneName)
{
	const Toshi::TSkeletonBone* bone = object.GetBoneByName(boneName);
	if (!bone)
		return false;
	AModelInstanceData* model = object.GetModelInstance();
	Toshi::TSkeleton& skeleton = *model->GetSequence()->GetModelInstance()->GetSkeletonInstance()->GetSkeleton();
	for (int i = 0; i < skeleton.GetBoneCount(); ++i)
	{
		if (skeleton.GetBone(i) == bone)
		{
			locator.SetLocator(model, i);
			return true;
		}
	}
	return false;
}

const Toshi::THeightField& GetHeightField()
{
	return *AParkManager::GetTerrain()->GetHeightField();
}

float GetGround(const TVector3& position)
{
	return -GetHeightField().GetHeight(static_cast<unsigned int>(static_cast<int>(position.x)),
	                                   static_cast<unsigned int>(static_cast<int>(position.z)));
}

// 1 except near the ground; `distance` is negative above it.
float GetSlowness(float distance)
{
	if (distance <= SLOW_DISTANCE)
		return 1.0f;
	const float closeness = -(distance / SLOW_DISTANCE * 0.9f + 0.1f) + 1.0f;
	return std::max(1.0f - closeness * closeness, 0.1f);
}

void KeepOnTerrain(TVector3& position)
{
	TMath::Clip(position.x, 1.0f, static_cast<float>(GetHeightField().GetFieldSizeX()) + -2.0f);
	TMath::Clip(position.z, 1.0f, static_cast<float>(GetHeightField().GetFieldSizeZ()) + -2.0f);
}

// A place at least 4 away from the edge.
unsigned int KeepInside(float position, unsigned int size)
{
	const int place = static_cast<int>(position);
	const int end = static_cast<int>(size);
	return static_cast<unsigned int>(place < 4 ? 4 : place < end - 4 ? place : end - 5);
}

ACamera& GetCamera()
{
	return *ACameraManager::GetCameraManager()->GetActiveCamera();
}

// The height stays.
void MoveCamera(const TVector3& target, float height)
{
	GetCamera().SetFocalPoint(TVector3(target.x, height, target.z), true);
}

void SetHint(const TLString& text)
{
	jpog::GetRootStateController().GetCurrentHUDState().SetHintMessage(text, 0.0f);
}

} // namespace

// It needs a dinosaur.
TObject* TSTDCALL ADinoMoveState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ADinoMoveState::CreateObjectInPlace(void*)
{
	return nullptr;
}

ADinoMoveState::ADinoMoveState(AUnitDinosaur* dinosaur)
    : m_pDinosaur(dinosaur), m_vOriginalPosition(dinosaur->GetSteer().GetPosition())
{
	AAnimatableObjectCreateData data;
	data.SetModelName(
	    TCString(GetCageModel(dinosaur->GetTrait(TRAIT_SIZE), dinosaur->GetTypeInfo()->GetTypeName().GetCString())));
	m_pCage = new AAnimatableObject();
	m_pCage->Create(data, jpog::GetSceneNode());
	m_pCage->SetVisible(true);
	m_pCage->SetRender(true, false);
	m_pCage->SetUpdateModel(true);
	m_pCage->SetAutoBlend(false);
	m_pCage->SetFacingDirect(dinosaur->GetSteer().GetFacingDir());
	MoveCamera(jpog::GetTarget()->GetTargettedTerrain(), GetCamera().GetFocalPoint().y);
}

ADinoMoveState::~ADinoMoveState()
{
	delete m_pCage;
}

// The camera stays while the cage comes and is put down.
bool ADinoMoveState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	return (m_ePhase != PHASE_CARRYING && m_ePhase != PHASE_LEAVING) || AScrollingState::ProcessInput(event, map);
}

bool ADinoMoveState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_CANCEL:
	case AGUICommands::COMMAND_BACK:
		if (!IsDone())
			RemoveSelf();
		return true;
	case AGUICommands::COMMAND_PLACE:
		if (!m_bIsValid)
		{
			ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
		}
		else if (!IsDone())
		{
			m_ePhase = PHASE_PUTTING_DOWN;
			SetHint(TLString());
			AParkManager::GetTerrainSelection()->Activate(false);
		}
		return true;
	default:
		return AGameState::ProcessCommand(command, widget);
	}
}

bool ADinoMoveState::OnUpdate(float deltaTime)
{
	const bool result = AScrollingState::OnUpdate(deltaTime);
	TVector3 dinosaurBone;
	m_oDinosaurBone.GetTranslate(dinosaurBone);
	const TVector3 facing = m_pDinosaur->GetSteer().GetFacingDir();
	m_pCage->SetFacingDirect(facing);

	TVector3 place = jpog::GetTarget()->GetTargettedTerrain();
	switch (m_ePhase)
	{
	case PHASE_LOWERING:
		LowerCage(deltaTime, dinosaurBone);
		break;
	case PHASE_LIFTING:
	case PHASE_PUTTING_DOWN:
		LiftOrPutDown(deltaTime, dinosaurBone, place);
		break;
	case PHASE_CARRYING:
		Carry(deltaTime, dinosaurBone, place);
		break;
	case PHASE_LEAVING:
		if (!Leave(deltaTime, dinosaurBone))
		{
			RemoveSelf();
			return result;
		}
		break;
	}

	if (m_pRope)
	{
		TVector3 ropeEnd;
		m_oRopeEnd.GetTranslate(ropeEnd);
		m_pRope->ResetPoints();
		m_pRope->AddPoint(ropeEnd);
		ropeEnd.y = -ROPE_LENGTH + ropeEnd.y;
		m_pRope->AddPoint(ropeEnd);
	}
	SetHelicopterSoundPos(m_vCagePosition);
	m_pCage->Update(deltaTime, nullptr, m_vCagePosition, facing, 1.0f, 1.0f, 0.001f, 2.0f);
	auto* scene = static_cast<Toshi::TScene*>(
	    jpog::GetRenderInterface()->GetSystemResource(Toshi::TRenderInterface::SYSRESOURCE_SCENE));
	scene->Begin();
	m_pCage->GetModelInstance()->GetSequence()->GetModelInstance()->Update(deltaTime);
	scene->End();

	if (m_ePhase == PHASE_CARRYING)
	{
		AParkManager::GetTerrainSelection()->AddUIFootPrint(
		    KeepInside(place.x, GetHeightField().GetFieldSizeX()),
		    KeepInside(place.z, GetHeightField().GetFieldSizeZ()), ATerrainSelection::UIROT_0, 4.0f,
		    m_bIsValid ? TVector3(1.0f, 1.0f, 1.0f) : ATerrainSelection::sm_vInvalidCol,
		    jpog::GetGameMaterial(MATERIAL_PLACE));
	}
	return result;
}

void ADinoMoveState::LowerCage(float deltaTime, const TVector3& dinosaurBone)
{
	CheckIfAwake();
	const float base = GetCageBase().y;
	const float ground = GetGround(m_vCagePosition);
	const float distance = base + -ground;
	const bool isAboveGround = base < GROUND_DISTANCE + ground;
	if (!m_bIsDoorMoving && isAboveGround)
		m_vCagePosition.y = GetSlowness(distance) * (SPEED * deltaTime) + m_vCagePosition.y;
	else
		m_vCagePosition.y = -(distance + -GROUND_DISTANCE) + m_vCagePosition.y;
	if (m_bHasHook)
	{
		TVector3 hook;
		m_oHook.GetTranslate(hook);
		m_vCagePosition.x = -(-dinosaurBone.x + hook.x) + m_vCagePosition.x;
		m_vCagePosition.z = -(-dinosaurBone.z + hook.z) + m_vCagePosition.z;
	}
	MoveCage(dinosaurBone);

	const float volume = -((-30.0f + ground) * 0.05f) + 1.0f;
	if (volume > 0.0f)
		SetHelicopterSoundVol(std::min(volume, 1.0f));
	if (m_bIsDoorMoving)
	{
		if (!m_pCage->IsAnimStatePlaying(OBJECT_ANIM_VHC, true))
			m_ePhase = PHASE_LIFTING;
	}
	else if (!isAboveGround)
	{
		PlayDoorAnimation("door_dn", true);
		m_bIsDoorMoving = true;
		m_pDinosaur->EnableShadow(false);
	}
}

void ADinoMoveState::LiftOrPutDown(float deltaTime, const TVector3& dinosaurBone, TVector3& position)
{
	const float base = GetCageBase().y;
	const float ground = GetGround(m_vCagePosition);
	const float distance = base + -ground;
	const float step = SPEED * deltaTime * GetSlowness(distance);
	if (m_ePhase == PHASE_PUTTING_DOWN)
	{
		if (base < ground + GROUND_DISTANCE)
		{
			m_vCagePosition.y = step + m_vCagePosition.y;
		}
		else
		{
			m_vCagePosition.y = -(distance + -GROUND_DISTANCE) + m_vCagePosition.y;
			PlayDoorAnimation("door_up", true);
			m_bIsDoorMoving = true;
			m_pDinosaur->SetUnitStuck(false);
			m_ePhase = PHASE_LEAVING;
		}
	}
	else if (base > ground + -CARRY_HEIGHT)
	{
		m_vCagePosition.y = -step + m_vCagePosition.y;
	}
	else
	{
		StartCarrying(position);
	}
	MoveCage(dinosaurBone);
	position = GetHangingPosition(dinosaurBone);
	if (!m_bHasHook)
		position.y = base;
	KeepOnTerrain(position);
	m_pDinosaur->SetAnimatableTranslateDirect(position);
}

void ADinoMoveState::StartCarrying(const TVector3& target)
{
	const float cameraHeight = GetCamera().GetFocalPoint().y;
	m_ePhase = PHASE_CARRYING;
	SetHint(Toshi::TSystem::GetLocale()->Get(TEXT_CARRYING));
	ACameraManager::GetCameraManager()->SetCameraType(&AWorldCamera::m_sClass);
	GetCamera().GotoMaxHeight();
	MoveCamera(target, cameraHeight);
}

void ADinoMoveState::Carry(float deltaTime, const TVector3& dinosaurBone, TVector3& position)
{
	CheckIfAwake();
	AParkManager::GetTerrain()->SafeGetHeightPositionSet(position);
	position.y = std::min(position.y, 0.0f); // not below the water
	const float base = GetCageBase().y;
	m_vCagePosition.y = -(-position.y + base + CARRY_HEIGHT) + m_vCagePosition.y;
	m_vCagePosition.x = position.x;
	m_vCagePosition.z = position.z;
	MoveCage(dinosaurBone);
	if (m_bHasHook)
		position = GetHangingPosition(dinosaurBone);
	else
		position.y = base;
	KeepOnTerrain(position);
	m_pDinosaur->SetAnimatableTranslateDirect(position);
	m_pDinosaur->Imp_UpdateAesthetics(deltaTime);
	m_bIsValid = IsPositionValid(position);
}

bool ADinoMoveState::Leave(float deltaTime, const TVector3& dinosaurBone)
{
	const float ground = GetGround(m_vCagePosition);
	if (m_bIsDoorMoving)
	{
		if (!m_pCage->IsAnimStatePlaying(OBJECT_ANIM_VHC, true))
			m_bIsDoorMoving = false;
		m_vCagePosition.y = -(-GROUND_DISTANCE + (-ground + GetCageBase().y)) + m_vCagePosition.y;
	}
	else
	{
		const float distance = -ground + m_vCagePosition.y;
		const float speed = distance >= -14.0f ? 1.0f : 1.0f + -(14.0f + distance) * 0.2f; // faster and faster
		m_vCagePosition.y = m_vCagePosition.y + -(speed * (SPEED * deltaTime));
	}
	MoveCage(dinosaurBone);
	const float volume = -((-m_vCagePosition.y + ground + -16.0f) * 0.02f) + 1.0f;
	if (volume < 1.0f)
		SetHelicopterSoundVol(std::max(volume, 0.0f));
	if (m_bHasHook)
	{
		TVector3 position = GetHangingPosition(dinosaurBone);
		position.y = m_pDinosaur->GetSteer().GetPosition().y;
		KeepOnTerrain(position);
		m_pDinosaur->SetPosition(position);
	}
	return m_vCagePosition.y > -50.0f + -ground; // so not 50 above the ground
}

void ADinoMoveState::OnInsertion()
{
	AGameState::OnInsertion();
	AParkManager::GetParkManager()->Pause(true);
	GetHUDState().SetHUD(HUD_COMPONENTS);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CANCEL, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_NONE);
	m_ePhase = PHASE_LOWERING;
	m_bIsAwake = false;

	m_vCagePosition = m_pDinosaur->GetSteer().GetPosition();
	m_vCagePosition.y = -START_HEIGHT + m_vCagePosition.y;
	m_pCage->SetTranslateDirect(m_vCagePosition);
	SetLocator(m_oCageBase, *m_pCage, "bld_loc1");
	TCString hook("Cage_");
	hook.Concat(m_pDinosaur->GetTypeInfo()->GetTypeName().GetCString(), -1);
	if (SetLocator(m_oHook, *m_pCage, hook))
		m_bHasHook = true;
	SetLocator(m_oRopeEnd, *m_pCage, "bld_loc2");
	if (!SetLocator(m_oDinosaurBone, *m_pDinosaur->GetAnimatableObject(), "d"))
		m_oDinosaurBone.SetLocator(m_pDinosaur->GetAnimatableObject()->GetModelInstance(), 0);
	PlayDoorAnimation("door_up", AAnimationRef::DEFAULT_NOTIFY_MODE);

	ASoundManager& sounds = *ASoundManager::GetInstance();
	m_iSoundChannel = sounds.PlaySound3D(SOUND_HELICOPTER, GetCamera().GetFocalPoint(), 1, 1.0f);
	sounds.SetVolume(m_iSoundChannel, 0.0f);
	sounds.SetPitch(m_iSoundChannel, HELICOPTER_PITCH);
	sounds.SetPaused(m_iSoundChannel, false);

	m_pRope = jpog::GetParticleSystem()->CreateRopeParticles();
	if (m_pRope)
	{
		m_pRope->SetRopeWidth(ROPE_WIDTH);
		m_pRope->ResetPoints();
		TVector3 ropeEnd;
		m_oRopeEnd.GetTranslate(ropeEnd);
		m_pRope->AddPoint(ropeEnd);
		ropeEnd.y = -ROPE_LENGTH + ropeEnd.y;
		m_pRope->AddPoint(ropeEnd);
	}

	AFeatureInfo& features = jpog::GetFeatureInfo();
	const Toshi::TPCString save = Toshi::TSystem::GetCStringPool()->Get("SaveGame");
	const Toshi::TPCString load = Toshi::TSystem::GetCStringPool()->Get("LoadGame");
	m_bWasSaveAllowed = features.IsFeatureAllowed(save);
	m_bWasLoadAllowed = features.IsFeatureAllowed(load);
	features.SetFeatureAllowed(save, false);
	features.SetFeatureAllowed(load, false);
	m_oFeatureLock.Lock();

	Toshi::TGUIScreen& screen = *jpog::GetGUIScreen();
	screen.SetPointerPosition(screen.GetWidth() / 2, screen.GetHeight() * 3 / 4);
}

void ADinoMoveState::OnRemoval()
{
	if (!IsDone())
	{
		m_pDinosaur->SetPosition(m_vOriginalPosition);
		GetCamera().SetFocalPoint(m_vOriginalPosition, false);
	}
	AParkManager::GetTerrainSelection()->Activate(false);
	AParkManager::GetParkManager()->Pause(false);
	ASoundManager::GetInstance()->StopSound(m_iSoundChannel);
	m_iSoundChannel = -1;
	if (m_pRope)
	{
		jpog::GetParticleSystem()->StopParticles(m_pRope);
		m_pRope = nullptr;
	}
	m_pDinosaur->EnableShadow(true);

	AFeatureInfo& features = jpog::GetFeatureInfo();
	features.SetFeatureAllowed(Toshi::TSystem::GetCStringPool()->Get("SaveGame"), m_bWasSaveAllowed);
	features.SetFeatureAllowed(Toshi::TSystem::GetCStringPool()->Get("LoadGame"), m_bWasLoadAllowed);
	m_oFeatureLock.Unlock();
	AGameState::OnRemoval();
}

void ADinoMoveState::OnActivate()
{
	AScrollingState::OnActivate();
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CANCEL, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_NONE);
}

void ADinoMoveState::OnDeactivate()
{
	AScrollingState::OnDeactivate();
}

void ADinoMoveState::OffsetPosition(TVector3&, const TVector3&)
{
}

void ADinoMoveState::SetHelicopterSoundPos(const TVector3& position)
{
	ASoundManager::GetInstance()->SetPosition(m_iSoundChannel, position);
}

void ADinoMoveState::SetHelicopterSoundVol(float volume)
{
	ASoundManager::GetInstance()->SetVolume(m_iSoundChannel, volume);
}

bool ADinoMoveState::IsPositionValid(const TVector3& position)
{
	if (!(position.x >= 0.0f && position.z >= 0.0f))
		return false;
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.z);
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	if (x >= static_cast<int>(GetHeightField().GetFieldSizeX()) ||
	    z >= static_cast<int>(GetHeightField().GetFieldSizeZ()))
		return false;
	const ASteerManager& steers = *ASteerManager::GetSteerManager();
	const int cellX = TMath::FloorToInt(position.x * steers.GetOOLandScale());
	const int cellZ = TMath::FloorToInt(position.z * steers.GetOOLandScale());
	const auto terrainX = static_cast<unsigned int>(x);
	const auto terrainZ = static_cast<unsigned int>(z);
	return steers.GetBytePassabilityRaw(cellZ * static_cast<int>(steers.GetLandSizeX()) + cellX, 0) < CELL_BLOCKED &&
	       !terrain.IsBuilding(terrainX, terrainZ) && !terrain.IsWater(terrainX, terrainZ);
}

void ADinoMoveState::PlayDoorAnimation(const char* name, bool isNotified)
{
	m_pCage->PlayAnimExplicit(OBJECT_ANIM_VHC, name, AAnimationRef::DEFAULT_ANIM_WEIGHT,
	                          AAnimationRef::DEFAULT_ANIM_SPEED, AAnimationRef::DEFAULT_ANIM_LOOP, isNotified,
	                          AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                          AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	                          AAnimationRef::DEFAULT_ANIM_END);
}

void ADinoMoveState::MoveCage(const TVector3& dinosaurBone)
{
	TVector3 position = m_vCagePosition;
	OffsetPosition(position, dinosaurBone);
	m_pCage->SetTranslateDirect(position);
}

TVector3 ADinoMoveState::GetCageBase()
{
	TVector3 base;
	m_oCageBase.GetTranslate(base);
	return base;
}

TVector3 ADinoMoveState::GetHangingPosition(const TVector3& dinosaurBone)
{
	TVector3 position = m_pDinosaur->GetSteer().GetPosition();
	if (m_bHasHook)
	{
		TVector3 hook;
		m_oHook.GetTranslate(hook);
		position.x = -dinosaurBone.x + hook.x + position.x;
		position.y = -dinosaurBone.y + hook.y + position.y;
		position.z = -dinosaurBone.z + hook.z + position.z;
	}
	return position;
}

void ADinoMoveState::CheckIfAwake()
{
	if (!m_bIsAwake && !m_pDinosaur->GetAnimatableObject()->IsAnimStatePlaying(OBJECT_ANIM_SLEEP, true))
		m_bIsAwake = true;
}

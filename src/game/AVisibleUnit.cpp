#include "game/AVisibleUnit.h"

#include "game/AAccessor.h"
#include "game/AAnimBreakpoint.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimatableObjectType.h"
#include "game/AGeomTemplate.h"
#include "game/AGeomTemplateInstance.h"
#include "game/AModel.h"
#include "game/ANamedAnimation.h"
#include "game/AParam.h"
#include "game/AResearchItem.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnitComponent.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitTraits.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TResource.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMatrix44;
using Toshi::TNodeList;
using Toshi::TNodeWrapper;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TResource;
using Toshi::TSphere;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AVisibleUnit, AUnit)

namespace
{

constexpr unsigned int FLAG_HASH_EXCLUDE = 0x10;
constexpr unsigned int FLAG_CACHED_MODEL = 0x100000;
constexpr unsigned int FLAG_PERCEPTION = 0x400000; // for the neural net, which doesn't use it

// Traits of all units. The class adds ten after them.
constexpr int NUM_UNIT_TRAITS = TRAIT_DECAY_TIME + 1;
constexpr int NUM_TRAITS = TRAIT_TURN_SPEED + 1;

Toshi::TGFXFileInstanceObject* GetModel(const AAnimatableObject& object)
{
	return const_cast<AAnimatableObject&>(object).GetModelInstance()->GetSequence();
}

// How fast the animations play at one of the speeds.
float LoadSpeedScale(AUnitFactoryUnitType& type, unsigned int speedTrait)
{
	float animationSpeed = 1.0f;
	float speed = 1.0f;
	if (type.GetUnitAttribute(animationSpeed, AUnitTraits::GetTraitString(TRAIT_ANIMATION_SPEED), "Traits") &&
	    type.GetUnitAttribute(speed, AUnitTraits::GetTraitString(speedTrait), "Traits") && speed > 0.0f)
		return animationSpeed / speed;
	return 1.0f;
}

constexpr float FRAME_RATE = 30.0f; // of the animations

// What AAnimBreakpoint::GetTypeForName gives.
enum : unsigned char
{
	BREAKPOINT_FOOTSTEP = 1,
	BREAKPOINT_SOUND
};

// "SFX_NAME { animname = walk_lp; framenum = 5; volume = 1; pitch = 1; }"
struct SoundEntry
{
	bool Read(const PProperties::PProperty& property)
	{
		const PProperties* properties = property.GetValue()->GetProperties();
		if (!properties || property.GetName().GetString().GetCString().Compare("SFX", 3) != 0)
			return false;
		sound = ASoundManager::FindSampleByEnumName(property.GetName().GetName());
		if (sound == -1)
			return false;
		TPCString name;
		if (!AUnitFactoryUnitType::GetUnitAttribute(name, "animname", properties))
			return false;
		animation = name.GetCString();
		state = AAnimatableObjectType::FindState(animation); // which it cuts off
		if (state == OBJECT_ANIM_COUNT || !AUnitFactoryUnitType::GetUnitAttribute(frame, "framenum", properties))
			return false;
		AUnitFactoryUnitType::GetUnitAttribute(volume, "volume", properties);
		Toshi::TMath::Clip(volume, 0.1f, 5.0f);
		AUnitFactoryUnitType::GetUnitAttribute(pitch, "pitch", properties);
		Toshi::TMath::Clip(pitch, 0.1f, 5.0f);
		return true;
	}
	void FillParams(AParams& data) const
	{
		data.SetParam(0, AParam(sound));
		data.SetParam(1, AParam(volume));
		data.SetParam(2, AParam(pitch));
	}

	int sound = -1;
	OBJECT_ANIM_STATES state = OBJECT_ANIM_COUNT;
	TCString animation;
	int frame = 0;
	float volume = 1.0f;
	float pitch = 1.0f;
};

void AddBreakpoint(AAnimatableObject& object, const SoundEntry& entry, unsigned char type, const AParams& data,
                   const AAnimFnPtrWrapper& callback)
{
	AAnimBreakpoint breakpoint;
	breakpoint.SetBPData(type, static_cast<float>(entry.frame) / FRAME_RATE, data, callback);
	object.AddAnimBreakpoint(entry.state, entry.animation, &breakpoint);
}

} // namespace

AVisibleUnit::AVisibleUnit()
    : m_pAnimatableObject(nullptr), m_eSimLOD(), m_apComponents(nullptr), m_iNumComponents(0),
      m_eHashException(static_cast<AUnitHashException>(1)), m_pHashRef(nullptr), m_uiHashTime(0),
      m_pPerception(nullptr), m_uiSatisfiedDrives(0), m_bIsGeomOld(true), m_pCollisionGeom(nullptr),
      m_bAutoSerialiseComponents(true)
{
}

AVisibleUnit::~AVisibleUnit()
{
	delete m_pCollisionGeom;
	delete m_pAnimatableObject;
	delete m_pPerception;
}

void AVisibleUnit::SetSimLOD(AUnitLOD lod)
{
	if (lod == m_eSimLOD)
		return;
	const AUnitLOD oldLOD = m_eSimLOD;
	m_eSimLOD = lod;
	m_pSteer->SetLOD(oldLOD, lod);
	OnLODChange();
}

AUnit::AUnitLOD AVisibleUnit::GetSimLOD() const
{
	return m_eSimLOD;
}

unsigned char AVisibleUnit::GetCurrentDrive() const
{
	return 0;
}

bool AVisibleUnit::DoesSatisfyDrive(unsigned char drive) const
{
	return ((1u << (drive & 0x1F)) & m_uiSatisfiedDrives) != 0;
}

bool AVisibleUnit::DoesSatisfyAnyDrives(unsigned char) const
{
	return m_uiSatisfiedDrives != 0;
}

void AVisibleUnit::SetAnimatableTranslateDirect(const TVector3& position)
{
	if (m_pAnimatableObject)
		m_pAnimatableObject->SetTranslateDirect(position);
	AUnit::SetAnimatableTranslateDirect(position);
}

void AVisibleUnit::SetSize(float size)
{
	m_pAnimatableObject->SetModelSize(size);
}

void AVisibleUnit::SetSizeDeltaIncr(float delta, float limit)
{
	m_pAnimatableObject->SetModelSizeDeltaIncr(delta, limit);
}

void AVisibleUnit::SetSizeDeltaDecr(float delta, float limit)
{
	m_pAnimatableObject->SetModelSizeDeltaDecr(delta, limit);
}

void AVisibleUnit::SetUnitHashRef(AUnitHashRef* ref)
{
	m_pHashRef = ref;
}

void AVisibleUnit::SetHashTimeStamp(unsigned int time)
{
	m_uiHashTime = time;
}

JPOG_CONST_RESULT unsigned int AVisibleUnit::GetHashTimeStamp() const
{
	return m_uiHashTime;
}

AUnitHashRef* AVisibleUnit::GetUnitHashRef() const
{
	return m_pHashRef;
}

AUnitNNPerception* AVisibleUnit::GetNNPerception() const
{
	return m_pPerception;
}

bool AVisibleUnit::IsHashExclude() const
{
	return (m_uiFlags & FLAG_HASH_EXCLUDE) != 0;
}

AUnit::AUnitHashException AVisibleUnit::SetHashException(AUnitHashException exception)
{
	const AUnitHashException old = m_eHashException;
	m_eHashException = exception;
	return old;
}

bool AVisibleUnit::IsHashException() const
{
	return m_eHashException != AUnitHashException();
}

int AVisibleUnit::GetTraitIndex(const TCString& name)
{
	for (int i = NUM_UNIT_TRAITS; i < NUM_TRAITS; ++i)
	{
		const char* trait = AUnitTraits::GetTraitStringDirect(static_cast<ETRAIT_TYPES>(1),
		                                                      static_cast<unsigned int>(i - NUM_UNIT_TRAITS));
		if (name.CompareNoCase(trait, -1) == 0)
			return i;
	}
	return AUnit::GetTraitIndex(name);
}

int AVisibleUnit::GetNumTraits() const
{
	return NUM_TRAITS;
}

const AGeom* AVisibleUnit::GetCollisionGeom()
{
	// Models have another axis up than the shapes.
	static const TMatrix44 s_oToShapes(-1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f,
	                                   0.0f, 0.0f, 1.0f);
	if (m_bIsGeomOld)
	{
		m_bIsGeomOld = false;
		TMatrix44 transform;
		GetModel(*m_pAnimatableObject)->GetTransformObject()->GetLocalMatrix(transform);
		transform.Multiply(s_oToShapes);
		m_pCollisionGeom->SetTransform(transform);
		m_pCollisionGeom->UpdateGeom();
	}
	return m_pCollisionGeom;
}

void AVisibleUnit::RefreshCollisionGeom()
{
	m_bIsGeomOld = true;
}

bool AVisibleUnit::Serialise(ASaveData& data)
{
	AUnit::Serialise(data);
	data.PutValue("AutoSerialiseComponents", m_bAutoSerialiseComponents);
	if (m_bAutoSerialiseComponents)
		SerialiseComponents(data);
	return true;
}

bool AVisibleUnit::Deserialise(ASaveData& data)
{
	AUnit::Deserialise(data);
	bool isOn; // the original ignores it
	data.GetValue("AutoSerialiseComponents", isOn);
	if (m_bAutoSerialiseComponents)
		DeserialiseComponents(data);
	return true;
}

void AVisibleUnit::PostDeserialiseLink()
{
	AUnit::PostDeserialiseLink();
	PostDeserialiseLinkComponents();
}

void AVisibleUnit::SetLightingNode(Toshi::TLightingNode* node)
{
	if (Toshi::TGFXFileInstanceObject* model = GetModel(*m_pAnimatableObject))
		model->GetTransformObject()->SetParent(node);
}

bool AVisibleUnit::OnCreate()
{
	AUnit::OnCreate();
	LoadAnimationModels(nullptr);
	if (m_pAnimatableObject)
		m_pAnimatableObject->SetVisible(true);
	LoadBreakPointDataFromIni();
	SetAnimBreakpoints();

	unsigned int flags = 0;
	m_pTypeInfo->GetUnitAttribute(flags, "UnitFlags", "Flags");
	m_pPerception = new AUnitNNPerception;
	m_pPerception->Create(TCString(m_pTypeInfo->GetTypeName().GetCString().GetString(0)),
	                      (flags & FLAG_PERCEPTION) != 0);

	InitialLoadSteeringObject(GetSteerClass());
	SetSpeedMode(SETMODE_MODIFIER, 1.0f, false);
	LoadINX();
	CreateCollisionGeom();
	return true;
}

void AVisibleUnit::OnPostCreate()
{
	AUnit::OnPostCreate();
	for (int i = 0; i < m_iNumComponents; ++i)
		GetComponent(i)->OnPostCreate();
}

void AVisibleUnit::OnDestroy()
{
	StopAllLoopSounds();
	SetControl(false);
	SetMovement(false);
	SetAesthetics(false);
	AUnit::OnDestroy();
}

void AVisibleUnit::SetVisible(bool isVisible)
{
	m_pAnimatableObject->SetVisible(isVisible);
	m_pAnimatableObject->SetRender(isVisible, false);
}

void AVisibleUnit::SetRender(bool isRendered)
{
	const bool wasRendered = m_pAnimatableObject->IsRender();
	m_pAnimatableObject->SetRender(isRendered, false);
	if (isRendered != wasRendered)
		OnRenderChange(isRendered);
}

void AVisibleUnit::GenSoundCallback(const AAnimBreakpoint* breakpoint)
{
	if (!m_pAnimatableObject->IsRender())
		return;
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const AParams& data = breakpoint->GetUserData(); // the sound, its volume and maybe its pitch
	const float pitch =
	    data.NumParams() == 3 ? data.GetParam(2).GetFloat() : jpog::GetGameRandom().GetFloat2() * 0.2f + 1.0f;
	const int sound = data.GetParam(0).GetInt32();
	const int channel = sounds.PlaySound3D(sound, m_pSteer->GetPosition(), 1, 1.0f);
	if (channel < 0)
		return;
	sounds.SetVolume(channel, data.GetParam(1).GetFloat());
	sounds.SetPitch(channel, pitch);
	sounds.SetPaused(channel, false);
	if (ASoundManager::IsLoopingSample(sound))
		AddLoopSound(channel);
}

void AVisibleUnit::SetResearchUpgradeEffect(AResearchItem* item, bool isSet)
{
	AAccessorCollection collection;
	FillAccessorCollection(collection);
	collection.AccessSet(item->GetName(), PPropertyValue(isSet));
}

void AVisibleUnit::RipUnitAttach(const AAnimBreakpoint*)
{
}

void AVisibleUnit::PlayAnimTargetCallback(const AAnimBreakpoint*)
{
}

void AVisibleUnit::FillAccessorCollection(AAccessorCollection& collection)
{
	collection.AddTable(GetAccessorTable(), this);
	for (int i = 0; i < m_iNumComponents; ++i)
		collection.AddTable(m_apComponents[i]->GetAccessorTable(), m_apComponents[i]);
}

const TSphere& AVisibleUnit::GetBoundingSphere() const
{
	m_oBoundingSphere.Set(m_pSteer->GetPosition(),
	                      GetModel(*m_pAnimatableObject)->GetGFXFile()->GetModel()->GetCoarseBoundingRadius());
	return m_oBoundingSphere;
}

bool AVisibleUnit::HashTimeStampCheck(unsigned int time)
{
	if (time == m_uiHashTime)
		return false;
	m_uiHashTime = time;
	return true;
}

AAnimatableObject* AVisibleUnit::GetAnimatableObject() const
{
	return m_pAnimatableObject;
}

bool AVisibleUnit::LoadAnimationModels(const TCString* modelName)
{
	AAnimatableObjectCreateData data;
	unsigned int flags;
	if (m_pTypeInfo->GetUnitAttribute(flags, "UnitFlags", "Flags"))
		data.SetCached((flags & FLAG_CACHED_MODEL) != 0);
	TResource* parent = GetSceneGraphNode(SHADOW_DEFAULT);
	if (!m_pAnimatableObject)
		m_pAnimatableObject = new AAnimatableObject;

	TPCString typeModel;
	if (!modelName)
		m_pTypeInfo->GetUnitAttribute(typeModel, "Model", "Animations");
	TCString path;
	path.Format("%s%s", "Data/Models/", (modelName ? *modelName : typeModel.GetCString()).GetString(0));
	data.SetModelName(path);
	data.SetWalkAnimSpeed(LoadBaseWalkSpeedScale());
	data.SetRunAnimSpeed(LoadBaseRunSpeedScale());
	data.SetUnitName(TCString(m_pTypeInfo->GetTypeName().GetCString().GetString(0)));

	AFadeDist::Type fadeType = AFadeDist::TYPE_BUILDING;
	if (!IsBuilding())
	{
		if (IsActiveUnit())
			fadeType = AFadeDist::TYPE_DINO;
		else if (IsVisitor() || IsStaff())
			fadeType = AFadeDist::TYPE_VISITOR;
		else if (IsVehicle())
			fadeType = AFadeDist::TYPE_VEHICLE;
	}
	data.SetFadeType(fadeType);
	m_pAnimatableObject->Create(data, parent);

	int skin = 0;
	if (m_pTypeInfo->GetUnitAttribute(skin, "Skin", "Animations"))
		m_pAnimatableObject->SetSingleMaterial(skin);
	return true;
}

float AVisibleUnit::LoadBaseWalkSpeedScale()
{
	return LoadSpeedScale(*m_pTypeInfo, TRAIT_WALK_SPEED);
}

float AVisibleUnit::LoadBaseRunSpeedScale()
{
	return LoadSpeedScale(*m_pTypeInfo, TRAIT_RUN_SPEED);
}

void AVisibleUnit::DestroyAnimationModels()
{
	delete m_pAnimatableObject;
	m_pAnimatableObject = nullptr;
}

void AVisibleUnit::ForceAnimationPositionUpdate()
{
	if (!m_pAnimatableObject)
		return;
	const TVector3 position = m_pSteer->GetPosition();
	const TVector3 facing = m_pSteer->GetFacingDir();
	m_pAnimatableObject->SetTranslateDirect(position);
	m_pAnimatableObject->SetFacingDirect(facing);
	m_pAnimatableObject->UpdateAllBones();
}

TResource* AVisibleUnit::GetSceneGraphNode(ShadowType shadow)
{
	bool hasShadow;
	int kind;
	GetSceneGraphType(hasShadow, kind);
	if (shadow != SHADOW_DEFAULT)
		hasShadow = shadow == SHADOW_ON;
	return jpog::GetSceneNode(hasShadow, kind);
}

void AVisibleUnit::MoveUnderSceneGraphNode(TResource* node)
{
	GetModel(*m_pAnimatableObject)->GetTransformObject()->SetParent(node);
}

void AVisibleUnit::SetToAutoRunMode(SetModeType type)
{
	SetSpeedMode(type, GetAutoRunSpeedModifier(), true);
}

void AVisibleUnit::SetToAutoWalkMode(SetModeType type)
{
	SetSpeedMode(type, GetAutoWalkSpeedModifier(), false);
}

void AVisibleUnit::SetToRunMode(SetModeType type, float modifier)
{
	SetSpeedMode(type, modifier, true);
}

void AVisibleUnit::SetToWalkMode(SetModeType type, float modifier)
{
	SetSpeedMode(type, modifier, false);
}

void AVisibleUnit::SetSpeedMode(SetModeType type, float modifier, bool isRunning)
{
	m_pAnimatableObject->SetMoveMode(isRunning);
	if (!isRunning)
	{
		// The modifier is one of the running speed.
		const float walkSpeed = m_pAnimatableObject->GetWalkAnimSpeed();
		modifier = walkSpeed < Toshi::TMath::FLOATEPSILON
		               ? 0.0f
		               : m_pAnimatableObject->GetRunAnimSpeed() / walkSpeed * modifier;
	}
	m_pSteer->SetSpeedModifier(modifier);
	if (type == SETMODE_DESIRED)
		m_pSteer->SetToCurrentFullDesiredSpeed();
	else if (type == SETMODE_DIRECT)
		m_pSteer->SetToCurrentFullSpeed();
}

void AVisibleUnit::AddComponent(AUnitComponent& component)
{
	auto** components = new AUnitComponent*[static_cast<std::size_t>(m_iNumComponents) + 1];
	std::copy_n(m_apComponents, m_iNumComponents, components);
	components[m_iNumComponents++] = &component;
	delete[] m_apComponents;
	m_apComponents = components;
}

void AVisibleUnit::AddNewComponent(const TClass& type)
{
	auto* component = static_cast<AUnitComponent*>(type.CreateObject());
	component->Initialise(*this, nullptr);
	component->OnPostCreate();
	AddComponent(*component);
}

int AVisibleUnit::GetNumComponents() const
{
	return m_iNumComponents;
}

int AVisibleUnit::GetComponentIndex(const TClass& type) const
{
	for (int i = 0; i < m_iNumComponents; ++i)
		if (m_apComponents[i]->IsA(type))
			return i;
	return -1;
}

AUnitComponent* AVisibleUnit::GetComponent(const TClass& type)
{
	return const_cast<AUnitComponent*>(static_cast<const AVisibleUnit*>(this)->GetComponent(type));
}

const AUnitComponent* AVisibleUnit::GetComponent(const TClass& type) const
{
	const int index = GetComponentIndex(type);
	return index == -1 ? nullptr : m_apComponents[index];
}

AUnitComponent* AVisibleUnit::GetComponentExactly(const TClass& type)
{
	return const_cast<AUnitComponent*>(static_cast<const AVisibleUnit*>(this)->GetComponentExactly(type));
}

const AUnitComponent* AVisibleUnit::GetComponentExactly(const TClass& type) const
{
	for (int i = 0; i < m_iNumComponents; ++i)
		if (m_apComponents[i]->IsExactly(type))
			return m_apComponents[i];
	return nullptr;
}

AUnitComponent* AVisibleUnit::GetComponent(int index)
{
	return m_apComponents[index];
}

const AUnitComponent* AVisibleUnit::GetComponent(int index) const
{
	return m_apComponents[index];
}

bool AVisibleUnit::ReplaceComponent(const TClass& type, AUnitComponent& component)
{
	for (int i = 0; i < m_iNumComponents; ++i)
	{
		if (m_apComponents[i]->IsExactly(type))
		{
			delete m_apComponents[i];
			m_apComponents[i] = &component;
			return true;
		}
	}
	return false;
}

void AVisibleUnit::GetComponents(const TClass& type, TNodeList<TNodeWrapper<AUnitComponent>>& components)
{
	for (int i = 0; i < m_iNumComponents; ++i)
		if (m_apComponents[i]->IsA(type))
			components.InsertTail(new TNodeWrapper<AUnitComponent>(m_apComponents[i]));
}

void AVisibleUnit::GetComponents(const TPCString&, TNodeList<TNodeWrapper<AUnitComponent>>&)
{
}

void AVisibleUnit::SerialiseComponents(ASaveData& data)
{
	data.PutValue("NumComponents", m_iNumComponents);
	for (int i = 0; i < m_iNumComponents; ++i)
	{
		AUnitComponent& component = *m_apComponents[i];
		const TCString name(component.GetClass().GetName());
		data.PutValue("ClassName", name);
		data.StartSubSection(name.GetString(0));
		component.Serialise(data);
		data.EndSubSection(name.GetString(0));
	}
}

void AVisibleUnit::DeserialiseComponents(ASaveData& data)
{
	int count = 0;
	data.GetValue("NumComponents", count);
	for (int i = 0; i < count; ++i)
	{
		TCString name;
		data.GetValue("ClassName", name);
		const TClass* type = TClass::Find(name.GetString(0), &AUnitComponent::m_sClass);
		auto* component = static_cast<AUnitComponent*>(type->CreateObject());
		component->Initialise(*this, m_pTypeInfo->GetProperties());
		data.StartSubSection(name.GetString(0));
		component->Deserialise(data);
		data.EndSubSection(name.GetString(0));
		AddComponent(*component);
	}
}

void AVisibleUnit::DeserialiseExistingComponents(ASaveData& data)
{
	int count;
	data.GetValue("NumComponents", count);
	for (int i = 0; i < m_iNumComponents; ++i)
	{
		TCString name;
		data.GetValue("ClassName", name);
		const char* section = m_apComponents[i]->GetClass().GetName();
		data.StartSubSection(section);
		m_apComponents[i]->Deserialise(data);
		data.EndSubSection(section);
	}
}

void AVisibleUnit::PostDeserialiseLinkComponents()
{
	for (int i = 0; i < m_iNumComponents; ++i)
		m_apComponents[i]->PostDeserialiseLink();
}

void AVisibleUnit::SetAutoSerialiseComponents(bool isOn)
{
	m_bAutoSerialiseComponents = isOn;
}

void AVisibleUnit::AddLoopSound(int channel)
{
	auto* sound = new jpog::LoopSound;
	sound->channel = channel;
	m_oLoopSounds.InsertTail(sound);
}

bool AVisibleUnit::SetHashing(bool isOn)
{
	const bool wasOn = IsHashing();
	m_uiFlags = isOn ? m_uiFlags | FLAG_HASHING : m_uiFlags & ~FLAG_HASHING;
	return wasOn;
}

bool AVisibleUnit::SetControl(bool isOn)
{
	const bool wasOn = IsControl();
	m_uiFlags = isOn ? m_uiFlags | FLAG_CONTROL : m_uiFlags & ~FLAG_CONTROL;
	return wasOn;
}

bool AVisibleUnit::SetMovement(bool isOn)
{
	const bool wasOn = IsMovement();
	m_uiFlags = isOn ? m_uiFlags | FLAG_MOVEMENT : m_uiFlags & ~FLAG_MOVEMENT;
	return wasOn;
}

bool AVisibleUnit::SetAesthetics(bool isOn)
{
	const bool wasOn = IsAesthetics();
	m_uiFlags = isOn ? m_uiFlags | FLAG_AESTHETICS : m_uiFlags & ~FLAG_AESTHETICS;
	return wasOn;
}

bool AVisibleUnit::SetHashExclude(bool isExcluded)
{
	const bool wasExcluded = IsHashExclude();
	if (wasExcluded != isExcluded)
		m_uiFlags ^= FLAG_HASH_EXCLUDE;
	return wasExcluded;
}

AUnitOrders* AVisibleUnit::StaticGetOrders()
{
	return AUnit::StaticGetOrders();
}

void AVisibleUnit::Imp_UpdateControl(float time)
{
	for (int i = 0; i < m_iNumComponents; ++i)
		m_apComponents[i]->UpdateControl(time);
}

bool AVisibleUnit::Imp_UpdateMovement(float time)
{
	if (!m_pSteer)
		return false;
	const bool result = m_pSteer->Update(time);
	RefreshCollisionGeom();
	return result;
}

void AVisibleUnit::Imp_UpdateAesthetics(float time)
{
	if (!m_pAnimatableObject)
		return;
	const TVector3 position = m_pSteer->GetPosition();
	const TVector3 facing = m_pSteer->GetFacingDir();
	const float turn = m_pSteer->GetAngularVelocity();
	const float speed = m_pSteer->GetSpeedRatio();
	const float turnSpeed = GetTrait(TRAIT_TURN_SPEED);
	const float minTurn = GetTrait(TRAIT_MIN_TURN);
	m_pAnimatableObject->Update(time, this, position, facing, turn, speed, turnSpeed, minTurn);
	if (m_pSteer->HasQuaternionOrientation())
	{
		Toshi::TQuaternion orientation;
		m_pSteer->GetOrientation(orientation);
		m_pAnimatableObject->SetQuatDirect(orientation);
		m_pAnimatableObject->SetTranslateDirect(position);
	}
}

void AVisibleUnit::DeleteComponents()
{
	for (int i = 0; i < m_iNumComponents; ++i)
		delete m_apComponents[i];
	delete[] m_apComponents;
	m_apComponents = nullptr;
	m_iNumComponents = 0;
}

void AVisibleUnit::LoadINX()
{
	LoadParticlesFromINX();
	LoadSoundBreakPointsFromINX();
}

void AVisibleUnit::CreateCollisionGeom()
{
	m_bIsGeomOld = true;
	m_pCollisionGeom = m_pTypeInfo->GetCollisionTemplate().CreateInstance(m_pAnimatableObject);
}

void AVisibleUnit::SetAnimBreakpoints()
{
}

float AVisibleUnit::GetAutoWalkSpeedModifier()
{
	return 1.0f;
}

float AVisibleUnit::GetAutoRunSpeedModifier()
{
	return 1.0f;
}

void AVisibleUnit::OnRenderChange(bool)
{
}

bool AVisibleUnit::InitialLoadSteeringObject(const TClass& type)
{
	m_pSteer = static_cast<ASteer*>(type.CreateObject());
	if (m_pSteer->Create(TVector3::VEC_ZERO, *this, m_eSimLOD))
		return true;
	delete m_pSteer;
	m_pSteer = nullptr;
	return false;
}

void AVisibleUnit::GetSceneGraphType(bool& hasShadow, int& kind)
{
	hasShadow = false;
	kind = 0;
}

AAccessorTable* AVisibleUnit::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AVisibleUnit::LoadSoundBreakPointsFromINX()
{
	const PProperties* sounds = m_pTypeInfo->GetSubSection("Sound_BreakPoints");
	if (!sounds)
		return;
	AAnimFnPtrWrapper callback;
	callback.m_pMethod = &AVisibleUnit::GenSoundCallback;
	AParams data;
	data.SetNumParams(3);
	for (auto it = sounds->Begin(); it != sounds->End(); ++it)
	{
		SoundEntry entry;
		if (!entry.Read(*it))
			continue;
		entry.FillParams(data);
		AddBreakpoint(*m_pAnimatableObject, entry, BREAKPOINT_SOUND, data, callback);
	}

	const PProperties* footsteps = AUnitFactoryUnitType::GetSubSection("Footstep_BreakPoints", sounds);
	if (!footsteps)
		return;
	callback.m_pMethod = &AVisibleUnit::FootstepCallback;
	data.SetNumParams(5);
	const PProperties* last = sounds;
	for (auto group = footsteps->Begin(); group != footsteps->End(); ++group)
	{
		last = group->GetValue()->GetProperties();
		if (!last)
			continue;
		// How the camera shakes.
		float duration = 2.0f;
		float magnitude = 0.15f;
		float radius = 60.0f;
		float fadeDuration = 2.0f;
		AUnitFactoryUnitType::GetUnitAttribute(duration, "duration", last);
		AUnitFactoryUnitType::GetUnitAttribute(magnitude, "magnitude", last);
		AUnitFactoryUnitType::GetUnitAttribute(radius, "radius", last);
		AUnitFactoryUnitType::GetUnitAttribute(fadeDuration, "fadeduration", last);
		data.SetParam(0, AParam(duration));
		data.SetParam(1, AParam(magnitude));
		data.SetParam(2, AParam(radius));
		data.SetParam(3, AParam(fadeDuration));
		for (auto it = last->Begin(); it != last->End(); ++it)
		{
			SoundEntry entry;
			if (!entry.Read(*it))
				continue;
			TPCString type;
			const bool isFootstep =
			    AUnitFactoryUnitType::GetUnitAttribute(type, "type", it->GetValue()->GetProperties()) &&
			    type.GetCString().CompareNoCase("footstep", -1) == 0;
			data.SetParam(4, AParam(entry.sound));
			AddBreakpoint(*m_pAnimatableObject, entry, isFootstep ? BREAKPOINT_FOOTSTEP : BREAKPOINT_SOUND, data,
			              callback);
		}
	}

	// Quirk `sound-breakpoints`: adds the last group's again as sounds, but still with the callback for footsteps,
	// which takes the sound, the volume and the pitch for the shake.
	if (!last) // not checked in the original
		return;
	for (auto it = last->Begin(); it != last->End(); ++it)
	{
		SoundEntry entry;
		if (!entry.Read(*it))
			continue;
		entry.FillParams(data);
		AddBreakpoint(*m_pAnimatableObject, entry, BREAKPOINT_SOUND, data, callback);
	}
}

void AVisibleUnit::LoadBreakPointDataFromIni()
{
	const PProperties* breakpoints = m_pTypeInfo->GetSubSection("BreakPoints");
	if (!breakpoints)
		breakpoints = m_pTypeInfo->GetSubSection("Breakpoints");
	if (!breakpoints)
		return;
	const TPCString name = Toshi::TSystem::GetCStringPool()->Get("BreakPoint");
	for (auto it = breakpoints->Begin(); it != breakpoints->End(); ++it)
	{
		if (!(it->GetName().GetName() == name))
			continue;
		const PProperties* properties = it->GetValue()->GetProperties();
		TPCString text;
		AUnitFactoryUnitType::GetUnitAttribute(text, "Type", properties);
		const unsigned char type = AAnimBreakpoint::GetTypeForName(text.GetCString());

		text = TPCString();
		AUnitFactoryUnitType::GetUnitAttribute(text, "Sound", properties);
		const int sound = ASoundManager::FindSampleByEnumName(text);
		text = TPCString();
		AUnitFactoryUnitType::GetUnitAttribute(text, "Animation", properties);
		const ANamedAnimation animation(text.GetCString().GetString(0));
		float volume = 1.0f;
		AUnitFactoryUnitType::GetUnitAttribute(volume, "Volume", properties);
		Toshi::TMath::Clip(volume, 0.1f, 5.0f);
		float pitch = 1.0f;
		const bool hasPitch = AUnitFactoryUnitType::GetUnitAttribute(pitch, "Pitch", properties);
		Toshi::TMath::Clip(pitch, 0.1f, 5.0f);
		float frame = 1.0f;
		AUnitFactoryUnitType::GetUnitAttribute(frame, "Time", properties);

		AParams data;
		AAnimFnPtrWrapper callback;
		if (type == BREAKPOINT_FOOTSTEP)
		{
			float duration = 0.1f;
			float magnitude = 0.1f;
			float radius = 1.0f;
			float fadeDuration = 0.1f;
			AUnitFactoryUnitType::GetUnitAttribute(duration, "ShakeDuration", properties);
			AUnitFactoryUnitType::GetUnitAttribute(magnitude, "ShakeMagnitude", properties);
			AUnitFactoryUnitType::GetUnitAttribute(radius, "ShakeRadius", properties);
			AUnitFactoryUnitType::GetUnitAttribute(fadeDuration, "ShakeFadeDuration", properties);
			data.SetNumParams(5);
			data.SetParam(0, AParam(duration));
			data.SetParam(1, AParam(magnitude));
			data.SetParam(2, AParam(radius));
			data.SetParam(3, AParam(fadeDuration));
			data.SetParam(4, AParam(sound));
			callback.m_pMethod = &AVisibleUnit::FootstepCallback;
		}
		else if (type == BREAKPOINT_SOUND)
		{
			data.SetNumParams(hasPitch ? 3 : 2);
			data.SetParam(0, AParam(sound));
			data.SetParam(1, AParam(volume));
			if (hasPitch)
				data.SetParam(2, AParam(pitch));
			callback.m_pMethod = &AVisibleUnit::GenSoundCallback;
		}
		else
			continue;
		AAnimBreakpoint breakpoint;
		breakpoint.SetBPData(type, frame / FRAME_RATE, data, callback);
		m_pAnimatableObject->AddAnimBreakpoint(animation.m_eState, animation.m_sName, &breakpoint);
	}
}

void AVisibleUnit::AddAnimBreakPoint(int sound, float, char* name)
{
	const ANamedAnimation animation(name);
	AParams data;
	data.SetNumParams(2);
	data.SetParam(1, AParam(1.0f)); // the volume
	data.SetParam(0, AParam(sound));
	AAnimFnPtrWrapper callback;
	callback.m_pMethod = &AVisibleUnit::GenSoundCallback;
	AAnimBreakpoint breakpoint;
	// Quirk `sound-breakpoint-time`: ignores the time.
	breakpoint.SetBPData(BREAKPOINT_SOUND, 1.0f / FRAME_RATE, data, callback);
	m_pAnimatableObject->AddAnimBreakpoint(animation.m_eState, animation.m_sName, &breakpoint);
}

void AVisibleUnit::StopAllLoopSounds()
{
	while (!m_oLoopSounds.IsEmpty())
	{
		jpog::LoopSound* sound = m_oLoopSounds.Last();
		ASoundManager::GetInstance()->StopSound(sound->channel);
		m_oLoopSounds.Remove(sound);
		delete sound;
	}
}

bool AVisibleUnit::StopLoopSound(int sound)
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	for (jpog::LoopSound* loop = m_oLoopSounds.Begin(); loop != m_oLoopSounds.End(); loop = loop->Next())
	{
		if (sounds.GetSound(loop->channel) == sound)
		{
			sounds.StopSound(loop->channel);
			m_oLoopSounds.Remove(loop);
			delete loop;
			return true;
		}
	}
	return false;
}

int AVisibleUnit::GetLoopingSound(int sound)
{
	for (const jpog::LoopSound* loop = m_oLoopSounds.Begin(); loop != m_oLoopSounds.End(); loop = loop->Next())
		if (ASoundManager::GetInstance()->GetSound(loop->channel) == sound)
			return loop->channel;
	return -1;
}

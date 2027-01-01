#include "game/AToshiAnimationSystem.h"

#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimationRef.h"
#include "game/AFadeDist.h"
#include "game/ALocator.h"
#include "game/AModelRepos.h"
#include "game/AOptions.h"
#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TKeyframeLibrary.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <cmath>

using Toshi::TAnimation;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TSkeleton;
using Toshi::TSkeletonInstance;
using Toshi::TSystem;
using Toshi::TTransformObject;
using Toshi::TVector3;

namespace
{

constexpr char EXTENSION[] = ".tmd";
constexpr char ROOT_BONE[] = "D";
constexpr char ROOT_ANIMATION[] = "idle_brth_lp";

// Bones with these names are locators,
constexpr const char* LOCATOR_NAMES[] = {"D_Head", "D_Tail2", "D_Spine", "Mouth", "h_R_Hand",
                                         "harn01", "Bone03",  "h",       "D"};
// and those with names that start like this. The first are places to stand or sit.
constexpr const char* LOCATOR_PREFIXES[] = {"Point", "d_", "a_", "bld_loc", "bld_wind", "bld_camera"};

TSkeletonInstance& GetSkeletonInstance(AModelInstanceData& model)
{
	return *model.GetSequence()->GetModelInstance()->GetSkeletonInstance();
}

TSkeleton* GetSkeleton(AModelInstanceData& model)
{
	return model.GetSequence()->GetGFXFile()->GetModel()->GetSkeleton();
}

TTransformObject& GetTransform(AModelInstanceData& model)
{
	return *model.GetSequence()->GetTransformObject();
}

// Whether a bone is a locator, and one to stand or sit at.
bool IsLocatorName(const char* name, bool& isPoint)
{
	isPoint = false;
	for (const char* prefix : LOCATOR_PREFIXES)
	{
		if (TSystem::StringCompareNoCase(prefix, name, TSystem::StringLength(prefix)) == 0)
		{
			isPoint = prefix == LOCATOR_PREFIXES[0];
			return true;
		}
	}
	for (const char* locator : LOCATOR_NAMES)
	{
		if (TSystem::StringCompareNoCase(locator, name, -1) == 0)
			return true;
	}
	return false;
}

int FindBone(TSkeleton& skeleton, const char* name)
{
	for (int i = 0; i < skeleton.GetBoneCount(); ++i)
	{
		if (TSystem::StringCompareNoCase(name, skeleton.GetBone(i)->GetResourceName().GetName(), -1) == 0)
			return i;
	}
	return -1;
}

int FindSequence(TSkeleton& skeleton, const char* name)
{
	for (int i = 0; i < skeleton.GetSequenceCount(); ++i)
	{
		if (TSystem::StringCompareNoCase(name, skeleton.GetSequence(i)->GetResourceName().GetName(), -1) == 0)
			return i;
	}
	return -1;
}

template <class T> void MoveTo(Toshi::TNodeList<T>& list, T* node)
{
	node->List()->Remove(node);
	list.InsertTail(node);
}

void MoveToObject(AModelInstanceData& model)
{
	TMatrix44 matrix;
	model.GetAsMatrix(matrix);
	// Quirk `animation-translation`: not SetMatrix, so the transform keeps its old translation, which counts again once
	// the model gets a rotation.
	Toshi::TTransformObject& transform = GetTransform(model);
	transform.SetMode(Toshi::TTransformData::MODE_MATRIX);
	const_cast<TMatrix44&>(transform.GetMatrix()) = matrix;
}

} // namespace

const char* AToshiAnimationSystem::sm_aszKeyFrameLibraryNames[KEYFRAMELIB_COUNT] = {
    "", "struct", "flora", "misc", "people", "vehicle", "dma", "dmbt", "dha", "dhbja", "djb", "dc", "df"};

// By the names in AMaterialLibraryFiles.
const AToshiAnimationSystem::KEYFRAMELIBS AToshiAnimationSystem::sm_aKeyFrameMatlibMap[AMaterialLibraryFiles::COUNT] = {
    KEYFRAMELIB_NONE,    // gui_main
    KEYFRAMELIB_NONE,    // gui_frontend
    KEYFRAMELIB_NONE,    // gui_ingame
    KEYFRAMELIB_NONE,    // gui_fossilhunt
    KEYFRAMELIB_NONE,    // gui_dinopedia
    KEYFRAMELIB_NONE,    // gui_headoffice
    KEYFRAMELIB_NONE,    // gui_loadsave
    KEYFRAMELIB_MISC,    // particles
    KEYFRAMELIB_STRUCT,  // fences
    KEYFRAMELIB_STRUCT,  // structures
    KEYFRAMELIB_FLORA,   // flora
    KEYFRAMELIB_MISC,    // misc
    KEYFRAMELIB_PEOPLE,  // people
    KEYFRAMELIB_VEHICLE, // vehicles
    KEYFRAMELIB_NONE,    // terrain
    KEYFRAMELIB_NONE,    // decals
    KEYFRAMELIB_DMA,     // dinos_morrison_a
    KEYFRAMELIB_DMBT,    // dinos_morrison_b
    KEYFRAMELIB_DHA,     // dinos_hellcreek_a
    KEYFRAMELIB_DHBJA,   // dinos_hellcreek_b
    KEYFRAMELIB_DHBJA,   // dinos_judithriver_a
    KEYFRAMELIB_DJB,     // dinos_judithriver_b
    KEYFRAMELIB_DMBT,    // dinos_tendaguru
    KEYFRAMELIB_DC,      // dinos_chenini
    KEYFRAMELIB_DF,      // dinos_flamingcliffs
    KEYFRAMELIB_NONE,    // iptree
};

JPOG_DEFINE_CLASS(AToshiAnimationSystem, AAnimationSystem)

AToshiAnimationSystem::AToshiAnimationSystem() = default;
AToshiAnimationSystem::~AToshiAnimationSystem() = default; // the lists delete what is left

bool AToshiAnimationSystem::OnCreate()
{
	if (m_pModelRepos == nullptr)
	{
		m_pModelRepos = new AModelRepos();
		m_pModelRepos->Create(AModelReposInitData());
	}
	return TTask::OnCreate();
}

void AToshiAnimationSystem::OnDestroy()
{
	if (m_pModelRepos != nullptr) // which the original doesn't check
		DestroyAllModels();
	delete m_pModelRepos;
	m_pModelRepos = nullptr;
	// Quirk `animation-libraries`: leaves the vehicles and dinosaurs loaded.
	constexpr int UNLOADED_LIBRARIES = 13;
	for (int i = 0; i < UNLOADED_LIBRARIES; ++i)
		UnLoadKeyFrameLibrary(i);
}

bool AToshiAnimationSystem::OnUpdate(float)
{
	for (AModelInstanceData* model = m_oCachedModels.Begin(); model != m_oCachedModels.End(); model = model->Next())
	{
		if ((model->m_uiFlags & (AModelInstanceData::FLAG_VISIBLE | AModelInstanceData::FLAG_OWN_TRANSFORM)) ==
		    AModelInstanceData::FLAG_VISIBLE)
			MoveToObject(*model);
	}
	for (AModelInstanceData* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
	{
		if ((model->m_uiFlags & AModelInstanceData::FLAG_OWN_TRANSFORM) == 0)
			MoveToObject(*model);
	}
	return true;
}

void AToshiAnimationSystem::OnActivate()
{
}

void AToshiAnimationSystem::OnDeactivate()
{
}

bool AToshiAnimationSystem::PreCacheModel(const TCString& name)
{
	return LoadModel(name) != nullptr;
}

void AToshiAnimationSystem::DestroyAllModels()
{
	Toshi::TNodeList<AModelInstanceData>* const lists[] = {&m_oCachedModels, &m_oNotUpdatedModels, &m_oModels};
	for (Toshi::TNodeList<AModelInstanceData>* models : lists)
	{
		while (models->Count() > 0)
			DeInitialiseModel(models->Begin());
	}
	m_pModelRepos->UnloadAllModels();
	m_oMappings.DeleteAll();
	m_oAttachments.DeleteAll();
}

AModelInstanceData* AToshiAnimationSystem::InstantiateNewModel(AAnimatableObjectCreateData& data,
                                                               Toshi::TResource* parent)
{
	AModel* file = LoadModel(data.m_sModelName);
	if (file == nullptr)
		return nullptr; // the original crashes

	auto* model = new AModelInstanceData();
	model->m_pLocators = new ALocatorSet();
	model->m_oDirection = TVector3(0.0f, 0.0f, 1.0f);
	model->m_fModelSize = data.m_fModelSize;
	model->m_fMoveSpeed = 1.0f;
	model->m_fWalkAnimSpeed = data.m_fWalkAnimSpeed;
	model->m_fRunAnimSpeed = data.m_fRunAnimSpeed;
	model->m_uiFlags =
	    AModelInstanceData::FLAG_CACHED | AModelInstanceData::FLAG_VISIBLE | AModelInstanceData::FLAG_STATIONARY;
	model->m_iSeekState = OBJECT_ANIM_LOOK;
	model->m_fSeekSpeed = 1.0f;
	model->m_iLastLockedPose = -1;
	model->m_eFadeType = data.m_eFadeType;
	model->m_pInstanceNode = m_pModelRepos->InstantiateModel(file, parent);
	if ((data.m_uiFlags & AAnimatableObjectCreateData::FLAG_CACHED) != 0)
	{
		m_oCachedModels.InsertTail(model);
	}
	else
	{
		model->m_pInstanceNode = m_pModelRepos->InstantiateVisibleModel(model->m_pInstanceNode);
		model->m_uiFlags &= ~AModelInstanceData::FLAG_CACHED;
		model->m_uiFlags |= AModelInstanceData::FLAG_HAS_INSTANCE;
		m_oModels.InsertTail(model);
	}
	if (model->m_eFadeType != AFadeDist::TYPE_COUNT)
		AFadeDist::SetFadeData(model->GetSequence(), model->m_eFadeType);
	SetupRootNodeOffset(model);
	SetupLocators(model);
	LoadAnimations(model, data.m_sModelName);
	return model;
}

AAnimatableObjectType* AToshiAnimationSystem::GetAnimationMapping(const TCString& name)
{
	for (jpog::AnimationMapping* mapping = m_oMappings.Begin(); mapping != m_oMappings.End(); mapping = mapping->Next())
	{
		if (mapping->modelName == name)
			return &mapping->type;
	}
	return nullptr;
}

bool AToshiAnimationSystem::DeInitialiseModel(AModelInstanceData* model)
{
	if (model == nullptr)
		return true;
	model->List()->Remove(model);
	DetachAll(model);
	if (model->m_pInstanceNode != nullptr)
		m_pModelRepos->DeInstantiateModel(model->m_pInstanceNode,
		                                  (model->m_uiFlags & AModelInstanceData::FLAG_CACHED) != 0);
	delete model->m_pLocators;
	delete model;
	return true;
}

void AToshiAnimationSystem::Render()
{
	for (AModelInstanceData* model = m_oCachedModels.Begin(); model != m_oCachedModels.End(); model = model->Next())
		UpdateInstance(model);
	m_pModelRepos->SetMainInstanceVisibilty();
	m_pModelRepos->PurgeInvisibleModels();
}

bool AToshiAnimationSystem::AddAnimationControlled(AAnimationRef& animation, AModelInstanceData* model)
{
	if ((animation.m_uiFlags & AAnimationRef::FLAG_PLAYING) != 0)
		return false;
	if ((animation.m_uiFlags & AAnimationRef::FLAG_ADDED) != 0)
		return true;
	animation.m_pAnimation = GetSkeletonInstance(*model).AddAnimation(static_cast<short>(animation.m_uiID - 1),
	                                                                  animation.m_fWeight, animation.m_fBlendIn);
	if ((animation.m_uiFlags & AAnimationRef::FLAG_LOCK_LAST_POSE) != 0)
		LockLastPose(true, &animation, model);
	animation.m_uiFlags |= AAnimationRef::FLAG_ADDED;
	ModifyAnimationParams(animation, model);
	animation.m_uiFlags |= AAnimationRef::FLAG_PLAYING;
	return true;
}

bool AToshiAnimationSystem::RemoveAnimation(AAnimationRef& animation, AModelInstanceData* model)
{
	if ((animation.m_uiFlags & AAnimationRef::FLAG_ADDED) == 0)
		return false;
	if ((animation.m_uiFlags & AAnimationRef::FLAG_STOPPED) == 0)
	{
		if (TAnimation* controller = GetAnimController(model, static_cast<int>(animation.m_uiID) - 1))
			GetSkeletonInstance(*model).RemoveAnimation(controller, animation.m_fBlendOut);
	}
	animation.m_uiFlags &= ~(AAnimationRef::FLAG_ADDED | AAnimationRef::FLAG_PLAYING);
	return true;
}

bool AToshiAnimationSystem::StopAnimation(AAnimationRef& animation, AModelInstanceData* model)
{
	if ((animation.m_uiFlags & AAnimationRef::FLAG_ADDED) == 0)
		return false;
	if ((animation.m_uiFlags & AAnimationRef::FLAG_STOPPED) == 0)
	{
		RemoveAnimation(animation, model);
		animation.m_uiFlags |= AAnimationRef::FLAG_STOPPED;
	}
	return true;
}

bool AToshiAnimationSystem::ModifyAnimationParams(AAnimationRef& animation, AModelInstanceData* model)
{
	if ((animation.m_uiFlags & AAnimationRef::FLAG_ADDED) == 0)
		return false;
	TAnimation* controller = GetAnimController(model, static_cast<int>(animation.m_uiID) - 1);
	if (controller == nullptr)
		return false;
	if (animation.m_fLoop >= 0.0f)
		controller->ChangeToManaged(animation.m_fBlendOut);
	controller->SetSpeed(animation.m_fSpeed);
	if (controller->GetMode() == TAnimation::MODE_ON)
		controller->SetWeight(animation.m_fWeight);
	return true;
}

bool AToshiAnimationSystem::SetAnimationParam(AAnimationRef& animation, ANIMATION_PARAM param,
                                              AModelInstanceData* model)
{
	if ((animation.m_uiFlags & AAnimationRef::FLAG_ADDED) == 0)
		return false;
	TAnimation* controller = GetAnimController(model, static_cast<int>(animation.m_uiID) - 1);
	if (controller == nullptr)
		return false;
	switch (param)
	{
	case ANIMATION_PARAM_WEIGHT:
		if (controller->GetMode() == TAnimation::MODE_ON)
			controller->SetWeight(animation.m_fWeight);
		return true;
	case ANIMATION_PARAM_SPEED:
		controller->SetSpeed(animation.m_fSpeed);
		return true;
	case ANIMATION_PARAM_LOOP:
		if (animation.m_fLoop >= 0.0f)
			controller->ChangeToManaged(animation.m_fBlendOut);
		return true;
	}
	return false;
}

bool AToshiAnimationSystem::IsAnimationPlaying(AAnimationRef& animation, AModelInstanceData* model)
{
	constexpr unsigned int FLAGS = AAnimationRef::FLAG_ADDED | AAnimationRef::FLAG_PLAYING;
	if ((animation.m_uiFlags & FLAGS) != FLAGS)
		return false;
	TAnimation* controller = GetAnimController(model, static_cast<int>(animation.m_uiID) - 1);
	if (controller == nullptr)
		return false;
	if (controller->GetMode() <= TAnimation::MODE_ON)
		return true;
	animation.m_uiFlags &= ~AAnimationRef::FLAG_PLAYING;
	return false;
}

bool AToshiAnimationSystem::LockLastPose(bool isLocked, AAnimationRef* animation, AModelInstanceData* model)
{
	const int sequence = static_cast<int>(animation->m_uiID) - 1;
	TAnimation* controller = GetAnimController(model, sequence);
	if (controller == nullptr)
		return false;
	controller->SetUpdateStateOnRemove(isLocked);
	model->m_iLastLockedPose = sequence;
	return true;
}

bool AToshiAnimationSystem::GetLastLockedPose(AModelInstanceData* model, TCString& name)
{
	TSkeleton* skeleton = GetSkeleton(*model);
	const int sequence = model->m_iLastLockedPose;
	if (sequence < 0 || sequence >= skeleton->GetSequenceCount())
		return false;
	name = skeleton->GetSequence(sequence)->GetResourceName().GetName();
	return true;
}

bool AToshiAnimationSystem::SetAnimTime(AModelInstanceData* model, AAnimationRef& animation, float time)
{
	if ((animation.m_uiFlags & AAnimationRef::FLAG_PLAYING) == 0)
		return false;
	TAnimation* controller = GetAnimController(model, static_cast<int>(animation.m_uiID) - 1);
	if (controller == nullptr)
		return false;
	controller->SetTime(time);
	return true;
}

float AToshiAnimationSystem::GetAnimTime(AModelInstanceData* model, AAnimationRef& animation)
{
	if ((animation.m_uiFlags & AAnimationRef::FLAG_PLAYING) == 0)
		return -1.0f;
	TAnimation* controller = GetAnimController(model, static_cast<int>(animation.m_uiID) - 1);
	return controller == nullptr ? -1.0f : controller->GetSeqTime();
}

float AToshiAnimationSystem::GetAnimMaxTime(AModelInstanceData* model, AAnimationRef& animation)
{
	return (animation.m_uiFlags & AAnimationRef::FLAG_ADDED) == 0 ? -1.0f : GetAnimMaxTime(model, animation.m_uiID);
}

float AToshiAnimationSystem::GetAnimMaxTime(AModelInstanceData* model, unsigned int animation)
{
	TAnimation* controller = GetAnimController(model, static_cast<int>(animation) - 1);
	return controller == nullptr ? -1.0f : controller->GetSequencePtr()->GetLength();
}

void AToshiAnimationSystem::SetScaleDirect(AModelInstanceData* model, const TVector3& scale)
{
	GetTransform(*model).SetScale(scale);
}

void AToshiAnimationSystem::SetQuatDirect(AModelInstanceData* model, const TQuaternion& rotation)
{
	GetTransform(*model).SetQuat(rotation);
	TQuaternion::RotateVector(model->m_oDirection, rotation, TQuaternion::VEC3_ZERO_ROTATION);
}

void AToshiAnimationSystem::SetEulerDirect(AModelInstanceData* model, const TVector3& angles)
{
	GetTransform(*model).SetEuler(angles);
}

void AToshiAnimationSystem::SetTranslateDirect(AModelInstanceData* model, const TVector3& position)
{
	GetTransform(*model).SetTranslate(position);
	model->m_oPosition = position;
}

void AToshiAnimationSystem::SetFacingDirect(AModelInstanceData* model, const TVector3& direction)
{
	const auto angle =
	    static_cast<float>(std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z)));
	GetTransform(*model).SetEuler(TVector3(Toshi::TMath::HALF_PI, angle + Toshi::TMath::PI, 0.0f));
}

void AToshiAnimationSystem::SetVisible(AModelInstanceData* model, bool isVisible, bool isUpdated)
{
	if (isVisible)
		model->m_uiFlags |= AModelInstanceData::FLAG_RENDER;
	else
		model->m_uiFlags &= ~AModelInstanceData::FLAG_RENDER;
	if (isUpdated)
		UpdateInstance(model);
	model->GetSequence()->SetVisible(isVisible);
}

void AToshiAnimationSystem::SetVisible(Toshi::TGFXFileInstanceObject* model, bool isVisible)
{
	model->SetVisible(isVisible);
}

void AToshiAnimationSystem::GetTranslateDirect(AModelInstanceData* model, TVector3& position)
{
	position = GetTransform(*model).GetTranslate();
}

void AToshiAnimationSystem::GetFacingDirect(AModelInstanceData* model, TVector3& direction)
{
	TTransformObject& transform = GetTransform(*model);
	switch (transform.GetMode())
	{
	case Toshi::TTransformData::MODE_QUATERNION:
		TQuaternion::RotateVector(direction, transform.GetQuat(), TQuaternion::VEC3_ZERO_ROTATION);
		break;
	case Toshi::TTransformData::MODE_EULER:
	{
		const TVector3& angles = transform.GetEuler();
		TQuaternion rotation;
		rotation.SetFromEulerRollPitchYaw(angles.x, angles.y, angles.z);
		TQuaternion::RotateVector(direction, rotation, TQuaternion::VEC3_ZERO_ROTATION);
		break;
	}
	case Toshi::TTransformData::MODE_MATRIX:
		// Not the direction the model was given, but at a right angle to it.
		TMatrix44::RotateVector(direction, transform.GetMatrix(), TVector3::VEC_POSX);
		break;
	}
}

void AToshiAnimationSystem::AttachUnit(AModelInstanceData* parent, AModelInstanceData* child, ALocator* parentLocator,
                                       ALocator* childLocator, const TTransformObject* transform)
{
	DetachChildUnit(nullptr, child);
	auto* attachment = new jpog::ModelAttachment();
	attachment->parent = parent;
	attachment->child = child;
	attachment->parentLocator = parentLocator;
	attachment->childLocator = childLocator;
	child->m_oAttachedTransform.Assign(transform);
	child->m_uiFlags &= ~AModelInstanceData::FLAG_NOT_MOVED_BY_PARENT;
	m_oAttachments.InsertTail(attachment);
}

bool AToshiAnimationSystem::DetachChildUnit(AModelInstanceData* parent, AModelInstanceData* child)
{
	for (jpog::ModelAttachment* attachment = m_oAttachments.Begin(); attachment != m_oAttachments.End();
	     attachment = attachment->Next())
	{
		if (attachment->child != child)
			continue;
		if (parent != nullptr && attachment->parent != parent)
			return false;
		m_oAttachments.Remove(attachment);
		delete attachment;
		return true;
	}
	return false;
}

void AToshiAnimationSystem::SetNoTransformAttachedUnit(AModelInstanceData* parent)
{
	for (jpog::ModelAttachment* attachment = m_oAttachments.Begin(); attachment != m_oAttachments.End();
	     attachment = attachment->Next())
	{
		if (attachment->parent == parent)
		{
			attachment->child->m_uiFlags |= AModelInstanceData::FLAG_NOT_MOVED_BY_PARENT;
			return;
		}
	}
}

void AToshiAnimationSystem::UpdateAttachments()
{
	const int frame = jpog::GetGameKernel()->GetScheduler()->GetFrameCount();
	for (jpog::ModelAttachment* attachment = m_oAttachments.Begin(); attachment != m_oAttachments.End();
	     attachment = attachment->Next())
	{
		if (attachment->lastFrame != frame)
			attachment->parent->m_uiFlags &= ~AModelInstanceData::FLAG_BONES_UPDATED;
	}
	for (jpog::ModelAttachment* attachment = m_oAttachments.Begin(); attachment != m_oAttachments.End();
	     attachment = attachment->Next())
	{
		if (attachment->lastFrame == frame)
			continue;
		constexpr unsigned int SHOWN = AModelInstanceData::FLAG_RENDER | AModelInstanceData::FLAG_VISIBLE;
		AModelInstanceData& parent = *attachment->parent;
		AModelInstanceData& child = *attachment->child;
		const bool isShown =
		    (parent.m_uiFlags & SHOWN) == SHOWN && (child.m_uiFlags & AModelInstanceData::FLAG_VISIBLE) != 0;
		SetVisible(&child, isShown, false);
		if (!isShown || (child.m_uiFlags & AModelInstanceData::FLAG_NOT_MOVED_BY_PARENT) != 0)
			continue;

		if ((parent.m_uiFlags & AModelInstanceData::FLAG_BONES_UPDATED) == 0)
		{
			GetSkeletonInstance(parent).UpdateState();
			parent.m_uiFlags |= AModelInstanceData::FLAG_BONES_UPDATED;
		}
		TMatrix44 parentMatrix;
		GetTransform(parent).GetLocalMatrix(parentMatrix);
		TMatrix44 matrix;
		matrix.Multiply(parentMatrix, GetUpdatedBoneTransform(&parent, attachment->parentLocator->GetID()));
		if (child.m_oAttachedTransform.TransformExists())
		{
			TMatrix44 offset;
			child.m_oAttachedTransform.Transform().GetLocalMatrix(offset);
			matrix.Multiply(offset);
		}
		if (attachment->childLocator != nullptr)
		{
			TMatrix44 locator = GetUpdatedBoneTransform(&child, attachment->childLocator->GetID());
			locator.InvertOrthogonal();
			matrix.Multiply(locator);
		}
		// The child keeps its own size.
		const TVector3& childScale = GetTransform(child).GetScale();
		const TVector3& parentScale = GetTransform(parent).GetScale();
		matrix.Scale(childScale.x / parentScale.x, childScale.y / parentScale.y, childScale.z / parentScale.z);
		GetTransform(child).SetMatrix(matrix);
		attachment->lastFrame = frame;
	}
}

void AToshiAnimationSystem::UpdateMaterial(AModelInstanceData* model)
{
	if (model->m_iMaterial != 0)
		model->GetSequence()->SetTextureStages(static_cast<signed char>(model->m_iMaterial - 1), -1, -1, -1);
}

void AToshiAnimationSystem::SetUpdateModel(AModelInstanceData* model, bool isUpdated)
{
	const bool wasUpdated = (model->m_uiFlags & AModelInstanceData::FLAG_NOT_UPDATED) == 0;
	if (isUpdated == wasUpdated)
		return;
	if (isUpdated)
	{
		MoveTo((model->m_uiFlags & AModelInstanceData::FLAG_CACHED) != 0 ? m_oCachedModels : m_oModels, model);
		model->m_uiFlags &= ~AModelInstanceData::FLAG_NOT_UPDATED;
	}
	else
	{
		MoveTo(m_oNotUpdatedModels, model);
		model->m_uiFlags |= AModelInstanceData::FLAG_NOT_UPDATED;
	}
}

void AToshiAnimationSystem::UpdateAllBones(AModelInstanceData* model)
{
	GetSkeletonInstance(*model).UpdateState();
}

const TVector3& AToshiAnimationSystem::GetRootNodeOffset(AModel* model)
{
	return m_pModelRepos->GetRootNodeOffset(model);
}

const TVector3& AToshiAnimationSystem::GetRootNodeRotOffset(AModel* model)
{
	return m_pModelRepos->GetRootNodeRotOffset(model);
}

AModelRepos* AToshiAnimationSystem::GetModelRepos()
{
	return m_pModelRepos;
}

AModel* AToshiAnimationSystem::LoadModel(const TCString& name)
{
	static constexpr const char* QUALITIES[] = {"_lo", "_md", "_hi"};
	int quality = 0;
	AOptions* options = AOptions::GetOptions();
	if (options != nullptr && options->GetOption("ModelQuality", quality))
	{
		TCString path = name;
		if (quality >= 0 && quality < 3)
			path += TCString(QUALITIES[quality]);
		path += TCString(EXTENSION);
		if (Toshi::TFile* file = Toshi::TFile::Create(path, 1))
		{
			Toshi::TFile::Destroy(file);
			if (AModel* model = m_pModelRepos->LoadModel(path))
				return model;
		}
	}
	TCString path = name;
	path += TCString(EXTENSION);
	return m_pModelRepos->LoadModel(path);
}

AModel* AToshiAnimationSystem::GetModel(const TCString& name)
{
	TCString path = name;
	path += TCString(EXTENSION);
	return const_cast<AModel*>(m_pModelRepos->GetModel(path));
}

bool AToshiAnimationSystem::UnloadModel(const AModel* model)
{
	return model != nullptr && m_pModelRepos->UnloadModel(model->m_uiID);
}

bool AToshiAnimationSystem::LoadKeyFrameLibrary(int materialLibrary)
{
	const KEYFRAMELIBS library = sm_aKeyFrameMatlibMap[materialLibrary];
	if (library == KEYFRAMELIB_NONE || m_apLibraries[library] != nullptr)
		return true;
	TCString path;
	path.Format("Data/Models/%s.tkl", sm_aszKeyFrameLibraryNames[library]);
	m_apLibraries[library] =
	    Toshi::TRenderInterface::GetRenderer()->GetKeyframeLibraryManager().LoadLibrary(path.GetString(0));
	return m_apLibraries[library] != nullptr;
}

bool AToshiAnimationSystem::UnLoadKeyFrameLibrary(int materialLibrary)
{
	const KEYFRAMELIBS library = sm_aKeyFrameMatlibMap[materialLibrary];
	if (library != KEYFRAMELIB_NONE && m_apLibraries[library] != nullptr)
	{
		Toshi::TRenderInterface::GetRenderer()->GetKeyframeLibraryManager().UnloadLibrary(m_apLibraries[library]);
		m_apLibraries[library] = nullptr;
	}
	return true;
}

bool AToshiAnimationSystem::LoadAnimations(AModelInstanceData* model, const TCString& name)
{
	AAnimatableObjectType* type = GetAnimationMapping(name);
	if (type == nullptr)
	{
		auto* mapping = new jpog::AnimationMapping();
		mapping->modelName = name;
		m_oMappings.InsertTail(mapping);
		type = &mapping->type;
	}
	TSkeleton* skeleton = GetSkeleton(*model);
	for (int i = 0; i < skeleton->GetSequenceCount(); ++i)
		type->AddAnimation(TCString(skeleton->GetSequence(i)->GetResourceName().GetName()),
		                   static_cast<unsigned int>(i) + 1);
	return true;
}

bool AToshiAnimationSystem::SetupLocators(AModelInstanceData* model)
{
	TSkeleton* skeleton = GetSkeleton(*model);
	if (skeleton == nullptr)
		return true;
	for (int bone = 0; bone < skeleton->GetBoneCount(); ++bone)
	{
		bool isPoint = false;
		if (!IsLocatorName(skeleton->GetBone(bone)->GetResourceName().GetName(), isPoint))
			continue;
		auto* locator = new ALocator();
		locator->SetLocator(model, bone);
		model->m_pLocators->AddLocator(*locator);
		if (isPoint)
		{
			model->m_pLocators->SetFlags(ALocatorSet::FLAG_HAS_POINTS);
			locator->SetFlags(ALocator::FLAG_POINT);
		}
	}
	return true;
}

void AToshiAnimationSystem::UpdateInstance(AModelInstanceData* model)
{
	const bool isVisible = (model->m_uiFlags & AModelInstanceData::FLAG_RENDER) != 0;
	const bool hasInstance = (model->m_uiFlags & AModelInstanceData::FLAG_HAS_INSTANCE) != 0;
	if (isVisible == hasInstance)
		return;
	if (!isVisible)
	{
		model->m_pInstanceNode = m_pModelRepos->RemoveInvisibleModel(model->m_pInstanceNode);
		model->m_uiFlags &= ~AModelInstanceData::FLAG_HAS_INSTANCE;
		return;
	}
	model->m_pInstanceNode = m_pModelRepos->InstantiateVisibleModel(model->m_pInstanceNode);
	model->m_uiFlags |= AModelInstanceData::FLAG_HAS_INSTANCE;
	if (model->m_eFadeType != AFadeDist::TYPE_COUNT)
		AFadeDist::SetFadeData(model->GetSequence(), model->m_eFadeType);
	UpdateMaterial(model);
	SetScaleDirect(model, TVector3(model->m_fModelSize, model->m_fModelSize, model->m_fModelSize));
}

TAnimation* AToshiAnimationSystem::GetAnimController(AModelInstanceData* model, int sequence)
{
	return GetSkeletonInstance(*model).IsAnimating(static_cast<short>(sequence));
}

void AToshiAnimationSystem::DetachAll(AModelInstanceData* model)
{
	for (jpog::ModelAttachment* attachment = m_oAttachments.Begin(); attachment != m_oAttachments.End();)
	{
		jpog::ModelAttachment* next = attachment->Next();
		if (attachment->parent == model || attachment->child == model)
		{
			m_oAttachments.Remove(attachment);
			delete attachment;
		}
		attachment = next;
	}
}

const TMatrix44& AToshiAnimationSystem::GetUpdatedBoneTransform(AModelInstanceData* model, int bone)
{
	return GetSkeletonInstance(*model).GetBoneTransformCurrent(bone);
}

void AToshiAnimationSystem::UpdateParentBoneTransform(Toshi::TBoneObject*)
{
}

// Measures where a dinosaur's root bone is while it stands.
void AToshiAnimationSystem::SetupRootNodeOffset(AModelInstanceData* model)
{
	AModel* file = model->m_pInstanceNode->m_pModel;
	if (m_pModelRepos->IsRootNodeSetup(file))
		return;
	TVector3 offset = TVector3::VEC_ZERO;
	TVector3 rotation = TVector3::VEC_ZERO;
	if (TSkeleton* skeleton = GetSkeleton(*model))
	{
		const int sequence = FindSequence(*skeleton, ROOT_ANIMATION);
		if (sequence < 0)
			return;
		const int bone = FindBone(*skeleton, ROOT_BONE);
		TSkeletonInstance& instance = GetSkeletonInstance(*model);
		TAnimation* animation = bone < 0 ? nullptr : instance.AddAnimation(static_cast<short>(sequence), 1.0f, 0.0f);
		if (animation != nullptr)
		{
			instance.UpdateState();
			const TMatrix44& transform = GetUpdatedBoneTransform(model, bone);
			offset = TVector3(transform(3, 0), transform(3, 1), transform(3, 2));
			const auto angle = static_cast<float>(
			    std::atan2(static_cast<double>(transform(1, 0)), static_cast<double>(transform(1, 1))));
			rotation.y = -Toshi::TMath::HALF_PI + angle;
			instance.RemoveAnimation(animation, 0.0f);
			TQuaternion upright;
			upright.SetFromEulerRollPitchYaw(Toshi::TMath::HALF_PI, 0.0f, 0.0f);
			TQuaternion::RotateVector(offset, upright, offset);
		}
	}
	m_pModelRepos->SetRootNodeOffset(file, offset);
	m_pModelRepos->SetRootNodeRotOffset(file, rotation);
}

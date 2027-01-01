#include "game/ASeparateAnimation.h"

#include "game/AAnimatableObject.h"
#include "game/ALocator.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AWeatherManager.h"
#include "game/UnitLink.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLightingNode;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TQuaternion;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ASeparateAnimation, ABuildingAnimation)

ASeparateAnimation::ASeparateAnimation() = default;

ASeparateAnimation::~ASeparateAnimation()
{
	delete m_pObject;
}

void ASeparateAnimation::Create(AUnitBuilding& building, int index, const PProperties* properties)
{
	ABuildingAnimation::Create(building, index, properties);
	TQuaternion rotation = TQuaternion::IDENTITY;
	float angle = 0.0f;
	if (AUnitFactoryUnitType::GetUnitAttribute(angle, "FacingOffset", properties))
		rotation.SetRotation(TVector3::VEC_NEGY, Toshi::TMath::PI / 180.0f * angle);
	int isInWind = 0;
	AUnitFactoryUnitType::GetUnitAttribute(isInWind, "LinkToWind", properties);
	if (isInWind)
		m_uiFlags |= FLAG_WIND;

	TPCString name;
	if (AUnitFactoryUnitType::GetUnitAttribute(name, "Object", properties))
	{
		const TCString file = Toshi::TFile::ConcatPath(TCString("Data/Models/"), name.GetCString());
		m_pObject = AAnimatableObject::LoadAnimatableObject(file, AFadeDist::TYPE_BUILDING,
		                                                    jpog::GetSceneNode(false, 0), false);
		m_pObject->SetAutoMovementBlending(false);
		AttachObject(rotation, !isInWind);
	}

	// Quirk `animation-separate`: "Animation" sets both animations; "Animation1" has no effect if there is an
	// "Animation".
	name = TPCString();
	for (int i = 0; i < NUM_ANIMATIONS; ++i)
	{
		TCString numbered;
		numbered.Format("Animation%i", i);
		if (AUnitFactoryUnitType::GetUnitAttribute(name, "Animation", properties) ||
		    AUnitFactoryUnitType::GetUnitAttribute(name, numbered.GetString(0), properties))
			m_aAnimations[i].Initialise(name.GetCString().GetString(0));
	}
	int isPlaying = 0;
	AUnitFactoryUnitType::GetUnitAttribute(isPlaying, "StartPlaying", properties);
	if (isPlaying)
		Play();
	int isIdle = 0;
	AUnitFactoryUnitType::GetUnitAttribute(isIdle, "UpdateModelIdle", properties);
	if (isIdle)
		m_uiFlags |= FLAG_IDLE;
	else if (m_pObject)
	{
		m_pObject->SetRender(true, true);
		m_pObject->SetUpdateModel(false);
	}
}

void ASeparateAnimation::Update(float time)
{
	if (!m_pObject)
		return;
	if (m_uiFlags & FLAG_IDLE)
	{
		float animationSpeed;
		m_pObject->SetMovementAnim(time, 0.0f, animationSpeed, false, 0.001f);
	}
	m_pObject->UpdateAnims(time, nullptr);
	if (m_uiFlags & FLAG_WIND)
		UpdateWindFacing();
}

void ASeparateAnimation::Play()
{
	PlaySeparateAnimation(0, true);
}

void ASeparateAnimation::Stop()
{
	StopSeparateAnimation(0);
}

void ASeparateAnimation::SetLightingNode(TLightingNode* node)
{
	if (!m_pObject)
		return;
	if (Toshi::TGFXFileInstanceObject* model = m_pObject->GetModelInstance()->GetSequence())
		model->GetTransformObject()->SetParent(node);
}

// The original crashes without a model.
void ASeparateAnimation::OnRenderChange(bool isRendered)
{
	if (m_pObject)
		m_pObject->GetModelInstance()->GetSequence()->SetVisible(isRendered);
}

AAnimatableObject* ASeparateAnimation::GetAnimatableObject()
{
	return m_pObject;
}

void ASeparateAnimation::PlaySeparateAnimation(int animation, bool isLooped)
{
	if (m_pObject)
		m_pObject->PlayAnim(m_aAnimations[animation], isLooped, false);
}

void ASeparateAnimation::StopSeparateAnimation(int animation)
{
	if (m_pObject)
		m_pObject->StopAnim(m_aAnimations[animation]);
}

void ASeparateAnimation::AttachObject(const TQuaternion& rotation, bool isAttached)
{
	ALocator* locator = GetLocator();
	if (!m_pObject)
		return;
	m_pObject->SetVisible(true);
	if (locator)
	{
		if (isAttached)
			m_pObject->AttachToUnit(GetOwnerBuilding().GetAnimatableObject(), locator, nullptr);
		else
			m_pObject->SetUpdateModel(false);
		locator->GetTranslate(m_vPosition);
		return;
	}
	ASteer& steer = GetOwnerBuilding().GetSteer();
	TVector3 position;
	TVector3 direction;
	steer.GetPosition(position);
	steer.GetFacingDir(direction);
	TQuaternion::RotateVector(direction, rotation, direction);
	m_pObject->SetTranslateDirect(position);
	m_pObject->SetFacingDirect(direction);
	m_vPosition = position;
}

void ASeparateAnimation::UpdateWindFacing()
{
	m_pObject->SetQuatDirect(AParkManager::GetWeatherManager()->GetWindObjectFacing());
	m_pObject->SetTranslateDirect(m_vPosition);
}

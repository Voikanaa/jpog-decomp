#include "game/AAttachmentObject.h"

#include "game/AAnimatableObject.h"
#include "game/AAttachmentObjectTypeData.h"
#include "game/ALocator.h"
#include "game/ASteer.h"
#include "game/AVisibleUnit.h"
#include "game/UnitLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS_WITH_VERSION(AAttachmentObject, TObject, 0x10000)

AAttachmentObject::AAttachmentObject()
    : m_pObject(nullptr), m_pType(nullptr), m_eState(STATE_HIDDEN), m_fTime(0.0f), m_iStartAnimation(0),
      m_iEndAnimation(0)
{
}

AAttachmentObject::~AAttachmentObject()
{
	delete m_pObject;
	if (m_pInteraction)
		m_pInteraction->SetFinished();
}

void AAttachmentObject::SetOwner(AUnit& owner, Toshi::TPCString locator)
{
	m_pOwner = jpog::GetUnitProxy(owner);
	m_sLocator = locator;
}

void AAttachmentObject::SetType(const AAttachmentObjectTypeData* type)
{
	m_pType = type;
}

const AAttachmentObjectTypeData* AAttachmentObject::GetType() const
{
	return m_pType;
}

void AAttachmentObject::ClearType()
{
	m_pType = nullptr;
}

void AAttachmentObject::Update(float time)
{
	const float oldTime = m_fTime;
	m_fTime += time;
	switch (m_eState)
	{
	case STATE_WAITING_TO_SHOW:
		if (TryToAssignInteraction())
			SetState(STATE_STOPPING_TO_SHOW);
		break;
	case STATE_STOPPING_TO_SHOW:
		if (GetManualInteraction()->IsUnitStopped(GetOwnerUnit()->GetSteerPointer()))
		{
			GetOwnerAnimObject()->SetAutoBlend(false);
			GetOwnerAnimObject()->PlayAnim(m_pType->m_oStart[m_iStartAnimation].ownerAnimation, false, false);
			SetState(STATE_SHOWING);
		}
		break;
	case STATE_SHOWING:
	{
		const jpog::AttachmentAnimation& start = m_pType->m_oStart[m_iStartAnimation];
		const bool isPlaying = GetOwnerAnimObject()->IsAnimPlaying(start.ownerAnimation);
		if (!isPlaying)
		{
			GetOwnerAnimObject()->ChangeMoveAnimationSet(m_pType->m_pMoveAnimations);
			GetOwnerAnimObject()->SetAutoBlend(true);
			SetState(STATE_SHOWN);
			GetManualInteraction()->SetFinished();
			m_pInteraction.Release();
		}
		if (oldTime < start.attachTime && (m_fTime > start.attachTime || !isPlaying))
			AttachObject(false);
		break;
	}
	case STATE_WAITING_TO_HIDE:
		if (TryToAssignInteraction())
			SetState(STATE_STOPPING_TO_HIDE);
		break;
	case STATE_STOPPING_TO_HIDE:
		if (GetManualInteraction()->IsUnitStopped(GetOwnerUnit()->GetSteerPointer()))
		{
			const jpog::AttachmentAnimation& start = m_pType->m_oStart[m_iStartAnimation];
			const jpog::AttachmentAnimation& end = m_pType->m_oEnd[m_iEndAnimation];
			if (start.ownerAnimation.IsStartAnimation())
				GetOwnerAnimObject()->StopAnimUsingStartAnim(start.ownerAnimation, end.ownerAnimation);
			else
			{
				GetOwnerAnimObject()->SetAutoBlend(false);
				GetOwnerAnimObject()->PlayAnim(end.ownerAnimation, false, false);
			}
			if (start.objectAnimation.IsStartAnimation())
				m_pObject->StopAnimUsingStartAnim(start.objectAnimation, end.objectAnimation);
			else
				m_pObject->PlayAnim(end.objectAnimation, false, false);
			SetState(STATE_HIDING);
		}
		break;
	case STATE_HIDING:
	{
		const jpog::AttachmentAnimation& end = m_pType->m_oEnd[m_iEndAnimation];
		const bool isPlaying = GetOwnerAnimObject()->IsAnimPlaying(end.ownerAnimation);
		if (!isPlaying)
		{
			GetOwnerAnimObject()->ChangeMoveAnimationSet(nullptr);
			GetOwnerAnimObject()->SetAutoBlend(true);
			SetState(STATE_HIDDEN);
			GetManualInteraction()->SetFinished();
			m_pInteraction.Release();
		}
		if (oldTime < end.attachTime && (m_fTime > end.attachTime || !isPlaying))
		{
			delete m_pObject;
			m_pObject = nullptr;
		}
		break;
	}
	default:
		break;
	}
	if (m_pObject)
		m_pObject->UpdateAnims(time, nullptr);
}

void AAttachmentObject::Show(int animation, bool isInstant)
{
	m_iStartAnimation = animation;
	if (isInstant)
	{
		AttachObject(true);
		GetOwnerAnimObject()->ChangeMoveAnimationSet(m_pType->m_pMoveAnimations);
		SetState(STATE_SHOWN);
		if (m_pInteraction)
		{
			GetManualInteraction()->SetFinished();
			m_pInteraction.Release();
		}
		return;
	}
	SetState(TryToAssignInteraction() ? STATE_STOPPING_TO_SHOW : STATE_WAITING_TO_SHOW);
}

void AAttachmentObject::Hide(int animation, bool isInstant)
{
	m_iEndAnimation = animation;
	if (!isInstant && m_pObject)
	{
		SetState(TryToAssignInteraction() ? STATE_STOPPING_TO_HIDE : STATE_WAITING_TO_HIDE);
		return;
	}
	delete m_pObject;
	m_pObject = nullptr;
	GetOwnerAnimObject()->ChangeMoveAnimationSet(nullptr);
	if (m_eState != STATE_HIDDEN)
		SetState(STATE_HIDDEN);
	if (m_pInteraction)
	{
		GetManualInteraction()->SetFinished();
		m_pInteraction.Release();
	}
}

void AAttachmentObject::OnRenderChange(bool isRendered)
{
	if (!isRendered)
		return;
	if (m_eState == STATE_SHOWN)
	{
		const ANamedAnimation& animation = m_pType->m_oStart[m_iStartAnimation].objectAnimation;
		if (animation.IsStartAnimation())
		{
			m_pObject->StopAllUserAnimationsInstant(false);
			m_pObject->PlayAnim(animation.GetLoopAnimFromStartName(), true, false);
		}
	}
	else if (m_eState == STATE_SHOWING)
	{
		const ANamedAnimation& animation = m_pType->m_oStart[m_iStartAnimation].objectAnimation;
		if (m_pObject && !m_pObject->IsAnimStatePlaying(animation))
			m_pObject->PlayAnim(animation, false, false);
	}
}

bool AAttachmentObject::TryToAssignInteraction()
{
	ASteer* steer = GetOwnerUnit()->GetSteerPointer();
	if (!steer->DoesSupportSteerInteraction() || steer->GetCurrentSteerInteraction())
		return false;
	m_pInteraction = Toshi::TManagedPtr<AManualInteraction>(new AManualInteraction(steer));
	steer->AssignSteerInteraction(m_pInteraction.Get());
	return true;
}

void AAttachmentObject::AttachObject(bool isInstant)
{
	delete m_pObject;
	m_pObject = nullptr;
	TCString file;
	file.Format("%s%s", "Data/Models/", m_pType->m_sModel.GetCString().GetString(0));
	m_pObject =
	    AAnimatableObject::LoadAnimatableObject(file, AFadeDist::TYPE_VISITOR, jpog::GetAttachmentSceneNode(), false);
	if (m_pType->m_iSkin != 0)
		m_pObject->SetSingleMaterial(m_pType->m_iSkin);
	AAnimatableObject* owner = GetOwnerAnimObject();
	if (ALocator* locator = owner->GetLocatorSet()->GetLocator(m_sLocator.GetCString()))
		m_pObject->AttachToUnit(owner, locator, nullptr);
	m_pObject->SetAutoBlend(false);
	const ANamedAnimation& animation = m_pType->m_oStart[m_iStartAnimation].objectAnimation;
	if (!isInstant)
		m_pObject->PlayAnim(animation, false, false);
	else if (animation.IsStartAnimation())
	{
		m_pObject->StopAllUserAnimationsInstant(false);
		m_pObject->PlayAnim(animation.GetLoopAnimFromStartName(), true, false);
	}
}

AManualInteraction* AAttachmentObject::GetManualInteraction()
{
	return m_pInteraction.Get();
}

AAnimatableObject* AAttachmentObject::GetOwnerAnimObject() const
{
	return GetOwnerUnit()->GetAnimatableObject();
}

AVisibleUnit* AAttachmentObject::GetOwnerUnit() const
{
	return static_cast<AVisibleUnit*>(m_pOwner->GetUnit());
}

void AAttachmentObject::SetState(State state)
{
	m_eState = state;
	m_fTime = 0.0f;
}

AAttachmentObject::State AAttachmentObject::GetState() const
{
	return m_eState;
}

bool AAttachmentObject::IsTransitionHiding() const
{
	return m_eState == STATE_HIDING;
}

bool AAttachmentObject::IsTransitionShowing() const
{
	return m_eState == STATE_SHOWING;
}

bool AAttachmentObject::IsHidden() const
{
	return m_eState == STATE_HIDDEN;
}

bool AAttachmentObject::IsShown() const
{
	return m_eState == STATE_SHOWN;
}

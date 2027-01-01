#include "game/ACameraMove.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationState.h"
#include "game/ACamera.h"
#include "game/ALocator.h"
#include "game/AModel.h"
#include "game/ANamedAnimation.h"
#include "game/SaveLists.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ACameraMove::Camera, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(ACameraMove::Transition, TObject)
JPOG_DEFINE_CLASS(ACameraMove::ReferenceTransition, ACameraMove::Transition)
JPOG_DEFINE_CLASS(ACameraMove::AttachmentTransition, ACameraMove::Transition)
JPOG_DEFINE_CLASS(ACameraMove::BlendTransition, ACameraMove::Transition)
JPOG_DEFINE_CLASS(ACameraMove::BlendOutTransition, ACameraMove::BlendTransition)
JPOG_DEFINE_CLASS(ACameraMove::BlendInOutTransition, ACameraMove::Transition)
JPOG_DEFINE_CLASS(ACameraMove::DirectTransition, ACameraMove::Transition)
JPOG_DEFINE_CLASS(ACameraMove::ReverseTransition, ACameraMove::Transition)
JPOG_DEFINE_CLASS(ACameraMove::TimeScaleTransition, ACameraMove::Transition)
JPOG_DEFINE_CLASS(ACameraMove::SequenceTransition, ACameraMove::Transition)
JPOG_DEFINE_CLASS_WITH_VERSION(ACameraMove::StaticCameraTransition, ACameraMove::Transition, 0x20000)
JPOG_DEFINE_CLASS_WITH_VERSION(ACameraMove::DynamicCameraTransition, ACameraMove::Transition, 0x20000)

namespace ACameraMove
{

// The original leaves the position and the orientation as they are.
Camera::Camera()
    : m_oPosition(0.0f, 0.0f, 0.0f), m_oOrientation(0.0f, 0.0f, 0.0f, 1.0f),
      m_fFieldOfView(ACamera::DEFAULT_FIELDOFVIEW)
{
}

Camera::Camera(const Camera& other) = default;

Camera::Camera(const ACamera& camera) : Camera()
{
	SetFrom(camera);
}

Camera::~Camera() = default;

Camera& Camera::operator=(const Camera& other)
{
	SetFrom(other);
	return *this;
}

void Camera::operator=(const ACamera& camera)
{
	SetFrom(camera);
}

void Camera::SetFrom(const Camera& other)
{
	m_oPosition = other.m_oPosition;
	m_oOrientation = other.m_oOrientation;
	m_fFieldOfView = other.m_fFieldOfView;
}

void Camera::SetFrom(const ACamera& camera)
{
	m_oPosition = camera.GetPosition();
	m_oOrientation = camera.GetOrientation();
	m_fFieldOfView = camera.GetFieldOfView();
}

void Camera::SetFrom(const TMatrix44& transform)
{
	transform.GetTranslate(m_oPosition);
	TMatrix44::MatToQuat(m_oOrientation, transform);
}

void Camera::Interpolate(const Camera& from, const Camera& to, float time)
{
	m_oPosition = from.m_oPosition * (1.0f - time) + to.m_oPosition * time;
	m_oOrientation.Slerp(from.m_oOrientation, to.m_oOrientation, time);
	m_fFieldOfView = TMath::LERP(from.m_fFieldOfView, to.m_fFieldOfView, time);
}

void Camera::SetPosition(const TVector3& position)
{
	m_oPosition = position;
}

const TVector3& Camera::GetPosition() const
{
	return m_oPosition;
}

void Camera::SetFacing(const TVector3& direction)
{
	m_oOrientation.SetVectorDirection(direction, TQuaternion::VEC3_ZERO_ROTATION);
}

void Camera::SetFacing(const TQuaternion& orientation)
{
	m_oOrientation = orientation;
}

void Camera::GetFacing(TVector3& direction) const
{
	TQuaternion::RotateVector(direction, m_oOrientation, TQuaternion::VEC3_ZERO_ROTATION);
}

void Camera::GetFacing(TQuaternion& orientation) const
{
	orientation = m_oOrientation;
}

void Camera::SetFieldOfView(float angle)
{
	m_fFieldOfView = angle;
}

float Camera::GetFieldOfView() const
{
	return m_fFieldOfView;
}

bool Camera::Serialise(ASaveData& data)
{
	data.PutValue("Pos", m_oPosition);
	data.PutValue("Rot", m_oOrientation);
	data.PutValue("Fov", m_fFieldOfView);
	return true;
}

bool Camera::Deserialise(ASaveData& data)
{
	data.GetValue("Pos", m_oPosition);
	data.GetValue("Rot", m_oOrientation);
	if (data.GetClassVersionMajor(m_sClass) > 0)
		data.GetValue("Fov", m_fFieldOfView);
	else
		m_fFieldOfView = ACamera::DEFAULT_FIELDOFVIEW;
	return true;
}

Transition::Transition() = default;
Transition::Transition(const Transition& other) = default;
Transition::~Transition() = default;

void Transition::GetStartFrame(Camera& camera)
{
	GetFrameData(0.0f, camera);
}

void Transition::GetEndFrame(Camera& camera)
{
	GetFrameData(GetLength(), camera);
}

bool Transition::Serialise(ASaveData&)
{
	return true;
}

bool Transition::Deserialise(ASaveData&)
{
	return true;
}

ReferenceTransition::ReferenceTransition() : m_pChild(nullptr)
{
}

ReferenceTransition::ReferenceTransition(Transition* child) : m_pChild(child)
{
}

ReferenceTransition::ReferenceTransition(const ReferenceTransition& other) = default;
ReferenceTransition::~ReferenceTransition() = default;

void ReferenceTransition::GetStartFrame(Camera& camera)
{
	m_pChild->GetStartFrame(camera);
}

void ReferenceTransition::GetEndFrame(Camera& camera)
{
	m_pChild->GetEndFrame(camera);
}

float ReferenceTransition::GetLength()
{
	return m_pChild->GetLength();
}

void ReferenceTransition::GetFrameData(float time, Camera& camera)
{
	m_pChild->GetFrameData(time, camera);
}

bool ReferenceTransition::Serialise(ASaveData&)
{
	return true;
}

bool ReferenceTransition::Deserialise(ASaveData&)
{
	return true;
}

void ReferenceTransition::SetChild(Transition* child)
{
	m_pChild = child;
}

AttachmentTransition::AttachmentTransition() : m_iBone(-1), m_pSequence(nullptr), m_iSequence(-1), m_pObject(nullptr)
{
}

AttachmentTransition::AttachmentTransition(AAnimatableObject* object, const ANamedAnimation& animation,
                                           ALocator* locator)
    : AttachmentTransition()
{
	Set(object, animation, locator);
}

AttachmentTransition::AttachmentTransition(const AttachmentTransition& other) = default;
AttachmentTransition::~AttachmentTransition() = default;

void AttachmentTransition::Set(AAnimatableObject* object, const ANamedAnimation& animation, ALocator* locator)
{
	const AAnimationState* state = object->GetObjectType()->GetState(animation.m_eState);
	if (!state)
		return;
	// The state's animations count from 1. The original doesn't check for 0, which is none.
	m_iSequence = static_cast<int>(state->GetAnimationID(animation.m_sName)) - 1;
	Toshi::TSkeleton* skeleton =
	    object->GetModelInstance()->GetSequence()->GetModelInstance()->GetSkeletonInstance()->GetSkeleton();
	m_pSequence = m_iSequence < 0 ? nullptr : skeleton->GetSequence(m_iSequence);
	if (!m_pSequence)
		return;
	m_iBone = locator->GetID();
	m_pObject = object;
}

float AttachmentTransition::GetLength()
{
	return m_pSequence ? m_pSequence->GetLength() : 0.0f;
}

void AttachmentTransition::GetFrameData(float time, Camera& camera)
{
	if (!m_pSequence)
		return;
	TMath::Clip(time, 0.0f, GetLength());
	TMatrix44 bone = TMatrix44::IDENTITY;
	GetBoneTransform(time, bone);
	TMatrix44 transform;
	m_pObject->GetModelInstance()->GetSequence()->GetTransformObject()->GetLocalMatrix(transform);
	transform.Multiply(bone);
	camera.SetFrom(transform);
}

void AttachmentTransition::GetBoneTransform(float time, TMatrix44& transform) const
{
	if (m_iSequence < 0 || m_iBone < 0)
		return;
	transform = TMatrix44::IDENTITY;
	m_pObject->GetModelInstance()
	    ->GetSequence()
	    ->GetModelInstance()
	    ->GetSkeletonInstance()
	    ->GetSkeleton()
	    ->GetBoneTransform(m_iBone, m_iSequence, time, transform);
	transform.RotateY(TMath::HALF_PI);
}

bool AttachmentTransition::Serialise(ASaveData&)
{
	return true;
}

bool AttachmentTransition::Deserialise(ASaveData&)
{
	return true;
}

BlendTransition::BlendTransition() : BlendTransition(nullptr, nullptr, 0.0f, 0.0f)
{
}

BlendTransition::BlendTransition(Transition* first, Transition* second, float start, float blendLength)
    : m_pFirst(first), m_pSecond(second), m_fStart(start), m_fBlendLength(blendLength)
{
}

BlendTransition::BlendTransition(const BlendTransition& other) = default;

BlendTransition::~BlendTransition()
{
	delete m_pFirst;
	delete m_pSecond;
}

void BlendTransition::Set(Transition* first, Transition* second, float start, float blendLength)
{
	delete m_pFirst;
	delete m_pSecond;
	m_pFirst = first;
	m_pSecond = second;
	m_fStart = start;
	m_fBlendLength = blendLength;
}

float BlendTransition::GetLength()
{
	return m_fStart + std::max(m_pSecond->GetLength(), m_fBlendLength);
}

void BlendTransition::GetFrameData(float time, Camera& camera)
{
	if (time < m_fStart)
	{
		m_pFirst->GetFrameData(time, camera);
	}
	else if (time < m_fStart + m_fBlendLength && m_fBlendLength > TMath::FLOATEPSILON)
	{
		Camera first;
		Camera second;
		m_pFirst->GetFrameData(time, first);
		m_pSecond->GetFrameData(time - m_fStart, second);
		camera.Interpolate(first, second, (time - m_fStart) / m_fBlendLength);
	}
	else
	{
		m_pSecond->GetFrameData(time - m_fStart, camera);
	}
}

bool BlendTransition::Serialise(ASaveData& data)
{
	jpog::SaveObject(data, m_pFirst);
	jpog::SaveObject(data, m_pSecond);
	data.PutValue("Start", m_fStart);
	data.PutValue("Length", m_fBlendLength);
	return true;
}

// As with the other classes here, the original doesn't delete the parts that this one has already.
bool BlendTransition::Deserialise(ASaveData& data)
{
	m_pFirst = jpog::LoadObject<Transition>(data);
	m_pSecond = jpog::LoadObject<Transition>(data);
	data.GetValue("Start", m_fStart);
	data.GetValue("Length", m_fBlendLength);
	return true;
}

BlendOutTransition::BlendOutTransition() = default;

BlendOutTransition::BlendOutTransition(Transition* first, Transition* second, float blendLength)
    : BlendTransition(first, second, std::max(first->GetLength() - blendLength, 0.0f), blendLength)
{
}

BlendOutTransition::BlendOutTransition(const BlendOutTransition& other) = default;
BlendOutTransition::~BlendOutTransition() = default;

BlendInOutTransition::BlendInOutTransition() : BlendInOutTransition(nullptr, nullptr, nullptr, 0.0f)
{
}

BlendInOutTransition::BlendInOutTransition(Transition* in, Transition* middle, Transition* out, float blendLength)
    : m_pIn(in), m_pMiddle(middle), m_pOut(out), m_fBlendLength(blendLength)
{
}

BlendInOutTransition::BlendInOutTransition(const BlendInOutTransition& other) = default;

BlendInOutTransition::~BlendInOutTransition()
{
	delete m_pIn;
	delete m_pMiddle;
	delete m_pOut;
}

float BlendInOutTransition::GetLength()
{
	const float in = std::max(m_pIn->GetLength(), m_fBlendLength);
	const float middle = std::max(m_pMiddle->GetLength() - 2.0f * m_fBlendLength, 0.0f);
	const float out = std::max(m_pOut->GetLength(), m_fBlendLength);
	return in + middle + out;
}

void BlendInOutTransition::GetFrameData(float time, Camera& camera)
{
	const float middleStart = std::max(m_pIn->GetLength() - m_fBlendLength, 0.0f);
	const float middleLength = m_pMiddle->GetLength();
	if (time < middleStart)
	{
		m_pIn->GetFrameData(time, camera);
		return;
	}
	const float middleTime = time - middleStart;
	if (time < m_fBlendLength + middleStart && m_fBlendLength > TMath::FLOATEPSILON)
	{
		Blend(camera, m_pIn, time, m_pMiddle, middleTime, middleTime / m_fBlendLength);
		return;
	}
	const float outStart = std::max(middleLength - m_fBlendLength + middleStart, m_fBlendLength + middleStart);
	const float outTime = time - outStart;
	if (time < outStart)
		m_pMiddle->GetFrameData(middleTime, camera);
	else if (time < m_fBlendLength + outStart && m_fBlendLength > TMath::FLOATEPSILON)
		Blend(camera, m_pMiddle, middleTime, m_pOut, outTime, outTime / m_fBlendLength);
	else
		m_pOut->GetFrameData(outTime, camera);
}

void BlendInOutTransition::Blend(Camera& camera, Transition* from, float fromTime, Transition* to, float toTime,
                                 float blend)
{
	Camera first;
	Camera second;
	from->GetFrameData(fromTime, first);
	to->GetFrameData(toTime, second);
	camera.Interpolate(first, second, blend);
}

bool BlendInOutTransition::Serialise(ASaveData& data)
{
	jpog::SaveObject(data, m_pIn);
	jpog::SaveObject(data, m_pMiddle);
	jpog::SaveObject(data, m_pOut);
	data.PutValue("Length", m_fBlendLength);
	return true;
}

bool BlendInOutTransition::Deserialise(ASaveData& data)
{
	m_pIn = jpog::LoadObject<Transition>(data);
	m_pMiddle = jpog::LoadObject<Transition>(data);
	m_pOut = jpog::LoadObject<Transition>(data);
	data.PutValue("Length",
	              m_fBlendLength); // Quirk `camera-move-length`: a mistake of the original: the length isn't loaded
	return true;
}

DirectTransition::DirectTransition() : m_fLength(0.0f)
{
}

DirectTransition::DirectTransition(const Camera& start, const Camera& end, float length)
    : m_oStart(start), m_oEnd(end), m_fLength(length)
{
}

DirectTransition::DirectTransition(const DirectTransition& other) = default;
DirectTransition::~DirectTransition() = default;

void DirectTransition::Set(const Camera& start, const Camera& end, float length)
{
	m_oStart.SetFrom(start);
	m_oEnd.SetFrom(end);
	m_fLength = length;
}

void DirectTransition::SetTime(float length)
{
	m_fLength = length;
}

void DirectTransition::SetStartFrame(const Camera& camera)
{
	m_oStart.SetFrom(camera);
}

void DirectTransition::SetEndFrame(const Camera& camera)
{
	m_oEnd.SetFrom(camera);
}

void DirectTransition::GetStartFrame(Camera& camera)
{
	camera.SetFrom(m_oStart);
}

void DirectTransition::GetEndFrame(Camera& camera)
{
	camera.SetFrom(m_oEnd);
}

float DirectTransition::GetLength()
{
	return m_fLength;
}

void DirectTransition::GetFrameData(float time, Camera& camera)
{
	if (m_fLength < TMath::FLOATEPSILON)
		camera.SetFrom(m_oEnd);
	else
		camera.Interpolate(m_oStart, m_oEnd, std::min(time / m_fLength, 1.0f));
}

bool DirectTransition::Serialise(ASaveData& data)
{
	m_oStart.Serialise(data);
	m_oEnd.Serialise(data);
	data.PutValue("Time", m_fLength);
	return true;
}

bool DirectTransition::Deserialise(ASaveData& data)
{
	m_oStart.Deserialise(data);
	m_oEnd.Deserialise(data);
	data.GetValue("Time", m_fLength);
	return true;
}

ReverseTransition::ReverseTransition() : m_pChild(nullptr), m_fLength(0.0f)
{
}

ReverseTransition::ReverseTransition(Transition* child) : m_pChild(child), m_fLength(child->GetLength())
{
}

ReverseTransition::ReverseTransition(const ReverseTransition& other) = default;

ReverseTransition::~ReverseTransition()
{
	delete m_pChild;
}

void ReverseTransition::Set(Transition* child)
{
	delete m_pChild;
	m_pChild = child;
	m_fLength = child->GetLength();
}

void ReverseTransition::GetStartFrame(Camera& camera)
{
	GetFrameData(m_fLength, camera);
}

void ReverseTransition::GetEndFrame(Camera& camera)
{
	GetFrameData(0.0f, camera);
}

float ReverseTransition::GetLength()
{
	return m_fLength;
}

void ReverseTransition::GetFrameData(float time, Camera& camera)
{
	m_pChild->GetFrameData(m_fLength - time, camera);
}

bool ReverseTransition::Serialise(ASaveData& data)
{
	jpog::SaveObject(data, m_pChild);
	data.PutValue("Length", m_fLength);
	return true;
}

bool ReverseTransition::Deserialise(ASaveData& data)
{
	m_pChild = jpog::LoadObject<Transition>(data);
	data.GetValue("Length", m_fLength);
	return true;
}

TimeScaleTransition::TimeScaleTransition() : m_pChild(nullptr), m_fTimeScale(0.0f), m_fSpeed(0.0f)
{
}

TimeScaleTransition::TimeScaleTransition(Transition* child, float timeScale) : m_pChild(child)
{
	SetTimeScale(timeScale);
}

TimeScaleTransition::TimeScaleTransition(const TimeScaleTransition& other) = default;

TimeScaleTransition::~TimeScaleTransition()
{
	delete m_pChild;
}

void TimeScaleTransition::Set(Transition* child, float timeScale)
{
	delete m_pChild;
	m_pChild = child;
	SetTimeScale(timeScale);
}

void TimeScaleTransition::SetTimeScale(float timeScale)
{
	m_fTimeScale = timeScale;
	m_fSpeed = timeScale > TMath::FLOATEPSILON ? 1.0f / timeScale : 0.0f;
}

float TimeScaleTransition::GetLength()
{
	return m_pChild->GetLength() * m_fTimeScale;
}

void TimeScaleTransition::GetFrameData(float time, Camera& camera)
{
	if (m_fTimeScale < TMath::FLOATEPSILON)
		m_pChild->GetEndFrame(camera);
	else
		m_pChild->GetFrameData(time * m_fSpeed, camera);
}

bool TimeScaleTransition::Serialise(ASaveData& data)
{
	jpog::SaveObject(data, m_pChild);
	data.PutValue("TimeScale", m_fTimeScale);
	return true;
}

bool TimeScaleTransition::Deserialise(ASaveData& data)
{
	m_pChild = jpog::LoadObject<Transition>(data);
	data.GetValue("TimeScale", m_fTimeScale);
	SetTimeScale(m_fTimeScale);
	return true;
}

SequenceTransition::SequenceTransition() : m_oTransitions(10, 0)
{
}

SequenceTransition::SequenceTransition(const SequenceTransition& other) = default;

SequenceTransition::~SequenceTransition()
{
	jpog::DeleteObjects(m_oTransitions);
}

void SequenceTransition::Add(Transition* transition)
{
	m_oTransitions.Push(transition);
}

Transition* SequenceTransition::operator[](int index)
{
	return m_oTransitions[index];
}

int SequenceTransition::GetNumTransitions() const
{
	return m_oTransitions.GetNumElements();
}

float SequenceTransition::GetLength()
{
	float length = 0.0f;
	for (int i = 0; i < GetNumTransitions(); ++i)
		length += m_oTransitions[i]->GetLength();
	return length;
}

void SequenceTransition::GetFrameData(float time, Camera& camera)
{
	float start = 0.0f;
	for (int i = 0; i < GetNumTransitions(); ++i)
	{
		const float end = m_oTransitions[i]->GetLength() + start;
		if (time < end)
		{
			m_oTransitions[i]->GetFrameData(time - start, camera);
			return;
		}
		start = end;
	}
	if (GetNumTransitions() == 0)
		return;
	if (Transition* last = m_oTransitions[GetNumTransitions() - 1])
		last->GetFrameData(last->GetLength(), camera);
}

bool SequenceTransition::Serialise(ASaveData& data)
{
	jpog::SaveObjects(data, m_oTransitions);
	return true;
}

bool SequenceTransition::Deserialise(ASaveData& data)
{
	jpog::DeleteObjects(m_oTransitions);
	jpog::LoadObjects(data, m_oTransitions);
	return true;
}

StaticCameraTransition::StaticCameraTransition() = default;
StaticCameraTransition::StaticCameraTransition(const StaticCameraTransition& other) = default;
StaticCameraTransition::~StaticCameraTransition() = default;

Camera& StaticCameraTransition::GetCamera()
{
	return m_oCamera;
}

const Camera& StaticCameraTransition::GetCamera() const
{
	return m_oCamera;
}

void StaticCameraTransition::GetStartFrame(Camera& camera)
{
	camera.SetFrom(m_oCamera);
}

void StaticCameraTransition::GetEndFrame(Camera& camera)
{
	camera.SetFrom(m_oCamera);
}

float StaticCameraTransition::GetLength()
{
	return 0.0f;
}

void StaticCameraTransition::GetFrameData(float, Camera& camera)
{
	camera.SetFrom(m_oCamera);
}

bool StaticCameraTransition::Serialise(ASaveData& data)
{
	m_oCamera.Serialise(data);
	return true;
}

bool StaticCameraTransition::Deserialise(ASaveData& data)
{
	if (data.GetClassVersionMajor(m_sClass) >= 2)
		m_oCamera.Deserialise(data);
	return true;
}

DynamicCameraTransition::DynamicCameraTransition() : m_oUpdateEmitter(this)
{
}

DynamicCameraTransition::DynamicCameraTransition(const DynamicCameraTransition& other) = default;
DynamicCameraTransition::~DynamicCameraTransition() = default;

Camera& DynamicCameraTransition::GetCamera()
{
	return m_oCamera;
}

const Camera& DynamicCameraTransition::GetCamera() const
{
	return m_oCamera;
}

void DynamicCameraTransition::Update()
{
	DynamicCameraUpdateEvent event;
	m_oUpdateEmitter.Throw(&event);
}

void DynamicCameraTransition::GetStartFrame(Camera& camera)
{
	Update();
	camera.SetFrom(m_oCamera);
}

void DynamicCameraTransition::GetEndFrame(Camera& camera)
{
	Update();
	camera.SetFrom(m_oCamera);
}

float DynamicCameraTransition::GetLength()
{
	return 0.0f;
}

void DynamicCameraTransition::GetFrameData(float, Camera& camera)
{
	Update();
	camera.SetFrom(m_oCamera);
}

bool DynamicCameraTransition::Serialise(ASaveData& data)
{
	m_oCamera.Serialise(data);
	return true;
}

bool DynamicCameraTransition::Deserialise(ASaveData& data)
{
	if (data.GetClassVersionMajor(m_sClass) >= 2)
		m_oCamera.Deserialise(data);
	return true;
}

} // namespace ACameraMove

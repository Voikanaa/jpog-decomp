// The curves of ACameraMove::HermiteTransition: cubic for the position, a "squad" of quaternions for the orientation.

#include "game/ACameraMove.h"
#include "game/SaveLists.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector3;
using Toshi::TVector4;

JPOG_DEFINE_CLASS_WITH_VERSION(ACameraMove::HermiteKey, TObject, 0x10001)
JPOG_DEFINE_CLASS_WITH_VERSION(ACameraMove::HermiteTransition, ACameraMove::Transition, 0x10002)

namespace
{

float Sin(double angle)
{
	return static_cast<float>(std::sin(angle));
}

float SquareRoot(float value)
{
	return static_cast<float>(std::sqrt(static_cast<double>(value)));
}

} // namespace

namespace ACameraMove
{

const TMatrix44 HermiteTransition::m_mHermiteMat(2.0f, -2.0f, 1.0f, 1.0f, -3.0f, 3.0f, -2.0f, -1.0f, 0.0f, 0.0f, 1.0f,
                                                 0.0f, 1.0f, 0.0f, 0.0f, 0.0f);

// The original doesn't initialise the values.
HermiteKey::HermiteKey()
    : m_oPosition(0.0f, 0.0f, 0.0f), m_oTangent(0.0f, 0.0f, 0.0f), m_oOrientation(0.0f, 0.0f, 0.0f, 1.0f),
      m_fTime(0.0f), m_oInnerQuadPoint(0.0f, 0.0f, 0.0f, 1.0f)
{
}

HermiteKey::HermiteKey(const HermiteKey& other) = default;
HermiteKey::~HermiteKey() = default;

bool HermiteKey::Serialise(ASaveData& data)
{
	data.PutValue("Pos", m_oPosition);
	data.PutValue("PosTang", m_oTangent);
	data.PutValue("Orientation", m_oOrientation);
	data.PutValue("Time", m_fTime);
	data.PutValue("InnerQuadPoint", m_oInnerQuadPoint);
	return true;
}

bool HermiteKey::Deserialise(ASaveData& data)
{
	data.GetValue("Pos", m_oPosition);
	data.GetValue("PosTang", m_oTangent);
	data.GetValue("Orientation", m_oOrientation);
	data.GetValue("Time", m_fTime);
	if (data.GetClassVersionMinor(m_sClass) > 0)
		data.GetValue("InnerQuadPoint", m_oInnerQuadPoint);
	return true;
}

HermiteTransition::HermiteTransition() : m_bRefresh(false)
{
}

HermiteTransition::~HermiteTransition() = default;

void HermiteTransition::AddKey(const Camera& camera, float time)
{
	auto* key = new HermiteKey();
	key->m_oPosition = camera.GetPosition();
	camera.GetFacing(key->m_oOrientation);
	key->m_fTime = time;
	m_oKeys.InsertTail(key);
	m_bRefresh = true;
}

void HermiteTransition::AddKeyToFront(const Camera& camera, float time)
{
	auto* key = new HermiteKey();
	key->m_oPosition = camera.GetPosition();
	camera.GetFacing(key->m_oOrientation);
	key->m_fTime = 0.0f;
	for (HermiteKey* other = m_oKeys.Begin(); other != m_oKeys.End(); other = other->Next())
		other->m_fTime += time;
	m_oKeys.InsertHead(key);
	m_bRefresh = true;
}

void HermiteTransition::ClearKeys()
{
	m_oKeys.DeleteAll();
	m_bRefresh = true;
}

HermiteKey* HermiteTransition::GetFirstKey()
{
	return m_oKeys.Begin();
}

HermiteKey* HermiteTransition::GetLastKey()
{
	return m_oKeys.Last();
}

float HermiteTransition::GetLength()
{
	return m_oKeys.IsEmpty() ? 0.0f : m_oKeys.Last()->m_fTime;
}

void HermiteTransition::GetFrameData(float time, Camera& camera)
{
	if (m_oKeys.IsEmpty())
		return; // the original crashes
	TMath::Clip(time, 0.0f, m_oKeys.Last()->m_fTime);
	if (m_bRefresh)
		RefreshTangents();
	const HermiteKey* to = m_oKeys.Begin();
	while (to != m_oKeys.Last() && to->m_fTime < time)
		to = to->Next();
	// Before a first key that is late the original reads whatever comes before the list.
	const HermiteKey* from = to->m_fTime == time || to == m_oKeys.Begin() ? to : to->Prev();

	const float length = to->m_fTime - from->m_fTime;
	const float ratio = length > TMath::FLOATEPSILON ? (time - from->m_fTime) / length : 0.0f;
	TVector3 position;
	GetHermite(position, from->m_oPosition, from->m_oTangent, to->m_oPosition, to->m_oTangent, ratio);
	camera.SetPosition(position);
	camera.SetFacing(
	    QuatSquad(from->m_oOrientation, from->m_oInnerQuadPoint, to->m_oInnerQuadPoint, to->m_oOrientation, ratio));
}

bool HermiteTransition::Serialise(ASaveData& data)
{
	data.PutValue("Refresh", m_bRefresh);
	jpog::SaveList(data, m_oKeys);
	return true;
}

bool HermiteTransition::Deserialise(ASaveData& data)
{
	data.GetValue("Refresh", m_bRefresh);
	if (data.GetClassVersionMinor(m_sClass) < 2)
		m_bRefresh = true;
	jpog::LoadList(data, m_oKeys);
	return true;
}

// Does nothing for a single key, whose tangent doesn't matter.
void HermiteTransition::RefreshTangents()
{
	if (m_oKeys.Begin() == m_oKeys.Last())
		return;
	for (HermiteKey* key = m_oKeys.Begin(); key != m_oKeys.End(); key = key->Next())
	{
		const HermiteKey* previous = key == m_oKeys.Begin() ? key : key->Prev();
		HermiteKey* next = key == m_oKeys.Last() ? key : key->Next();
		if (next != key)
		{
			// The shorter way round.
			const TQuaternion& a = next->m_oOrientation;
			const TQuaternion& b = key->m_oOrientation;
			if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0.0f)
				next->m_oOrientation = TQuaternion(-a.x, -a.y, -a.z, -a.w);
		}
		CalcCardinalSplineTangent(key->m_oTangent, previous->m_oPosition, next->m_oPosition, 0.5f);
		key->m_oInnerQuadPoint =
		    QuatCalcInnerQuadPoint(previous->m_oOrientation, key->m_oOrientation, next->m_oOrientation);
	}
	m_bRefresh = false;
}

void HermiteTransition::GetHermite(TVector3& position, const TVector3& from, const TVector3& fromTangent,
                                   const TVector3& to, const TVector3& toTangent, float time) const
{
	const float square = time * time;
	const TVector4 weights = m_mHermiteMat * TVector4(time * square, square, time, 1.0f);
	position = from * weights.x + to * weights.y + fromTangent * weights.z + toTangent * weights.w;
}

void HermiteTransition::CalcCardinalSplineTangent(TVector3& tangent, const TVector3& previous, const TVector3& next,
                                                  float tension) const
{
	tangent = (next - previous) * tension;
}

TQuaternion HermiteTransition::QuatLog(const TQuaternion& quat)
{
	TQuaternion unit = quat;
	unit /= SquareRoot(unit.z * unit.z + (unit.y * unit.y + unit.x * unit.x) + unit.w * unit.w);
	const double angle = std::acos(static_cast<double>(unit.w)); // not rounded in the original either
	const float sinAngle = Sin(angle);
	if (!(sinAngle > 0.0f))
		return TQuaternion(0.0f, 0.0f, 0.0f, 0.0f);
	const auto scale = [angle, sinAngle](float value) { return static_cast<float>(value * angle) / sinAngle; };
	return TQuaternion(scale(unit.x), scale(unit.y), scale(unit.z), 0.0f);
}

TQuaternion HermiteTransition::QuatExp(const TQuaternion& quat)
{
	const float angle = SquareRoot(quat.x * quat.x + quat.y * quat.y + quat.z * quat.z);
	const float sinAngle = Sin(static_cast<double>(angle));
	const float cosAngle = static_cast<float>(std::cos(static_cast<double>(angle)));
	if (!(angle > 0.0f))
		return TQuaternion(0.0f, 0.0f, 0.0f, cosAngle);
	return TQuaternion(quat.x * sinAngle / angle, quat.y * sinAngle / angle, quat.z * sinAngle / angle, cosAngle);
}

TQuaternion HermiteTransition::QuatSlerpNoInvert(const TQuaternion& from, const TQuaternion& to, float time)
{
	const float cosAngle = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w;
	if (cosAngle > -1.0f + TQuaternion::DELTA && cosAngle < 1.0f - TQuaternion::DELTA)
	{
		const double angle = std::acos(static_cast<double>(cosAngle));
		const float toWeight = Sin(static_cast<double>(static_cast<float>(time * angle)));
		const float fromWeight = Sin(static_cast<double>(static_cast<float>((1.0f - time) * angle)));
		return (from * fromWeight + to * toWeight) / Sin(angle);
	}
	TQuaternion result(TMath::LERP(from.x, to.x, time), TMath::LERP(from.y, to.y, time),
	                   TMath::LERP(from.z, to.z, time), TMath::LERP(from.w, to.w, time));
	result /= SquareRoot(result.w * result.w + (result.x * result.x + result.y * result.y + result.z * result.z));
	return result;
}

TQuaternion HermiteTransition::QuatSquad(const TQuaternion& from, const TQuaternion& fromPoint,
                                         const TQuaternion& toPoint, const TQuaternion& to, float time)
{
	return QuatSlerpNoInvert(QuatSlerpNoInvert(from, to, time), QuatSlerpNoInvert(fromPoint, toPoint, time),
	                         (time + time) * (1.0f - time));
}

TQuaternion HermiteTransition::QuatCalcInnerQuadPoint(const TQuaternion& previous, const TQuaternion& current,
                                                      const TQuaternion& next)
{
	const TQuaternion inverse(-current.x, -current.y, -current.z, current.w);
	return current * QuatExp((QuatLog(inverse * previous) + QuatLog(inverse * next)) / -4.0f);
}

} // namespace ACameraMove

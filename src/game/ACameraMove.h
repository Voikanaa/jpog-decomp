#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

class AAnimatableObject;
class ACamera;
class ALocator;
class ANamedAnimation;
class ASaveData;

namespace Toshi
{
class TSkeletonSequence;
}

// How missions move the camera (SimJP.exe): a Transition gives the view at any time, and some of them combine others.
// Those own their parts, but copies share them, as in the original: only one of the copies may be deleted. Times are in
// seconds.
namespace ACameraMove
{

// What a camera sees at one moment.
class Camera : public Toshi::TObject
{
public:
	Camera();
	Camera(const Camera& other);
	explicit Camera(const ACamera& camera);
	~Camera() override;
	Camera& operator=(const Camera& other);
	void operator=(const ACamera& camera);

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void SetFrom(const Camera& other);
	void SetFrom(const ACamera& camera);
	void SetFrom(const Toshi::TMatrix44& transform); // the field of view stays
	void Interpolate(const Camera& from, const Camera& to, float time);

	void SetPosition(const Toshi::TVector3& position);
	const Toshi::TVector3& GetPosition() const;
	void SetFacing(const Toshi::TVector3& direction);
	void SetFacing(const Toshi::TQuaternion& orientation);
	void GetFacing(Toshi::TVector3& direction) const;
	void GetFacing(Toshi::TQuaternion& orientation) const;
	void SetFieldOfView(float angle); // in radians
	float GetFieldOfView() const;

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TVector3 m_oPosition;
	Toshi::TQuaternion m_oOrientation;
	float m_fFieldOfView;
};

JPOG_ASSERT_SIZE(Camera, 0x24);

class Transition : public Toshi::TObject
{
public:
	Transition();
	Transition(const Transition& other);
	~Transition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void GetStartFrame(Camera& camera);
	virtual void GetEndFrame(Camera& camera);
	virtual float GetLength() = 0;
	virtual void GetFrameData(float time, Camera& camera) = 0;
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(Transition, 0x4);

// Another transition, which it doesn't own. Isn't saved.
class ReferenceTransition : public Transition
{
public:
	ReferenceTransition();
	explicit ReferenceTransition(Transition* child);
	ReferenceTransition(const ReferenceTransition& other);
	~ReferenceTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void GetStartFrame(Camera& camera) override;
	void GetEndFrame(Camera& camera) override;
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	virtual void SetChild(Transition* child);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Transition* m_pChild;
};

JPOG_ASSERT_SIZE(ReferenceTransition, 0x8);

// Moves with a model's animation. Isn't saved.
class AttachmentTransition : public Transition
{
public:
	AttachmentTransition();
	AttachmentTransition(AAnimatableObject* object, const ANamedAnimation& animation, ALocator* locator);
	AttachmentTransition(const AttachmentTransition& other);
	~AttachmentTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Nothing changes if the object doesn't have the animation.
	void Set(AAnimatableObject* object, const ANamedAnimation& animation, ALocator* locator);
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override; // the field of view stays
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

protected:
	void GetBoneTransform(float time, Toshi::TMatrix44& transform) const;

private:
	int m_iBone;
	Toshi::TSkeletonSequence* m_pSequence;
	int m_iSequence;
	AAnimatableObject* m_pObject;
};

JPOG_ASSERT_SIZE(AttachmentTransition, 0x14);

// One after another; from `start` on the second replaces the first within the blend time.
class BlendTransition : public Transition
{
public:
	BlendTransition();
	BlendTransition(Transition* first, Transition* second, float start, float blendLength);
	BlendTransition(const BlendTransition& other);
	~BlendTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Set(Transition* first, Transition* second, float start, float blendLength);
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Transition* m_pFirst;
	Transition* m_pSecond;
	float m_fStart;
	float m_fBlendLength;
};

// The same, at the end of the first.
class BlendOutTransition : public BlendTransition
{
public:
	BlendOutTransition();
	BlendOutTransition(Transition* first, Transition* second, float blendLength);
	BlendOutTransition(const BlendOutTransition& other);
	~BlendOutTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

// Three transitions; the second one starts at the end of the first and ends at the start of the third.
class BlendInOutTransition : public Transition
{
public:
	BlendInOutTransition();
	BlendInOutTransition(Transition* in, Transition* middle, Transition* out, float blendLength);
	BlendInOutTransition(const BlendInOutTransition& other);
	~BlendInOutTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void Blend(Camera& camera, Transition* from, float fromTime, Transition* to, float toTime, float blend);

	Transition* m_pIn;
	Transition* m_pMiddle;
	Transition* m_pOut;
	float m_fBlendLength;
};

// Straight from one view to another.
class DirectTransition : public Transition
{
public:
	DirectTransition();
	DirectTransition(const Camera& start, const Camera& end, float length);
	DirectTransition(const DirectTransition& other);
	~DirectTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Set(const Camera& start, const Camera& end, float length);
	void SetTime(float length);
	void SetStartFrame(const Camera& camera);
	void SetEndFrame(const Camera& camera);
	void GetStartFrame(Camera& camera) override;
	void GetEndFrame(Camera& camera) override;
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Camera m_oStart;
	Camera m_oEnd;
	float m_fLength;
};

JPOG_ASSERT_SIZE(DirectTransition, 0x50);

// Another one backwards.
class ReverseTransition : public Transition
{
public:
	ReverseTransition();
	explicit ReverseTransition(Transition* child);
	ReverseTransition(const ReverseTransition& other);
	~ReverseTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Set(Transition* child);
	// As in the original, these two are swapped.
	void GetStartFrame(Camera& camera) override;
	void GetEndFrame(Camera& camera) override;
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Transition* m_pChild;
	float m_fLength;
};

// Another one, `timeScale` times as long.
class TimeScaleTransition : public Transition
{
public:
	TimeScaleTransition();
	TimeScaleTransition(Transition* child, float timeScale);
	TimeScaleTransition(const TimeScaleTransition& other);
	~TimeScaleTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Set(Transition* child, float timeScale);
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetTimeScale(float timeScale);

	Transition* m_pChild;
	float m_fTimeScale;
	float m_fSpeed; // 1 / time scale
};

// Any number, one after another.
class SequenceTransition : public Transition
{
public:
	SequenceTransition();
	SequenceTransition(const SequenceTransition& other);
	~SequenceTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Add(Transition* transition);
	Transition* operator[](int index);
	int GetNumTransitions() const;
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override; // the last view after the end
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TArray<Transition*> m_oTransitions;
};

// A view that stays.
class StaticCameraTransition : public Transition
{
public:
	StaticCameraTransition();
	StaticCameraTransition(const StaticCameraTransition& other);
	~StaticCameraTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	Camera& GetCamera();
	const Camera& GetCamera() const;
	void GetStartFrame(Camera& camera) override;
	void GetEndFrame(Camera& camera) override;
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Camera m_oCamera;
};

JPOG_ASSERT_SIZE(StaticCameraTransition, 0x28);

struct DynamicCameraUpdateEvent
{
};

// A view that listeners change whenever somebody asks for it.
class DynamicCameraTransition : public Transition
{
public:
	DynamicCameraTransition();
	DynamicCameraTransition(const DynamicCameraTransition& other);
	~DynamicCameraTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	Camera& GetCamera();
	const Camera& GetCamera() const;
	void GetStartFrame(Camera& camera) override;
	void GetEndFrame(Camera& camera) override;
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

	Toshi::TEmitter<DynamicCameraTransition, DynamicCameraUpdateEvent> m_oUpdateEmitter; // our name

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

protected:
	void Update();

private:
	Camera m_oCamera;
};

JPOG_ASSERT_SIZE(DynamicCameraTransition, 0x34);

// A place on the way of a HermiteTransition.
class HermiteKey : public Toshi::TObject, public Toshi::TNodeList<HermiteKey>::TNode
{
public:
	HermiteKey();
	HermiteKey(const HermiteKey& other);
	~HermiteKey() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

public:
	// Our names.
	Toshi::TVector3 m_oPosition;
	Toshi::TVector3 m_oTangent;
	Toshi::TQuaternion m_oOrientation;
	float m_fTime;
	Toshi::TQuaternion m_oInnerQuadPoint; // where the orientation's curve is drawn to
};

JPOG_ASSERT_SIZE(HermiteKey, 0x4C);

// A curve through any number of places. The field of view stays.
class HermiteTransition : public Transition
{
public:
	HermiteTransition();
	HermiteTransition(const HermiteTransition&) = delete;
	~HermiteTransition() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void AddKey(const Camera& camera, float time);        // after all others
	void AddKeyToFront(const Camera& camera, float time); // the others come `time` later
	void ClearKeys();
	HermiteKey* GetFirstKey();
	HermiteKey* GetLastKey();
	float GetLength() override;
	void GetFrameData(float time, Camera& camera) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void RefreshTangents();
	void GetHermite(Toshi::TVector3& position, const Toshi::TVector3& from, const Toshi::TVector3& fromTangent,
	                const Toshi::TVector3& to, const Toshi::TVector3& toTangent, float time) const;
	void CalcCardinalSplineTangent(Toshi::TVector3& tangent, const Toshi::TVector3& previous,
	                               const Toshi::TVector3& next, float tension) const;
	Toshi::TQuaternion QuatLog(const Toshi::TQuaternion& quat);
	Toshi::TQuaternion QuatExp(const Toshi::TQuaternion& quat);
	Toshi::TQuaternion QuatSlerpNoInvert(const Toshi::TQuaternion& from, const Toshi::TQuaternion& to, float time);
	// Along the curve from `from` to `to`; the points between them give its direction there.
	Toshi::TQuaternion QuatSquad(const Toshi::TQuaternion& from, const Toshi::TQuaternion& fromPoint,
	                             const Toshi::TQuaternion& toPoint, const Toshi::TQuaternion& to, float time);
	Toshi::TQuaternion QuatCalcInnerQuadPoint(const Toshi::TQuaternion& previous, const Toshi::TQuaternion& current,
	                                          const Toshi::TQuaternion& next);

	static const Toshi::TMatrix44 m_mHermiteMat;

	bool m_bRefresh; // the tangents are outdated
	Toshi::TNodeList<HermiteKey> m_oKeys;
};

JPOG_ASSERT_SIZE(HermiteTransition, 0x18);

} // namespace ACameraMove

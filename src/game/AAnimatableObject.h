#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AAnimationRef.h"
#include "game/AAnimationStates.h"
#include "game/AFadeDist.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TCString;
class TQuaternion;
class TResource;
class TSkeletonBone;
class TVector3;
} // namespace Toshi

class AAnimatableObject;
class AAnimatableObjectCreateData;
class AAnimatableObjectType;
class AAnimationState;
class AAnimationSystem;
class AAttachedTransform;
class ALocator;
class ALocatorSet;
class AMoveAnimationSet;
class ANamedAnimation;
class ARandomAnimations;
class JPOG_MULTIPLE_INHERITANCE AVisibleUnit;
struct AModelInstanceData;

namespace jpog
{
void PlayMoveAnim(AAnimatableObject& object, OBJECT_ANIM_STATES state, const Toshi::TCString& name, float modelSpeed,
                  float& animationSpeed);
bool IsModelRendered(const AAnimatableObject& object);   // whether the camera sees it
AModelInstanceData* GetModel(AAnimatableObject& object); // or null
} // namespace jpog

// Tells that an animation has ended.
struct AnimNotifyNode : Toshi::TNodeList<AnimNotifyNode>::TNode
{
	AnimNotifyNode();
	AnimNotifyNode(const AnimNotifyNode&) = delete;
	AnimNotifyNode& operator=(const AnimNotifyNode& other); // stays in its list
	~AnimNotifyNode();

	unsigned int m_uiState; // our name; one of OBJECT_ANIM_STATES
};

// A model with its animations (SimJP.exe): those the game asks for, and those that go with its movement, unless it
// attaches the object to another or turns them off. Animations are given by their state and name, such as
// OBJECT_ANIM_WALK and "lp" for "walk_lp", or by their ID (AAnimationState). Functions that return a bool return false
// if there is no such animation, those without an animation always true.
class AAnimatableObject : public Toshi::TObject
{
public:
	AAnimatableObject(); // without a model
	AAnimatableObject(const AAnimatableObject&) = delete;
	AAnimatableObject& operator=(const AAnimatableObject&) = delete;
	~AAnimatableObject() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Without a parent it goes into the park's scene.
	static AAnimatableObject* TSTDCALL LoadAnimatableObject(const Toshi::TCString& modelName, AFadeDist::Type fadeType,
	                                                        bool isCached);
	static AAnimatableObject* TSTDCALL LoadAnimatableObject(const Toshi::TCString& modelName, AFadeDist::Type fadeType,
	                                                        Toshi::TResource* parent, bool isCached);
	bool Create(AAnimatableObjectCreateData& data, Toshi::TResource* parent);

	// An object that turns by more than twice `minTurn` degrees also walks, with `turnSpeed` if it is slower. `turn` is
	// in radians. The unit gets the breakpoints of the animations; without one they aren't called.
	void Update(float deltaTime, AVisibleUnit* unit, const Toshi::TVector3& position, const Toshi::TVector3& direction,
	            float turn, float speed, float turnSpeed, float minTurn);
	void UpdateAnims(float deltaTime, AVisibleUnit* unit);

	// Stops all others and the automatic ones.
	void PlayAnim(OBJECT_ANIM_STATES state, const Toshi::TCString& name, bool isLooped, bool isLastPoseLocked);
	void PlayAnim(const ANamedAnimation& animation, bool isLooped, bool isLastPoseLocked);
	void StopAnim(const ANamedAnimation& animation, const ANamedAnimation& next);
	// Stops the loop that belongs to the start animation.
	void StopAnimUsingStartAnim(const ANamedAnimation& start, const ANamedAnimation& next);
	// See AAnimationRef for the values. Null if there is no such animation. Changes it if it plays already; a start
	// animation continues the loop that plays.
	const AAnimationRef* PlayAnimState(OBJECT_ANIM_STATES state, float weight, float speed, float loop, bool notify,
	                                   float priority, float blendIn, float blendOut, float start, float end);
	const AAnimationRef* PlayAnimExplicit(OBJECT_ANIM_STATES state, const Toshi::TCString& name, float weight,
	                                      float speed, float loop, bool notify, float priority, float blendIn,
	                                      float blendOut, float start, float end);
	const AAnimationRef* PlayAnimExplicit(OBJECT_ANIM_STATES state, unsigned int id, float weight, float speed,
	                                      float loop, bool notify, float priority, float blendIn, float blendOut,
	                                      float start, float end);
	// Now, instead of in the next update.
	const AAnimationRef* PlayAnimExplicitInstant(OBJECT_ANIM_STATES state, unsigned int id, float weight, float speed,
	                                             float loop, bool notify, float priority, float blendIn, float blendOut,
	                                             float start, float end, bool freezesAttached);
	const AAnimationRef* PlayAnimLinked(OBJECT_ANIM_STATES state, const Toshi::TCString& name,
	                                    const Toshi::TCString& nextName, float weight, float speed, float loop,
	                                    bool notify, float priority, float blendIn, float blendOut, float start,
	                                    float end);

	bool FindAnimation(const Toshi::TCString& fullName, OBJECT_ANIM_STATES& state, unsigned int& id);
	bool GetAnimName(OBJECT_ANIM_STATES state, unsigned int id, Toshi::TCString& name);
	bool GetAnimationID(OBJECT_ANIM_STATES state, const Toshi::TCString& name, unsigned int& id);
	bool GetRandomAnimationID(OBJECT_ANIM_STATES state, const Toshi::TCString& nameStart, unsigned int& id);

	bool StopAnimStateLinked(OBJECT_ANIM_STATES state, const Toshi::TCString& nextName, bool freezesAttached);
	bool StopAnimLinked(OBJECT_ANIM_STATES state, const Toshi::TCString& name, const Toshi::TCString& nextName,
	                    bool freezesAttached);
	bool StopAnimExplicit(OBJECT_ANIM_STATES state, const Toshi::TCString& name);
	bool StopAnimExplicit(OBJECT_ANIM_STATES state, unsigned int id);
	bool StopAnimExplicitInstant(OBJECT_ANIM_STATES state, const Toshi::TCString& name);
	bool StopAnimState(OBJECT_ANIM_STATES state);
	bool StopAllUserAnimations(bool withoutBlend);
	bool StopAllUserAnimationsInstant(bool withoutBlend);
	bool SetAutoMovementBlending(bool isOn);
	bool SetAutoLinkOff(OBJECT_ANIM_STATES state, const Toshi::TCString& name, bool isOff);
	bool SetLockLastPose(OBJECT_ANIM_STATES state, const Toshi::TCString& name, bool isLocked);
	bool SetAnimParamsDirect(AAnimationRef* animation, float weight, float speed, float time);
	float GetAnimTime(OBJECT_ANIM_STATES state, const Toshi::TCString& name);   // 0 if it doesn't play
	float GetAnimWeight(OBJECT_ANIM_STATES state, const Toshi::TCString& name); // 0 if it doesn't play

	// Of the end of an animation of this state; null if there is none.
	AnimNotifyNode* GetNotification(unsigned int state);
	bool RemoveNotification(unsigned int state);

	bool SetMoveWalkBack(bool isBack);
	bool IsAnimStatePlaying(OBJECT_ANIM_STATES state, bool onlyWithNotification);
	bool IsAnimExplicitPlaying(OBJECT_ANIM_STATES state, const Toshi::TCString& name, bool onlyWithNotification);
	bool IsAnimLoaded(OBJECT_ANIM_STATES state, const Toshi::TCString& name);

	// Seeking turns the head: from -1 (left, down) to 1.
	bool SeekStartHorzDirectDelta(float delta);
	bool SeekStartVertDirectDelta(float delta);
	bool SeekStartHorzDirectTarget(float target, float speed);
	bool SeekStartVertDirectTarget(float target, float speed);
	// The angles are the largest, in radians.
	bool SeekStart(const Toshi::TVector3& target, const Toshi::TVector3& position, const Toshi::TVector3& direction,
	               bool, float speed, float maxHorizontal, float maxVertical);

	Toshi::TSkeletonBone* GetBoneByName(const Toshi::TCString& name);
	void SetModelSizeDeltaIncr(float delta, float max);
	void SetModelSizeDeltaDecr(float delta, float min);
	void SetTranslateDirect(const Toshi::TVector3& position);
	void SetQuatDirect(const Toshi::TQuaternion& rotation);
	void SetEulerDirect(const Toshi::TVector3& angles);
	void SetScaleDirect(const Toshi::TVector3& scale);
	void SetFacingDirect(const Toshi::TVector3& direction);
	void GetTranslateDirect(Toshi::TVector3& position);
	void GetFacingDirect(Toshi::TVector3& direction);
	void SetVisible(bool isVisible);
	void SetRender(bool isRendered, bool isUpdated);
	// Puts this object onto a locator of the other one.
	void AttachToUnit(AAnimatableObject* parent, ALocator* parentLocator, ALocator* locator);
	void SetNoTransformAttachedUnit();
	void SetUpdateModel(bool isUpdated);
	bool DetachFromUnit(AAnimatableObject* parent); // any if it is null
	void RemoveAllAnimBreakpoints();
	void ClearAll();
	bool SetMaterialBlend(signed char stage0, signed char stage1, signed char stage2, signed char stage3);
	bool SetMaterialBlendAlpha(unsigned char alpha0, unsigned char alpha1, unsigned char alpha2, unsigned char alpha3);
	bool SetSingleMaterial(int material);

	void SetMovementAnim(float deltaTime, float speed, float& animationSpeed, bool isTurning, float turnSpeed);
	void PrintDebugAnimationData();                                                                    // does nothing
	void PrintAnimationsList(Toshi::TNodeList<AAnimationRef>& list, int& y, int x, const char* title); // does nothing
	void ChangeMoveAnimationSet(const AMoveAnimationSet* set); // null for the default one
	bool AddAnimBreakpoint(OBJECT_ANIM_STATES state, const Toshi::TCString& name, AAnimBreakpoint* breakpoint);

	bool IsAttached() const;
	const Toshi::TVector3& GetRootNodeRotOffset();
	const Toshi::TVector3& GetRootNodeOffset();
	const Toshi::TVector3& GetFacing();
	void SetScaleDirect(float scale);
	float GetModelSize();
	void SetModelSize(float size);
	void UpdateAllBones();
	ALocatorSet* GetLocatorSet();
	float GetSeekSpeed();
	bool SetSeekSpeed(float speed);
	bool SeekEnd();
	bool SeekSetAnim(OBJECT_ANIM_STATES state);
	bool IsMoveModeRun();
	bool IsMoveInjured();
	bool IsStationaryLockActive();
	bool IsFacingLocked();
	bool SetTranslateLock(bool isLocked);
	bool SetFacingLock(bool isLocked);
	bool SetMoveInjured(bool isInjured);
	bool SetMoveMode(bool isRunning);
	void SetRunAnimSpeed(float speed);
	void SetWalkAnimSpeed(float speed);
	bool RemoveAllNotifications();
	bool GetNotificationAuto(unsigned int state); // and removes it
	AnimNotifyNode* GetFirstNotification();
	float GetAnimLength(AAnimationRef* animation);
	bool GetLastLockedPose(Toshi::TCString& name);
	bool IsAutoMovementBlendOn();
	bool StopAnimExplicit(AAnimationRef* animation);
	void StopAnimState(const ANamedAnimation& animation);
	void StopAnim(const ANamedAnimation& animation);
	bool IsAnimStatePlaying(const ANamedAnimation& animation);
	bool IsAnimPlaying(const ANamedAnimation& animation);
	void SetAutoBlend(bool isOn); // turning it off stops all animations

	AAttachedTransform& AttachedTransform();
	bool IsRender();
	bool IsVisible();
	void SetModelInstancePos(const Toshi::TVector3& position);
	const Toshi::TVector3& GetModelInstancePos();
	const Toshi::TVector3& GetModelInstanceDir();
	AModelInstanceData* GetModelInstance();
	AAnimatableObjectType* GetObjectType() const; // null if the model has no animations
	ARandomAnimations& GetRandAnimController();
	float GetRunAnimSpeed();
	float GetWalkAnimSpeed();

private:
	friend void jpog::PlayMoveAnim(AAnimatableObject& object, OBJECT_ANIM_STATES state, const Toshi::TCString& name,
	                               float modelSpeed, float& animationSpeed);
	friend bool jpog::IsModelRendered(const AAnimatableObject& object);
	friend AModelInstanceData* jpog::GetModel(AAnimatableObject& object);

	AAnimationSystem* GetAnimationSystem();

	// False if it changed an animation of the list instead of adding one.
	bool PushAnim(Toshi::TNodeList<AAnimationRef>& list, AAnimationRef** animation, AAnimationState* state,
	              unsigned int id, float weight, float speed, float loop, bool notify, float blendIn, float blendOut,
	              unsigned int linkedAnimation);
	// Updates at most `maxCount` animations, and what follows those that ended.
	int PlayAnims(AVisibleUnit* unit, Toshi::TNodeList<AAnimationRef>& list, int maxCount);
	AAnimationRef* GetAnimFromList(Toshi::TNodeList<AAnimationRef>& list, unsigned int id);
	AAnimationRef* GetAnimFromList(Toshi::TNodeList<AAnimationRef>& list, OBJECT_ANIM_STATES state);
	AAnimationRef* GetNextAnimFromList(Toshi::TNodeList<AAnimationRef>& list, OBJECT_ANIM_STATES state,
	                                   AAnimationRef* animation);
	bool UpdateBreakpoints(AVisibleUnit& unit, AAnimationRef& animation); // always false

	void SetTurnAnim(float deltaTime, float turn, float animationSpeed);
	void SetStationaryAnim(float deltaTime, float& animationSpeed);
	void SetRunAnim(float deltaTime, float& animationSpeed);
	void SetWalkAnim(float deltaTime, float& animationSpeed);
	void SetWalkInjuredAnim(float deltaTime, float& animationSpeed);
	void RemoveMoveAnims();
	void SetMoveAnimPtr(AAnimationRef* animation);
	bool AddNotification(unsigned int state);
	void SeekUpdate(float deltaTime);
	// 0 if it is there, otherwise 1 for a negative value and 2 for others.
	unsigned int InterpolateTowards(float& value, float target, float step);
	void SetAdjustedMoveSpeed(float, float, float, bool, float); // does nothing

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static AMoveAnimationSet sm_oDefaultMoveSet;

	// The free ones are used again.
	Toshi::TNodeList<AAnimationRef> m_oAnimations;
	Toshi::TNodeList<AAnimationRef> m_oFreeAnimations;
	AAnimationRef* m_pSpeedAnimation = nullptr; // the one that walks or runs; turning keeps in step with it
	Toshi::TNodeList<AAnimRefPtr> m_oMoveAnimations;
	Toshi::TNodeList<AAnimRefPtr> m_oFreeMoveAnimations;
	AAnimRefPtr* m_pMoveAnimation = nullptr;
	AAnimatableObjectType* m_pObjectType = nullptr;
	OBJECT_MOVEMENT_STATES m_eMovement = static_cast<OBJECT_MOVEMENT_STATES>(0);
	OBJECT_POSTURE_STATES m_ePosture = static_cast<OBJECT_POSTURE_STATES>(0); // nothing sets these two
	OBJECT_DAMAGE_STATES m_eDamage = static_cast<OBJECT_DAMAGE_STATES>(0);
	Toshi::TNodeList<AnimNotifyNode> m_oNotifications;
	Toshi::TNodeList<AnimNotifyNode> m_oFreeNotifications;
	ARandomAnimations* m_pRandomAnimations;
	AModelInstanceData* m_pModel = nullptr;
	const AMoveAnimationSet* m_pMoveSet = &sm_oDefaultMoveSet;
};

JPOG_ASSERT_SIZE(AnimNotifyNode, 0x10);
JPOG_ASSERT_SIZE(AAnimatableObject, 0x88);

#pragma once

#include "common/abi.h"
#include "game/ASteerInteraction.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AAnimatableObject;
class AAttachmentObjectTypeData;
class AUnit;
class JPOG_MULTIPLE_INHERITANCE AVisibleUnit;

// What a visitor holds in the hand, such as an umbrella (SimJP.exe). The visitor stops to take it out and to put it
// away.
class AAttachmentObject : public Toshi::TObject
{
public:
	enum State : int // our names
	{
		STATE_HIDDEN,
		STATE_WAITING_TO_SHOW, // until the unit can stop
		STATE_STOPPING_TO_SHOW,
		STATE_SHOWING,
		STATE_SHOWN,
		STATE_WAITING_TO_HIDE,
		STATE_STOPPING_TO_HIDE,
		STATE_HIDING
	};

	AAttachmentObject();
	AAttachmentObject(const AAttachmentObject&) = delete;
	AAttachmentObject& operator=(const AAttachmentObject&) = delete;
	~AAttachmentObject() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void SetOwner(AUnit& owner, Toshi::TPCString locator); // where it is attached; also forgets the type
	void SetType(const AAttachmentObjectTypeData* type);
	const AAttachmentObjectTypeData* GetType() const;
	void ClearType();

	void Update(float time);
	// With one of the type's animations. `isInstant` is without the animation.
	void Show(int animation, bool isInstant);
	void Hide(int animation, bool isInstant);
	void OnRenderChange(bool isRendered);

	State GetState() const;
	bool IsTransitionHiding() const;
	bool IsTransitionShowing() const;
	bool IsHidden() const;
	bool IsShown() const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool TryToAssignInteraction(); // false if the unit does something else
	void AttachObject(bool isInstant);
	AManualInteraction* GetManualInteraction();
	AAnimatableObject* GetOwnerAnimObject() const;
	AVisibleUnit* GetOwnerUnit() const;
	void SetState(State state);

	Toshi::TManagedPtr<AUnitProxy> m_pOwner;
	Toshi::TPCString m_sLocator;
	AAnimatableObject* m_pObject;
	const AAttachmentObjectTypeData* m_pType;
	State m_eState;
	float m_fTime; // in this state
	Toshi::TManagedPtr<AManualInteraction> m_pInteraction;
	int m_iStartAnimation;
	int m_iEndAnimation;
};

JPOG_ASSERT_SIZE(AAttachmentObject, 0x28);

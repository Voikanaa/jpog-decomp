#pragma once

#include "common/abi.h"
#include "game/AGUIGameHUD.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TObject.h"

// A state of the game, such as the main menu (SimJP.exe). The states form a stack: each has at
// most one child, and the last one is the current state. Not yet: the commands of the keys (#82).
class ARootState : public Toshi::TObject
{
public:
	Toshi::TClass& GetClass() const override;

	// Whether the state used the event; if not, the GUI gets it.
	virtual bool ProcessInput(const Toshi::TInputInterface::InputEvent* event);
	virtual bool OnUpdate(float deltaTime);
	// When the state joins and leaves the stack.
	virtual void OnInsertion();
	virtual void OnRemoval();
	// When it becomes the current state and when it stops being that.
	virtual void OnActivate();
	virtual void OnDeactivate();
	// Puts `state` on top of this one, instead of the states that were there.
	virtual void TransferControl(ARootState* state);
	// Deletes this state and those on top of it; its parent becomes the current state.
	virtual void RemoveSelf();
	// Deletes the states on top of the last one of a class, which there must be, and returns that one.
	virtual ARootState* ReturnToState(const Toshi::TClass& stateClass);
	// Whether this state may be on top of `parent`; if not, it goes further down the stack.
	virtual bool ParentAllowed(ARootState& parent);

	bool RemoveChild(); // with those on top of it; false if there is none
	// The last state of the stack.
	ARootState* GetCurrent();
	ARootState* GetParent() const { return m_pParent; }
	AGUIGameHUD& GetHUDState() { return m_oHUD; }
	const AGUIGameHUD& GetHUDState() const { return m_oHUD; }

	static Toshi::TClass m_sClass;

private:
	// Deletes this state and those on top of it, last one first.
	void ExplicitDelete();

	ARootState* m_pParent = nullptr; // original +0x04
	ARootState* m_pChild = nullptr;  // original +0x08
	AGUIGameHUD m_oHUD;              // original +0x10
};

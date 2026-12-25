#pragma once

#include "common/abi.h"
#include "game/AGUICommands.h"
#include "game/AGUIGameHUD.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TObject.h"

class AInputMap;

namespace Toshi
{
class TGUIWidget;
class TInputDevice;
} // namespace Toshi

// A state of the game, such as the main menu (SimJP.exe). The states form a stack: each has at
// most one child, and the last one is the current state.
class ARootState : public Toshi::TObject
{
	friend class ARootStateController;

public:
	ARootState();
	ARootState(const ARootState&) = delete;
	ARootState& operator=(const ARootState&) = delete;
	~ARootState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void ProcessControllerLoss(Toshi::TInputDevice* controller);
	// While the controller is lost.
	virtual bool ProcessLostInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
	// Whether the state used the event; if not, its commands follow, and then the GUI gets it.
	virtual bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
	// Of a key, a button of the HUD or a menu.
	virtual bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget);
	virtual bool OnUpdate(float deltaTime);
	// When the state joins and leaves the stack.
	virtual void OnInsertion();
	virtual void OnRemoval();
	// When it becomes the current state and when it stops being that.
	virtual void OnActivate();
	virtual void OnDeactivate();
	virtual void Render();
	// Puts `state` on top of this one for a while; this one isn't told.
	virtual void TransferControlTemporary(ARootState* state);
	// Puts `state` on top of this one, instead of the states that were there.
	virtual void TransferControl(ARootState* state);
	// Deletes this state and those on top of it; its parent becomes the current state.
	virtual void RemoveSelf();
	// Deletes the states on top of the last one of a class, which there must be, and returns that one. The exact one
	// isn't this state, but a parent, and not of a subclass.
	virtual ARootState* ReturnToState(const Toshi::TClass& stateClass);
	virtual ARootState* ReturnToExactState(const Toshi::TClass& stateClass);
	// Whether this state may be on top of `parent`; if not, it goes further down the stack.
	virtual bool ParentAllowed(ARootState& parent);
	// Drops the units the state knows.
	virtual void FlushUnitProxy();

	bool AddChild(ARootState& state); // false if there is one already
	bool RemoveChild();               // with those on top of it; false if there is none
	// The last state of the stack.
	ARootState& GetCurrent();
	ARootState* GetParent() const;
	bool ReturnToFrontEnd();
	AGUIGameHUD& GetHUDState();
	const AGUIGameHUD& GetHUDState() const { return m_oHUD; }

	// Whether the player can close the state; there is a button for that then.
	void SetAllowExit(bool isAllowed);
	// Whether a key gives a command, also by one of the HUD's buttons.
	bool IsInput(int doodad, AGUICommands::eSimJPCommandEnum command);
	// The command of the HUD's button that a key presses; COMMAND_NOT_FOUND if it presses none.
	AGUICommands::eSimJPCommandEnum InputToCommand(int doodad);

protected:
	void PlayTransitionSound(int sound);

private:
	void SetParent(ARootState& parent);
	// Deletes this state and those on top of it, last one first.
	void ExplicitDelete();

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ARootState* m_pParent = nullptr;
	ARootState* m_pChild = nullptr;
	bool m_bAllowExit = true;
	bool m_bTemporary = false; // see TransferControlTemporary
	AGUIGameHUD m_oHUD;
};

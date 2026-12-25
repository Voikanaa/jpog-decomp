#pragma once

#include "game/ADialogField.h"
#include "game/AGUICommands.h"
#include "game/AGUIGameHUD.h"
#include "game/AGUISystem.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TNodeList.h"

class AAccessorCollection;
class AInputMap;
class PGUIButton;
class PGUIDialog;
class PProperties;

namespace Toshi
{
class TGUIActionEvent;
class TGUIWidget;
} // namespace Toshi

namespace jpog
{
// The parts of the HUD that are visible with most dialogs.
inline constexpr auto DEFAULT_DIALOG_HUD = static_cast<AGUIGameHUD::HUDComponents>(0x4604B);
} // namespace jpog

// The base of the dialogs in the game (SimJP.exe): a dialog of the `.gui` files, the fields that show values of the
// game in it, and the advisor who says something when it opens.
class AGameDialog : public Toshi::TObject, public Toshi::TNodeList<AGameDialog>::TNode
{
public:
	// Thrown when the dialog appears and when it goes. Our name.
	struct ActivationEvent
	{
		enum Type : int
		{
			ACTIVATED,
			DEACTIVATED
		};
		Type m_eType;
	};

	AGameDialog();
	AGameDialog(const char* name, AGUISystem::DialogLocation location, AGUIGameHUD::HUDComponents components);
	~AGameDialog() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual bool Create(); // after the fields are there
	virtual bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
	virtual bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget);
	virtual bool OnActivate();
	virtual bool OnDeactivate();
	virtual bool OnUpdate(float deltaTime);

	// The player uses a field.
	virtual void OnChangeField(ADialogField& field, const PPropertyValue& value);
	virtual void OnDecrementField(ADialogField& field);
	virtual void OnIncrementField(ADialogField& field);
	virtual void OnCommandField(ADialogField& field);
	virtual void OnToggleField(ADialogField& field);
	virtual void CanModifyField(ADialogField& field, bool& canDecrease, bool& canIncrease);

	void ForceUpdateFields();
	int GetVoice(); // the advisor's; -1 if there is none
	Toshi::TPCString GetBackgroundPicture() const;
	AGUIGameHUD::HUDComponents GetHUDComponents() const;
	AGUISystem::DialogLocation GetLocation() const;
	PGUIDialog* GetGUIDialog() const;

	Toshi::TEmitter<AGameDialog, ActivationEvent>& GetActivationEmitter() { return m_oActivationEmitter; }

protected:
	// The objects whose values the fields show: the park's managers.
	virtual void GenerateAccessorCollection(AAccessorCollection& collection);
	virtual void UpdateFields();

	bool DeserialiseFields(const PProperties* properties); // the blocks "Field"

	void SetBackgroundPicture(const char* file);
	void SetHUDComponents(AGUIGameHUD::HUDComponents components);
	void SetLocation(AGUISystem::DialogLocation location);

	// Show a value in a widget, as one of the parameters of its style.
	void SetIntField(Toshi::TGUIWidget* widget, int value, int parameter);
	void SetMoneyField(Toshi::TGUIWidget* widget, int value, int parameter);
	void SetFloatField(Toshi::TGUIWidget* widget, float value, int parameter); // "1.2"
	void SetStringField(Toshi::TGUIWidget* widget, const Toshi::TWString& value, int parameter);
	void SetToggleField(Toshi::TGUIWidget* widget, bool value);
	void SetSliderField(Toshi::TGUIWidget* widget, float value);

	void UpdateVoiceChoice();

	static bool TSTDCALL OnFlipAction(AGameDialog* dialog, PGUIButton* button, Toshi::TGUIActionEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int ChooseVoice(); // by the picture of the advisor
	void SwitchSide();

	// What the advisor says to a player who comes back, in percent, soon and after a long time (in seconds).
	static const int s_ciReturnVOFreq;
	static const int s_ciAwayVOFreq;
	static const float s_cfAwayTime;

	static constexpr int MAX_SIDES = 2;

	Toshi::TEmitter<AGameDialog, ActivationEvent> m_oActivationEmitter;

protected:
	Toshi::TNodeList<ADialogField> m_oFields; // the dialog owns them
	PGUIDialog* m_pGUIDialog;                 // the GUI interface owns it

private:
	int m_iVoice;
	Toshi::TGUIWidget* m_apSides[MAX_SIDES]; // that the button "FlipButton" switches between
	int m_iSideCount = 0;                    // the original leaves it undefined until Create
	Toshi::TListener<AGameDialog, PGUIButton, Toshi::TGUIActionEvent> m_oFlipListener;
	AGUISystem::DialogLocation m_eLocation;
	AGUIGameHUD::HUDComponents m_eHUDComponents;
	Toshi::TPCString m_sBackground;
	float m_fLastVoiceTime; // when the advisor spoke; 0 before
};

#include "game/AWindowsVideoOptionsDialog.h"

#include "game/AFrontEndOptionsState.h"
#include "game/ALocale.h"
#include "game/ARootStateController.h"
#include "game/AWindowsScreenResDialog.h"
#include "game/StateLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using jpog::OptionList;
using jpog::OptionSlider;
using Toshi::PGUIItemChangeEvent;
using Toshi::TClass;
using Toshi::TGUIActionEvent;
using Toshi::TGUIValueChangeEvent;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AWindowsVideoOptionsDialog, AGameDialog)

namespace
{

constexpr auto HUD_OPTIONS = static_cast<AGUIGameHUD::HUDComponents>(0x4008);
constexpr float SLIDER_STEP = 0.1f;

constexpr int TEXT_LOW = 0x4C88;
constexpr int TEXT_MEDIUM = 0x4C89;
constexpr int TEXT_HIGH = 0x4C8A;
constexpr int TEXT_ON = 0x4C8B;
constexpr int TEXT_OFF = 0x4C8C;
constexpr int TEXT_MODE = 0x4C8F; // "%1 x %2 x %3"

bool s_bUpdating = false; // the lists throw events then

void ApplyOptions()
{
	jpog::SerialiseGraphicsOptions();
	jpog::ResetGraphicsOptions();
}

} // namespace

class AWindowsVideoOptionsDialog::ParamData : public PGUIItemData
{
public:
	ParamData(int text, int value)
	    : PGUIItemData(PPropertyValue(Toshi::TSystem::GetLocale()->Get(text)),
	                   TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE),
	      m_iValue(value)
	{
	}
	PGUIItemData* Clone() const override { return new ParamData(*this); }

	int m_iValue;
};

AWindowsVideoOptionsDialog::AWindowsVideoOptionsDialog()
    : AGameDialog("AWindowsVideoOptionsDialog", AGUISystem::DIALOG_POPUP, HUD_OPTIONS),
      m_aLists{
          {nullptr, AOptionLogic::OPTION_TEXTUREQUALITY, false, {}},
          {nullptr, AOptionLogic::OPTION_TERRAINDETAIL, false, {}},
          {nullptr, AOptionLogic::OPTION_TERRAINQUALITY, false, {}},
          {nullptr, AOptionLogic::OPTION_MODELQUALITY, false, {}},
          {nullptr, AOptionLogic::OPTION_EFFECTS, false, {}},
          {nullptr, AOptionLogic::OPTION_DRAWDISTANCE, false, {}},
          {nullptr, AOptionLogic::OPTION_GRASS, true, {}},
          {nullptr, AOptionLogic::OPTION_WATERREFLECTION, true, {}},
      },
      m_aSliders{
          {nullptr, AOptionLogic::OPTION_BRIGHTNESS, {}},
          {nullptr, AOptionLogic::OPTION_CONTRAST, {}},
          {nullptr, AOptionLogic::OPTION_GAMMA, {}},
      }
{
	static constexpr const char* LIST_NAMES[LISTS] = {"TextureQuality", "TerrainDetail",  "TerrainQuality",
	                                                  "ModelQuality",   "Effects",        "DrawDistance",
	                                                  "Grass",          "ReflectiveWater"};
	static constexpr const char* SLIDER_NAMES[SLIDERS] = {"Brightness", "Contrast", "Gamma"};

	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	for (int i = 0; i < LISTS; ++i)
		m_aLists[i].pList = static_cast<PGUIListBox*>(m_pGUIDialog->FindNamedChild(LIST_NAMES[i]));
	const auto findButton = [this](const char* name)
	{ return static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild(name)); };
	m_pScreenResolution = findButton("ScreenResolution");
	m_pAcceptChanges = findButton("AcceptChanges");
	m_pCancel = findButton("Cancel");
	for (int i = 0; i < SLIDERS; ++i)
	{
		PGUISliderBar* slider = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild(SLIDER_NAMES[i]));
		m_aSliders[i].pSlider = slider;
		slider->SetRange(0.0f, 1.0f);
		slider->SetStepValue(SLIDER_STEP);
		m_aSliders[i].oListener.Connect(slider->GetValueEmitter(), this, OnSlider, 0);
	}
	for (OptionList& list : m_aLists)
	{
		if (list.bOnOff)
			FillListBoxOnOff(list.pList);
		else
			FillListBoxLowMedHi(list.pList);
		list.oListener.Connect(list.pList->GetItemChangeEmitter(), this, OnSelection, 0);
	}
	PGUIButton* const buttons[BUTTONS] = {m_pScreenResolution, m_pAcceptChanges, m_pCancel};
	for (int i = 0; i < BUTTONS; ++i)
		m_aButtonListeners[i].Connect(buttons[i]->GetActionEmitter(), this, OnAction, 0);
}

// The lists don't delete their items when they go; the original leaves them.
AWindowsVideoOptionsDialog::~AWindowsVideoOptionsDialog()
{
	for (OptionList& list : m_aLists)
	{
		list.oListener.Disconnect();
		list.pList->RemoveAllItems();
	}
}

bool AWindowsVideoOptionsDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command != AGUICommands::COMMAND_CANCEL && command != AGUICommands::COMMAND_BACK &&
	    command != AGUICommands::COMMAND_CLOSE)
		return AGameDialog::ProcessCommand(command, widget);
	AOptionLogic options;
	options.LoadOptions(m_oOldOptions);
	ApplyOptions();
	ARootStateController::GetRootStateController()->GetCurrentGameState().RemoveSelf();
	return true;
}

bool AWindowsVideoOptionsDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	jpog::DeserialiseGraphicsOptions();
	Update();
	m_bMessageShown = false;
	AOptionLogic options;
	options.SaveOptions(m_oOldOptions);
	return result;
}

bool AWindowsVideoOptionsDialog::OnDeactivate()
{
	return AGameDialog::OnDeactivate();
}

bool AWindowsVideoOptionsDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AWindowsVideoOptionsDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

void AWindowsVideoOptionsDialog::Update()
{
	AOptionLogic options;
	AOptionLogic::AScreenRes screenRes = {};
	const bool canChangeSize = options.GetOption(AOptionLogic::OPTION_SCREENRES, screenRes);
	if (canChangeSize)
	{
		const Toshi::TLString text =
		    ALocale::FormatTags(TEXT_MODE, PPropertyValue(screenRes.uiWidth), PPropertyValue(screenRes.uiHeight),
		                        PPropertyValue(screenRes.uiColourDepth));
		m_pScreenResolution->SetParameter(0, PPropertyValue(text));
	}
	m_pScreenResolution->SetState(TGUIWidget::STATE_ENABLED, canChangeSize);

	for (OptionList& list : m_aLists)
	{
		int value = 0;
		bool isValid;
		if (list.bOnOff)
		{
			bool isOn = false;
			isValid = options.GetOption(list.eOption, isOn);
			value = isOn ? 1 : 0;
		}
		else
		{
			AOptionLogic::LMH quality = AOptionLogic::LMH_LOW;
			isValid = options.GetOption(list.eOption, quality);
			value = quality;
		}
		list.pList->SetState(TGUIWidget::STATE_ENABLED, isValid);
		if (isValid)
			list.pList->SelectItem(FindIndex(list.pList, value));
	}
	for (OptionSlider& slider : m_aSliders)
	{
		float value = 0.0f;
		const bool isValid = options.GetOption(slider.eOption, value);
		slider.pSlider->SetState(TGUIWidget::STATE_ENABLED, isValid);
		if (isValid)
			slider.pSlider->SetCurrentValue(value);
	}
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
}

void AWindowsVideoOptionsDialog::FillListBoxLowMedHi(PGUIListBox* list)
{
	list->RemoveAllItems();
	auto* low = new ParamData(TEXT_LOW, AOptionLogic::LMH_LOW);
	list->AddItem(low);
	list->AddItem(new ParamData(TEXT_MEDIUM, AOptionLogic::LMH_MEDIUM));
	list->AddItem(new ParamData(TEXT_HIGH, AOptionLogic::LMH_HIGH));
	list->SelectItem(low);
	list->SizeToFit(3);
}

void AWindowsVideoOptionsDialog::FillListBoxOnOff(PGUIListBox* list)
{
	list->RemoveAllItems();
	auto* off = new ParamData(TEXT_OFF, 0);
	list->AddItem(off);
	list->AddItem(new ParamData(TEXT_ON, 1));
	list->SelectItem(off);
	list->SizeToFit(2);
}

AWindowsVideoOptionsDialog::ParamData* AWindowsVideoOptionsDialog::FindIndex(PGUIListBox* list, int value)
{
	Toshi::TNodeList<PGUIItemData>& items = *list->GetItemData();
	for (PGUIItemData* node = items.Begin(); node != items.End(); node = node->Next())
	{
		auto* item = static_cast<ParamData*>(node);
		if (item->m_iValue == value)
			return item;
	}
	return nullptr;
}

bool AWindowsVideoOptionsDialog::OnSelection(PGUIListBox* box, PGUIItemChangeEvent* event)
{
	if (s_bUpdating)
		return true;
	AOptionLogic options;
	const auto* item = static_cast<const ParamData*>(event->m_pItem);
	for (const OptionList& list : m_aLists)
	{
		if (list.pList != box || item == nullptr) // the original doesn't ask for the item
			continue;
		if (list.bOnOff)
			options.SetOption(list.eOption, item->m_iValue != 0);
		else
			options.SetOption(list.eOption, static_cast<AOptionLogic::LMH>(item->m_iValue));
		if (list.eOption == AOptionLogic::OPTION_TERRAINDETAIL || list.eOption == AOptionLogic::OPTION_DRAWDISTANCE)
			ApplyOptions();
		break;
	}
	s_bUpdating = true;
	Update(); // one option can change others
	s_bUpdating = false;
	return true;
}

bool AWindowsVideoOptionsDialog::OnAction(PGUIButton* button, TGUIActionEvent*)
{
	if (button == m_pCancel)
	{
		ProcessCommand(AGUICommands::COMMAND_CANCEL, m_pGUIDialog);
	}
	else if (button == m_pAcceptChanges)
	{
		jpog::SerialiseGraphicsOptions();
		ARootStateController::GetRootStateController()->GetCurrentGameState().RemoveSelf();
	}
	else if (button == m_pScreenResolution)
	{
		jpog::OpenOptionsDialog(AWindowsScreenResDialog::m_sClass);
		if (!m_bMessageShown)
		{
			m_bMessageShown = true;
			jpog::ShowRestartMessage(); // in front of the other dialog
		}
	}
	return true;
}

bool AWindowsVideoOptionsDialog::OnSlider(PGUISliderBar* bar, TGUIValueChangeEvent* event)
{
	AOptionLogic options;
	for (const OptionSlider& slider : m_aSliders)
	{
		if (slider.pSlider == bar)
			options.SetOption(slider.eOption, event->GetFloat());
	}
	return true;
}

bool TSTDCALL AWindowsVideoOptionsDialog::OnSlider(AWindowsVideoOptionsDialog* dialog, PGUISliderBar* slider,
                                                   TGUIValueChangeEvent* event)
{
	return dialog->OnSlider(slider, event);
}

bool TSTDCALL AWindowsVideoOptionsDialog::OnAction(AWindowsVideoOptionsDialog* dialog, PGUIButton* button,
                                                   TGUIActionEvent* event)
{
	return dialog->OnAction(button, event);
}

bool TSTDCALL AWindowsVideoOptionsDialog::OnSelection(AWindowsVideoOptionsDialog* dialog, PGUIListBox* list,
                                                      PGUIItemChangeEvent* event)
{
	return dialog->OnSelection(list, event);
}

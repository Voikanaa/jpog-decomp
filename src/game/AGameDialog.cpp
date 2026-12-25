#include "game/AGameDialog.h"

#include "game/AAccessor.h"
#include "game/AFossilHuntDialog.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AHeadOfficeObjectivesDialog.h"
#include "game/AHeadOfficePerformanceDialog.h"
#include "game/ALocale.h"
#include "game/AMessagePopup.h"
#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUIToggleButton.h"
#include "ppropertyparser/PProperties.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <iterator>

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TWString;

JPOG_DEFINE_NO_STATICS(AGameDialog)
JPOG_DEFINE_CLASS_COMMON(AGameDialog, TObject)

// Only its subclasses can be created by name.
TObject* TSTDCALL AGameDialog::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AGameDialog::CreateObjectInPlace(void*)
{
	return nullptr;
}

const int AGameDialog::s_ciReturnVOFreq = 50;
const int AGameDialog::s_ciAwayVOFreq = 30;
const float AGameDialog::s_cfAwayTime = 900.0f;

namespace
{

constexpr auto DEFAULT_HUD = static_cast<AGUIGameHUD::HUDComponents>(0x4604B);

// What an advisor says. Our names.
enum Voice : int
{
	VOICE_GREETING = 3,
	VOICE_RETURN = 4,
	VOICE_LONG_AWAY = 5
};

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

void UpdateField(AAccessorCollection& collection, ADialogField& field)
{
	bool canDecrease;
	bool canIncrease;
	collection.AccessCanModify(field.GetVarName(), canDecrease, canIncrease);
	PPropertyValue value;
	collection.AccessGet(field.GetVarName(), value);
	field.Update(value, canDecrease, canIncrease);
}

} // namespace

AGameDialog::AGameDialog()
    : m_oActivationEmitter(this), m_pGUIDialog(nullptr), m_iVoice(-1), m_apSides(),
      m_eLocation(AGUISystem::DIALOG_CENTER), m_eHUDComponents(DEFAULT_HUD), m_fLastVoiceTime(0.0f)
{
}

AGameDialog::AGameDialog(const char* name, AGUISystem::DialogLocation location, AGUIGameHUD::HUDComponents components)
    : m_oActivationEmitter(this), m_pGUIDialog(jpog::GetSkuDialog(name)), m_iVoice(-1), m_apSides(),
      m_eLocation(location), m_eHUDComponents(components), m_fLastVoiceTime(0.0f)
{
	m_pGUIDialog->SetState(TGUIWidget::STATE_ENABLED, true);
}

AGameDialog::~AGameDialog()
{
	if (m_pGUIDialog) // the original crashes without one
		m_pGUIDialog->InvalidateComponentCache(true);
	while (!m_oFields.IsEmpty())
	{
		ADialogField* field = m_oFields.Begin();
		m_oFields.Remove(field);
		delete field;
	}
}

bool AGameDialog::Create()
{
	for (ADialogField* field = m_oFields.Begin(); field != m_oFields.End(); field = field->Next())
		field->Connect(this);
	UpdateVoiceChoice();

	m_iSideCount = 0;
	for (int i = 1; i <= MAX_SIDES; ++i)
	{
		Toshi::TCString name;
		name.Format("FlipPanel_%i", i);
		m_apSides[m_iSideCount] = m_pGUIDialog->FindNamedChild(name.GetString(0));
		if (m_apSides[m_iSideCount])
			++m_iSideCount;
	}
	if (auto* button = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild("FlipButton")))
	{
		button->SetParameter(0, TLString());
		button->SetParameter(1, static_cast<Toshi::TGUITextureSection*>(nullptr));
		m_oFlipListener.Connect(button->GetActionEmitter(), this, OnFlipAction, 0);
	}
	for (int i = 0; i < m_iSideCount; ++i)
		m_apSides[i]->SetState(TGUIWidget::STATE_VISIBLE, i == 0);
	return true;
}

bool AGameDialog::ProcessInput(const Toshi::TInputInterface::InputEvent*, AInputMap*)
{
	return false;
}

bool AGameDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget*)
{
	if (command != AGUICommands::COMMAND_NEXT_PAGE)
		return false;
	SwitchSide();
	return true;
}

bool AGameDialog::OnActivate()
{
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	ActivationEvent event{ActivationEvent::ACTIVATED};
	m_oActivationEmitter.Throw(&event);
	UpdateFields();

	// These say something else, or nothing.
	const bool isSilent = IsA(AFossilHuntDialog::m_sClass) || IsA(AMessagePopup::m_sClass) ||
	                      IsA(AHeadOfficeGameEventDialog::m_sClass) || IsA(AHeadOfficePerformanceDialog::m_sClass) ||
	                      IsA(AHeadOfficeObjectivesDialog::m_sClass);
	if (m_iVoice < 0 || isSilent)
		return true;
	const float time = jpog::GetGameKernel()->GetSystemTimer()->GetCurrent();
	Toshi::TRandom random;
	random = jpog::GetGameRandom(); // a copy, as in the original
	Voice voice = VOICE_GREETING;
	if (m_fLastVoiceTime > 0.0f)
	{
		const int number = random.GetInt(100);
		if (m_fLastVoiceTime + s_cfAwayTime < time && number < s_ciAwayVOFreq)
			voice = VOICE_LONG_AWAY;
		else if (number < s_ciReturnVOFreq)
			voice = VOICE_RETURN;
	}
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(m_iVoice),
	                                        static_cast<ASoundManager::VOICETYPE>(voice));
	m_fLastVoiceTime = time;
	return true;
}

bool AGameDialog::OnDeactivate()
{
	ActivationEvent event{ActivationEvent::DEACTIVATED};
	m_oActivationEmitter.Throw(&event);
	return true;
}

bool AGameDialog::OnUpdate(float)
{
	UpdateFields();
	return true;
}

// Fields

bool AGameDialog::DeserialiseFields(const PProperties* properties)
{
	Toshi::TQList<PProperties::PProperty>::Iterator position = properties->Begin();
	while (const PProperties::PProperty* block = properties->FindProperty(Name("Field"), position))
	{
		const PProperties* fieldProperties = block->GetValue()->GetProperties();
		const PPropertyValue* type = fieldProperties->GetRequiredProperty(Name("type"), PPropertyValue::TYPE_TPCSTRING);
		if (!type)
			return false;
		const TClass* fieldClass = TClass::Find(type->GetTPCString().GetCString().GetString(0), nullptr);
		auto* field = static_cast<ADialogField*>(fieldClass->CreateObject());
		field->Deserialise(block->GetName().GetSubName().GetCString().GetString(0), fieldProperties);
		m_oFields.InsertTail(field);
	}
	return true;
}

void AGameDialog::GenerateAccessorCollection(AAccessorCollection& collection)
{
	if (AParkManager* park = AParkManager::GetParkManager())
		park->FillAccessorCollection(collection);
}

void AGameDialog::UpdateFields()
{
	AAccessorCollection collection;
	GenerateAccessorCollection(collection);
	for (ADialogField* field = m_oFields.Begin(); field != m_oFields.End(); field = field->Next())
	{
		PPropertyValue value;
		if (!collection.AccessGet(field->GetVarName(), value))
			continue;
		bool canDecrease;
		bool canIncrease;
		collection.AccessCanModify(field->GetVarName(), canDecrease, canIncrease);
		field->Update(value, canDecrease, canIncrease);
	}
}

void AGameDialog::ForceUpdateFields()
{
	UpdateFields();
}

void AGameDialog::OnChangeField(ADialogField& field, const PPropertyValue& value)
{
	AAccessorCollection collection;
	GenerateAccessorCollection(collection);
	collection.AccessSet(field.GetVarName(), value);
	UpdateField(collection, field);
}

void AGameDialog::OnDecrementField(ADialogField& field)
{
	AAccessorCollection collection;
	GenerateAccessorCollection(collection);
	collection.AccessModify(field.GetVarName(), PPropertyValue(-1));
	UpdateField(collection, field);
}

void AGameDialog::OnIncrementField(ADialogField& field)
{
	AAccessorCollection collection;
	GenerateAccessorCollection(collection);
	collection.AccessModify(field.GetVarName(), PPropertyValue(1));
	UpdateField(collection, field);
}

void AGameDialog::OnCommandField(ADialogField& field)
{
	AAccessorCollection collection;
	GenerateAccessorCollection(collection);
	collection.AccessModify(field.GetVarName(), PPropertyValue(0));
	UpdateField(collection, field);
}

void AGameDialog::OnToggleField(ADialogField& field)
{
	AAccessorCollection collection;
	GenerateAccessorCollection(collection);
	collection.AccessModify(field.GetVarName(), PPropertyValue(0));
	UpdateField(collection, field);
}

void AGameDialog::CanModifyField(ADialogField& field, bool& canDecrease, bool& canIncrease)
{
	AAccessorCollection collection;
	GenerateAccessorCollection(collection);
	collection.AccessCanModify(field.GetVarName(), canDecrease, canIncrease);
}

// Values without a field

void AGameDialog::SetIntField(TGUIWidget* widget, int value, int parameter)
{
	SetStringField(widget, TWString().Format(TWString("%d").GetString(0), value), parameter);
}

void AGameDialog::SetMoneyField(TGUIWidget* widget, int value, int parameter)
{
	widget->SetParameter(parameter, ALocale::FormatMoney(value));
}

void AGameDialog::SetFloatField(TGUIWidget* widget, float value, int parameter)
{
	SetStringField(widget, TWString().Format(TWString("%0.1f").GetString(0), static_cast<double>(value)), parameter);
}

void AGameDialog::SetStringField(TGUIWidget* widget, const TWString& value, int parameter)
{
	widget->SetParameter(parameter, TSystem::GetLocale()->GetTemporary(value));
}

void AGameDialog::SetToggleField(TGUIWidget* widget, bool value)
{
	widget->SetState(PGUIToggleButton::STATE_TOGGLED, value);
}

void AGameDialog::SetSliderField(TGUIWidget* widget, float value)
{
	static_cast<PGUISliderBar*>(widget)->SetCurrentValue(value);
}

// The advisor

int AGameDialog::ChooseVoice()
{
	const Toshi::TGUIStyle* style = m_pGUIDialog->GetStyle();
	if (!style || style->GetParameterCount() == 0)
		return -1;
	const int face = style->FindParameter(Name("FACE"));
	if (face < 0)
		return -1;
	TObject* picture = m_pGUIDialog->GetParameter(face).GetTObject();
	if (!picture || !picture->IsA(Toshi::TGUITextureSection::m_sClass))
		return -1;
	// In the order of the voices.
	constexpr const char* FACES[] = {"facebuttonGrant",   "facebuttonSattler",  "facebuttonWu",
	                                 "facebuttonHammond", "facebuttonLudlow",   "facebuttonArnold",
	                                 "facebuttonMuldoon", "facebuttonJanePower"};
	const TPCString name = static_cast<Toshi::TGUITextureSection*>(picture)->GetName();
	for (int i = 0; i < static_cast<int>(std::size(FACES)); ++i)
		if (name == Name(FACES[i]))
			return i;
	return -1;
}

void AGameDialog::UpdateVoiceChoice()
{
	m_iVoice = ChooseVoice();
}

int AGameDialog::GetVoice()
{
	return m_iVoice;
}

// The sides

void AGameDialog::SwitchSide()
{
	if (m_iSideCount <= 1)
		return;
	int shown = 0;
	while (shown < m_iSideCount && !m_apSides[shown]->IsVisible())
		++shown;
	if (shown == m_iSideCount)
		return;
	const int next = (shown + 1) % m_iSideCount;
	for (int i = 0; i < MAX_SIDES; ++i)
		m_apSides[i]->SetState(TGUIWidget::STATE_VISIBLE, i == next);
	m_pGUIDialog->RequestFocus();
}

bool TSTDCALL AGameDialog::OnFlipAction(AGameDialog* dialog, PGUIButton*, Toshi::TGUIActionEvent*)
{
	dialog->SwitchSide();
	return true;
}

// Accessors

PGUIDialog* AGameDialog::GetGUIDialog() const
{
	return m_pGUIDialog;
}

TPCString AGameDialog::GetBackgroundPicture() const
{
	return m_sBackground;
}

void AGameDialog::SetBackgroundPicture(const char* file)
{
	m_sBackground = Name(file);
}

AGUIGameHUD::HUDComponents AGameDialog::GetHUDComponents() const
{
	return m_eHUDComponents;
}

void AGameDialog::SetHUDComponents(AGUIGameHUD::HUDComponents components)
{
	m_eHUDComponents = components;
}

AGUISystem::DialogLocation AGameDialog::GetLocation() const
{
	return m_eLocation;
}

void AGameDialog::SetLocation(AGUISystem::DialogLocation location)
{
	m_eLocation = location;
}

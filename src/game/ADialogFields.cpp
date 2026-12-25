#include "game/ADialogFields.h"

#include "game/AEnclosureAnalyser.h"
#include "game/AGameDialog.h"
#include "game/AInputMap.h"
#include "game/ALocale.h"
#include "game/AUnitBuilding.h"
#include "game/AVisComponent.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPanel.h"
#include "pguicore/PGUIPushButton.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUIToggleButton.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUITextureSection;
using Toshi::TGUIWidget;
using Toshi::TLocale;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TWString;

JPOG_DEFINE_CLASS(ADialogLabelField, ADialogField)
JPOG_DEFINE_CLASS(ADialogCycleField, ADialogLabelField)
JPOG_DEFINE_CLASS(ADialogCommandField, ADialogField)
JPOG_DEFINE_CLASS(ADialogToggleField, ADialogField)
JPOG_DEFINE_CLASS(ADialogSliderField, ADialogField)
JPOG_DEFINE_CLASS(ADialogPictureField, ADialogField)
JPOG_DEFINE_CLASS(ADialogUpgradeField, ADialogField)
JPOG_DEFINE_CLASS(ADialogVisibleDinosField, ADialogField)
JPOG_DEFINE_CLASS(ADialogVisitorFeedbackField, ADialogField)

namespace
{

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

// A text of its own for a widget, which FormatText changes in place.
void GiveText(TGUIWidget& widget)
{
	widget.SetParameter(0, TSystem::GetLocale()->GetVolatile(TWString("")));
}

template <class Value> void FormatText(const TGUIWidget& widget, const TWString& format, Value value)
{
	widget.GetParameter(0).GetTLString().GetVolatileString().Format(format.GetString(0), value);
}

} // namespace

// ADialogLabelField

ADialogLabelField::ADialogLabelField() = default;

ADialogLabelField::ADialogLabelField(const char* name) : ADialogField(name)
{
}

ADialogLabelField::ADialogLabelField(const char* name, ParamTransformFunction transform) : ADialogField(name, transform)
{
}

ADialogLabelField::ADialogLabelField(const char* name, int* labels, int labelCount)
    : ADialogField(name), m_aLabels(std::make_unique<TLString[]>(static_cast<std::size_t>(labelCount))),
      m_iLabelCount(labelCount)
{
	for (int i = 0; i < labelCount; ++i)
		m_aLabels[static_cast<std::size_t>(i)] = TSystem::GetLocale()->Get(labels[i]);
}

ADialogLabelField::ADialogLabelField(const char* name, int format)
    : ADialogField(name), m_sFormat(TSystem::GetLocale()->Get(format))
{
}

ADialogLabelField::ADialogLabelField(const char* name, TLString format) : ADialogField(name), m_sFormat(format)
{
}

ADialogLabelField::ADialogLabelField(const char* name, const unsigned short* format)
    : ADialogLabelField(name, format, nullptr)
{
}

ADialogLabelField::ADialogLabelField(const char* name, const unsigned short* format, ParamTransformFunction transform)
    : ADialogField(name, transform), m_sFormat(TSystem::GetLocale()->GetTemporary(format))
{
}

ADialogLabelField::~ADialogLabelField()
{
	if (m_pWidget)
		GiveText(*m_pWidget);
}

bool ADialogLabelField::Deserialise(const char* name, const PProperties* properties)
{
	const TPCString formatName = Name("format");
	if (const PPropertyValue* format = properties->GetOptionalProperty(formatName, PPropertyValue::TYPE_TPCSTRING))
		m_sFormat = TSystem::GetLocale()->GetTemporary(TWString(format->GetTPCString().GetCString()));
	if (const PPropertyValue* format = properties->GetOptionalProperty(formatName, PPropertyValue::TYPE_TLSTRING))
		m_sFormat = format->GetTLString();
	if (const PPropertyValue* labels = properties->GetOptionalProperty(Name("labels"), PPropertyValue::TYPE_ARRAY))
	{
		const auto& values = labels->GetArray()->GetValues();
		m_iLabelCount = values.GetNumElements();
		m_aLabels = std::make_unique<TLString[]>(static_cast<std::size_t>(m_iLabelCount));
		for (int i = 0; i < m_iLabelCount; ++i)
			m_aLabels[static_cast<std::size_t>(i)] = values[i].GetTLString();
	}
	return ADialogField::Deserialise(name, properties);
}

void ADialogLabelField::Connect(AGameDialog* dialog)
{
	m_pDialog = dialog;
	m_pWidget = dialog->GetGUIDialog()->FindNamedChild(m_sGUIName);
	GiveText(*m_pWidget);
}

// A format has tags if the value is a number, and "%s" if it is a text.
void ADialogLabelField::UpdateImpl(const PPropertyValue& value, bool, bool)
{
	TLocale& locale = *TSystem::GetLocale();
	const bool hasFormat = !m_sFormat.GetLocalisedString().IsEmpty();
	const TClass* type = value.GetType();
	if (type == PPropertyValue::TYPE_FLOAT)
	{
		if (hasFormat)
			m_pWidget->SetParameter(0, ALocale::FormatTags(m_sFormat, value));
		else
			FormatText(*m_pWidget, "%f", static_cast<double>(value.GetFloat()));
		// Negative numbers look different.
		m_pWidget->SetState(TGUIWidget::STATE_SELECTED, value.GetFloat() < 0.0f);
		m_pWidget->InvalidateComponentCache(false);
	}
	else if (type == PPropertyValue::TYPE_INT)
	{
		if (m_aLabels)
			m_pWidget->SetParameter(0, m_aLabels[static_cast<std::size_t>(value.GetInteger())]);
		else if (hasFormat)
			m_pWidget->SetParameter(0, ALocale::FormatTags(m_sFormat, value));
		else
			FormatText(*m_pWidget, "%d", value.GetInteger());
		m_pWidget->InvalidateComponentCache(false);
	}
	else if (type == PPropertyValue::TYPE_TLSTRING)
	{
		if (hasFormat)
			FormatText(*m_pWidget, m_sFormat.GetLocalisedString(),
			           value.GetTLString().GetLocalisedString().GetString(0));
		else
			m_pWidget->SetParameter(0, value.GetTLString());
		m_pWidget->SetStyle(m_pWidget->GetStyle()); // measures the text again
	}
	else if (type == PPropertyValue::TYPE_TPCSTRING)
	{
		m_pWidget->SetParameter(0, locale.GetTemporary(TWString(value.GetTPCString().GetCString())));
	}
	else if (type == PPropertyValue::TYPE_TPWSTRING)
	{
		m_pWidget->SetParameter(0, locale.GetTemporary(value.GetTPWString().GetWString()));
		m_pWidget->SetStyle(m_pWidget->GetStyle());
	}
}

// ADialogCycleField

ADialogCycleField::ADialogCycleField() = default;

ADialogCycleField::ADialogCycleField(const char* name) : ADialogLabelField(name)
{
}

ADialogCycleField::ADialogCycleField(const char* name, ParamTransformFunction transform)
    : ADialogLabelField(name, transform)
{
}

ADialogCycleField::ADialogCycleField(const char* name, int* labels, int labelCount)
    : ADialogLabelField(name, labels, labelCount)
{
}

ADialogCycleField::ADialogCycleField(const char* name, int format) : ADialogLabelField(name, format)
{
}

ADialogCycleField::ADialogCycleField(const char* name, const unsigned short* format) : ADialogLabelField(name, format)
{
}

ADialogCycleField::~ADialogCycleField() = default;

bool ADialogCycleField::Deserialise(const char* name, const PProperties* properties)
{
	return ADialogLabelField::Deserialise(name, properties);
}

void ADialogCycleField::Connect(AGameDialog* dialog)
{
	ADialogLabelField::Connect(dialog);
	if (!m_pWidget->IsA(PGUISliderBar::m_sClass))
	{
		m_oInputListener.Connect(m_pWidget->GetInputEmitter(), this, OnInputEvent, 0);
		return;
	}
	auto& slider = static_cast<PGUISliderBar&>(*m_pWidget);
	m_oValueListener.Connect(slider.GetValueEmitter(), this, OnValueChange, 0);
	slider.SetRange(-1.0f, 1.0f);
	slider.SetCurrentValue(0.0f);
}

// The slider only moves to the sides that are possible.
void ADialogCycleField::UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease)
{
	ADialogLabelField::UpdateImpl(value, canDecrease, canIncrease);
	if (!m_pWidget->IsA(PGUISliderBar::m_sClass))
		return;
	auto& slider = static_cast<PGUISliderBar&>(*m_pWidget);
	slider.SetMinimumValue(canDecrease ? -1.0f : 0.0f);
	slider.SetMaximumValue(canIncrease ? 1.0f : 0.0f);
}

bool TSTDCALL ADialogCycleField::OnInputEvent(ADialogCycleField* field, TGUIWidget*, Toshi::TGUIWidgetInputEvent* event)
{
	if (event->m_pInput->GetEventType() != Toshi::TInputInterface::EVENT_BUTTON_DOWN)
		return true;
	const int doodad = event->m_pInput->GetDoodad();
	if (AInputMap::GetInputMap()->IsInput(doodad, AGUICommands::COMMAND_LEFT))
		field->m_pDialog->OnDecrementField(*field);
	else if (AInputMap::GetInputMap()->IsInput(doodad, AGUICommands::COMMAND_RIGHT))
		field->m_pDialog->OnIncrementField(*field);
	else
		return true;
	event->m_bHandled = true;
	return false;
}

bool TSTDCALL ADialogCycleField::OnValueChange(ADialogCycleField* field, PGUISliderBar* slider,
                                               Toshi::TGUIValueChangeEvent* event)
{
	bool canDecrease;
	bool canIncrease;
	field->m_pDialog->CanModifyField(*field, canDecrease, canIncrease);
	const float value = event->GetFloat();
	if (value < 0.0f && canDecrease)
		field->m_pDialog->OnDecrementField(*field);
	else if (value > 0.0f && canIncrease)
		field->m_pDialog->OnIncrementField(*field);
	else
		return true;
	slider->SetCurrentValue(0.0f);
	return true;
}

// ADialogCommandField

ADialogCommandField::ADialogCommandField() = default;

ADialogCommandField::ADialogCommandField(const char* name) : ADialogField(name)
{
}

ADialogCommandField::~ADialogCommandField() = default;

bool ADialogCommandField::Deserialise(const char* name, const PProperties* properties)
{
	return ADialogField::Deserialise(name, properties);
}

void ADialogCommandField::Connect(AGameDialog* dialog)
{
	m_pDialog = dialog;
	m_pButton = static_cast<PGUIButton*>(dialog->GetGUIDialog()->FindNamedChild(m_sGUIName));
	m_oActionListener.Connect(m_pButton->GetActionEmitter(), this, OnActionEvent, 0);
}

void ADialogCommandField::Update(AUnit*)
{
	bool canDecrease = true;
	bool canIncrease = true;
	m_pDialog->CanModifyField(*this, canDecrease, canIncrease);
	m_pButton->SetState(TGUIWidget::STATE_ENABLED, canDecrease);
}

void ADialogCommandField::UpdateImpl(const PPropertyValue&, bool, bool)
{
}

bool TSTDCALL ADialogCommandField::OnActionEvent(ADialogCommandField* field, PGUIButton*, Toshi::TGUIActionEvent*)
{
	field->m_pDialog->OnCommandField(*field);
	return true;
}

// ADialogToggleField

ADialogToggleField::ADialogToggleField() = default;

ADialogToggleField::ADialogToggleField(const char* name) : ADialogField(name)
{
}

ADialogToggleField::~ADialogToggleField() = default;

bool ADialogToggleField::Deserialise(const char* name, const PProperties* properties)
{
	return ADialogField::Deserialise(name, properties);
}

void ADialogToggleField::Connect(AGameDialog* dialog)
{
	m_pDialog = dialog;
	m_pButton = static_cast<PGUIButton*>(dialog->GetGUIDialog()->FindNamedChild(m_sGUIName));
	m_oActionListener.Connect(m_pButton->GetActionEmitter(), this, OnActionEvent, 0);
}

void ADialogToggleField::Update(AUnit*)
{
}

void ADialogToggleField::UpdateImpl(const PPropertyValue& value, bool, bool)
{
	m_pButton->SetState(PGUIToggleButton::STATE_TOGGLED, value.GetBoolean());
}

bool TSTDCALL ADialogToggleField::OnActionEvent(ADialogToggleField* field, PGUIButton* button, Toshi::TGUIActionEvent*)
{
	PPropertyValue value;
	value.SetBoolean(button->IsState(PGUIToggleButton::STATE_TOGGLED));
	field->m_pDialog->OnChangeField(*field, value);
	return true;
}

// ADialogSliderField

ADialogSliderField::ADialogSliderField() = default;

ADialogSliderField::ADialogSliderField(const char* name, float minimum, float maximum, float step,
                                       ParamTransformFunction transform)
    : ADialogField(name, transform), m_fMinimum(minimum), m_fMaximum(maximum), m_fStep(step)
{
}

ADialogSliderField::~ADialogSliderField() = default;

bool ADialogSliderField::Deserialise(const char* name, const PProperties* properties)
{
	const auto read = [&](const char* property, float& value)
	{
		if (const PPropertyValue* found = properties->GetRequiredProperty(Name(property), PPropertyValue::TYPE_FLOAT))
			value = found->GetFloat();
	};
	read("minval", m_fMinimum);
	read("maxval", m_fMaximum);
	read("step", m_fStep);
	return ADialogField::Deserialise(name, properties);
}

void ADialogSliderField::Connect(AGameDialog* dialog)
{
	m_pDialog = dialog;
	m_pSlider = static_cast<PGUISliderBar*>(dialog->GetGUIDialog()->FindNamedChild(m_sGUIName));
	m_pSlider->SetRange(m_fMinimum, m_fMaximum);
	m_pSlider->SetStepValue(m_fStep);
	m_oValueListener.Connect(m_pSlider->GetValueEmitter(), this, OnSliderChange, 0);
}

void ADialogSliderField::UpdateImpl(const PPropertyValue& value, bool, bool)
{
	m_pSlider->SetCurrentValue(value.GetFloat());
}

bool TSTDCALL ADialogSliderField::OnSliderChange(ADialogSliderField* field, PGUISliderBar*,
                                                 Toshi::TGUIValueChangeEvent* event)
{
	field->m_pDialog->OnChangeField(*field, *event);
	return false;
}

// ADialogPictureField

ADialogPictureField::ADialogPictureField() = default;

ADialogPictureField::ADialogPictureField(const char* name) : ADialogField(name)
{
}

ADialogPictureField::~ADialogPictureField() = default;

void ADialogPictureField::AddPicture(const char* name)
{
	m_aPictures[m_iPictureCount++] = Name(name);
}

bool ADialogPictureField::Deserialise(const char* name, const PProperties* properties)
{
	if (const PPropertyValue* count = properties->GetRequiredProperty(Name("numpictures"), PPropertyValue::TYPE_INT))
	{
		m_iPictureCount = count->GetInteger();
		for (int i = 0; i < m_iPictureCount; ++i)
		{
			TCString number;
			number.Format("%i", i);
			const PPropertyValue* picture = properties->GetRequiredProperty(
			    Name("picture"), TSystem::GetCStringPool()->Get(number), PPropertyValue::TYPE_PROPS);
			if (!picture)
				continue;
			const PPropertyValue* file =
			    picture->GetProperties()->GetRequiredProperty(Name("name"), PPropertyValue::TYPE_TPCSTRING);
			if (file)
				m_aPictures[i] = file->GetTPCString();
		}
	}
	return ADialogField::Deserialise(name, properties);
}

void ADialogPictureField::Connect(AGameDialog* dialog)
{
	m_pDialog = dialog;
	m_pWidget = dialog->GetGUIDialog()->FindNamedChild(m_sGUIName);
}

void ADialogPictureField::UpdateImpl(const PPropertyValue& value, bool, bool)
{
	int picture = -1;
	if (value.IsType(PPropertyValue::TYPE_BOOL))
		picture = value.GetBoolean() ? 0 : -1;
	else if (value.IsType(PPropertyValue::TYPE_INT))
		picture = value.GetInteger();
	if (picture == m_iPicture)
		return;
	m_iPicture = picture;
	SetPicture(picture == -1 ? TPCString() : m_aPictures[picture]);
}

void ADialogPictureField::SetPicture(const TPCString& name)
{
	m_pWidget->SetParameter(0, name.IsEmpty() ? nullptr : jpog::FindTextureSection(name));
	m_pWidget->GetWindow()->Layout(-1, -1);
	m_pWidget->GetWindow()->Pack();
}

// ADialogUpgradeField

ADialogUpgradeField::ADialogUpgradeField() = default;

ADialogUpgradeField::ADialogUpgradeField(const char* name) : ADialogField(name)
{
}

ADialogUpgradeField::~ADialogUpgradeField()
{
	delete m_pIcon;
}

void ADialogUpgradeField::Create(const TPCString& name, TGUITextureSection* icon)
{
	m_pIcon = new PGUIPanel;
	m_pIcon->SetStyle(jpog::GetGUIInterface()->FindStyleInstance(Name("tIcon")));
	m_pIcon->SetSizeMode(TGUIWidget::SIZE_PREFERRED, TGUIWidget::SIZE_PREFERRED);
	m_pIcon->SetParameter(0, icon);
	m_pIcon->SetState(TGUIWidget::STATE_ENABLED, false);
	m_pIcon->SetState(TGUIWidget::STATE_VISIBLE, true);
	m_sVarName = name;
}

bool ADialogUpgradeField::Deserialise(const char*, const PProperties*)
{
	return false;
}

void ADialogUpgradeField::Connect(AGameDialog* dialog)
{
	m_pDialog = dialog;
	dialog->GetGUIDialog()->FindNamedChild("UpgradePanel")->AddWidget(m_pIcon, false);
}

void ADialogUpgradeField::Update(AUnit*)
{
}

void ADialogUpgradeField::UpdateImpl(const PPropertyValue& value, bool, bool)
{
	m_pIcon->SetState(TGUIWidget::STATE_ENABLED, value.GetBoolean());
}

// ADialogVisibleDinosField

ADialogVisibleDinosField::ADialogVisibleDinosField() = default;

ADialogVisibleDinosField::~ADialogVisibleDinosField()
{
	for (const Widgets& widgets : m_aWidgets)
	{
		if (widgets.pDinoCount)
			widgets.pDinoCount->SetParameter(0, TLString());
		if (widgets.pSpeciesCount)
			widgets.pSpeciesCount->SetParameter(0, TLString());
	}
}

bool ADialogVisibleDinosField::Deserialise(const char* name, const PProperties* properties)
{
	return ADialogField::Deserialise(name, properties);
}

void ADialogVisibleDinosField::Connect(AGameDialog* dialog)
{
	for (int i = 0; i < KIND_COUNT; ++i)
	{
		const auto find = [&](const char* name)
		{
			TCString fullName;
			fullName.Format("%s%i", name, i + 1);
			return dialog->GetGUIDialog()->FindNamedChild(fullName.GetString(0));
		};
		Widgets& widgets = m_aWidgets[i];
		widgets.pDinoCount = find("DinoCount");
		widgets.pIcon = find("DinoIcon");
		widgets.pSpeciesCount = find("SpeciesCount");
		GiveText(*widgets.pDinoCount);
		GiveText(*widgets.pSpeciesCount);
	}
}

void ADialogVisibleDinosField::Update(AUnit* unit)
{
	AUnitBuilding* building = static_cast<AUnitBuilding*>(unit)->GetMasterBuilding();
	auto* component = static_cast<AVisComponent*>(building->GetComponent(AVisComponent::m_sClass));
	AEnclosureAnalyser* enclosure = component->GetEnclosureAnalyser();
	int species[KIND_COUNT];
	int dinosaurs[KIND_COUNT];
	enclosure->GetClassSpeciesCount(species);
	enclosure->GetClassIndividualCount(dinosaurs);
	for (int i = 0; i < KIND_COUNT; ++i)
	{
		const Widgets& widgets = m_aWidgets[i];
		FormatText(*widgets.pSpeciesCount, "%d", species[i]);
		FormatText(*widgets.pDinoCount, "%d", dinosaurs[i]);
		const bool isAny = species[i] > 0;
		widgets.pDinoCount->SetState(TGUIWidget::STATE_ENABLED, isAny);
		widgets.pSpeciesCount->SetState(TGUIWidget::STATE_ENABLED, isAny);
		widgets.pIcon->SetState(TGUIWidget::STATE_ENABLED, isAny);
	}
}

void ADialogVisibleDinosField::UpdateImpl(const PPropertyValue&, bool, bool)
{
}

// ADialogVisitorFeedbackField

TGUITextureSection* ADialogVisitorFeedbackField::ms_pFeedbackIcon[3];

ADialogVisitorFeedbackField::ADialogVisitorFeedbackField() = default;
ADialogVisitorFeedbackField::~ADialogVisitorFeedbackField() = default;

bool ADialogVisitorFeedbackField::Deserialise(const char* name, const PProperties* properties)
{
	return ADialogField::Deserialise(name, properties);
}

void ADialogVisitorFeedbackField::Connect(AGameDialog* dialog)
{
	m_pDialog = dialog;
	m_pWidget = dialog->GetGUIDialog()->FindNamedChild(m_sGUIName);
}

void ADialogVisitorFeedbackField::UpdateImpl(const PPropertyValue& value, bool, bool)
{
	if (!ms_pFeedbackIcon[0])
	{
		ms_pFeedbackIcon[0] = jpog::FindTextureSection(Name("icon_bubble_sat6"));
		ms_pFeedbackIcon[1] = jpog::FindTextureSection(Name("icon_bubble_sat3"));
		ms_pFeedbackIcon[2] = jpog::FindTextureSection(Name("icon_bubble_sat1"));
	}
	m_pWidget->SetParameter(0, ms_pFeedbackIcon[value.GetInteger()]);
}

#include "game/AUnitDialog.h"

#include "game/ADialogFields.h"
#include "game/AParkManager.h"
#include "game/AResearchEffect.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AVisibleUnit.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_NO_STATICS(AUnitDialog)
JPOG_DEFINE_CLASS_COMMON(AUnitDialog, AGameDialog)

namespace
{

const char* const IDENTIFIER = "Identifier"; // the widget with the number of the unit

} // namespace

// It needs a unit type or the name of a dialog.
TObject* TSTDCALL AUnitDialog::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AUnitDialog::CreateObjectInPlace(void*)
{
	return nullptr;
}

AUnitDialog::AUnitDialog() = default;

AUnitDialog::AUnitDialog(const char* name, AGUISystem::DialogLocation location)
    : AGameDialog(name, location, jpog::DEFAULT_DIALOG_HUD)
{
}

AUnitDialog::AUnitDialog(AUnitFactoryUnitType* type, AGUISystem::DialogLocation location)
{
	TPCString name;
	if (!type->GetUnitAttribute(name, "GUIDialog", "Unit"))
	{
		Toshi::TCString className(type->GetTClass()->GetName());
		className += "Dialog";
		name = TSystem::GetCStringPool()->Get(className);
	}
	if (!name.GetCString().IsEmpty())
	{
		PGUIDialog* dialog = jpog::GetSkuDialog(name.GetCString().GetString(0));
		if (dialog)
			m_pGUIDialog = dialog->IsA(PGUIDialog::m_sClass) ? dialog : nullptr;
	}
	if (!m_pGUIDialog)
		return;
	SetLocation(location);
	if (const PProperties* fields = type->GetSubSection("Dialog"))
		DeserialiseFields(fields);
	SetUnitType(type);
}

AUnitDialog::~AUnitDialog() = default;

bool AUnitDialog::Create()
{
	if (!m_pGUIDialog)
		return false;
	if (m_pGUIDialog->FindNamedChild(IDENTIFIER))
		m_oFields.InsertTail(new ADialogLabelField(IDENTIFIER));
	return AGameDialog::Create();
}

bool AUnitDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	return command == AGUICommands::COMMAND_TAC_MAP_ACTIVATE || AGameDialog::ProcessCommand(command, widget);
}

bool AUnitDialog::OnActivate()
{
	return AGameDialog::OnActivate();
}

bool AUnitDialog::OnDeactivate()
{
	return AGameDialog::OnDeactivate();
}

bool AUnitDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AUnitDialog::GenerateAccessorCollection(AAccessorCollection& collection)
{
	if (AUnit* unit = GetAttachedUnit())
		static_cast<AVisibleUnit*>(unit)->FillAccessorCollection(collection);
	AGameDialog::GenerateAccessorCollection(collection);
}

void AUnitDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
	AUnit* unit = GetAttachedUnit();
	if (!unit)
		return;
	const TPCString identifier = TSystem::GetCStringPool()->Get(IDENTIFIER);
	for (ADialogField* field = m_oFields.Begin(); field != m_oFields.End(); field = field->Next())
	{
		if (field->GetVarName() == identifier)
			UpdateIdentifierField(field, unit);
		else
			field->Update(unit);
	}
}

void AUnitDialog::AttachUnit(Toshi::TManagedPtr<AUnitProxy> unit)
{
	m_pUnit = unit;
	UpdateFields();
}

void AUnitDialog::DetachUnit()
{
	m_pUnit = nullptr;
}

void AUnitDialog::GenerateUpgradeFields(Toshi::TNodeList<AResearchItem>& items)
{
	for (AResearchItem* item = items.Begin(); item != items.End(); item = item->Next())
	{
		const Toshi::TNodeList<AResearchEffect>& effects = item->GetEffects();
		for (AResearchEffect* effect = effects.Begin(); effect != effects.End(); effect = effect->Next())
		{
			if (!effect->IsA(AResearchUpgradeUnitEffect::m_sClass))
				continue;
			const auto* upgrade = static_cast<AResearchUpgradeUnitEffect*>(effect);
			if (upgrade->GetUnitType() != m_pUnitType)
				continue;
			auto* field = new ADialogUpgradeField();
			field->Create(upgrade->GetAccessorName(), upgrade->GetIcon());
			m_oFields.InsertTail(field);
		}
	}
}

void AUnitDialog::UpdateIdentifierField(ADialogField* field, AUnit* unit)
{
	const unsigned int number = unit->GetUnitCountIdentifier();
	const unsigned int maximum = unit->GetUnitCountMaximum();
	Toshi::TWString text;
	text.Format(Toshi::TWString("%i/%i").GetString(0), number, maximum);
	field->Update(PPropertyValue(TSystem::GetWStringPool()->Get(text)), false, false);
}

void AUnitDialog::SetUnitType(AUnitFactoryUnitType* type)
{
	m_pUnitType = type;
	AResearchManager* research = AParkManager::GetResearchManager();
	GenerateUpgradeFields(research->GetNotAvailableItems());
	GenerateUpgradeFields(research->GetAvailableItems());
	GenerateUpgradeFields(research->GetCompletedItems());
}

AUnitFactoryUnitType* AUnitDialog::GetUnitType()
{
	return m_pUnitType;
}

AUnit* AUnitDialog::GetAttachedUnit()
{
	return m_pUnit ? m_pUnit->GetUnit() : nullptr;
}

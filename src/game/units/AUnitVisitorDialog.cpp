#include "game/units/AUnitVisitorDialog.h"

#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/ADialogFields.h"
#include "game/ADinoInfo.h"
#include "game/ADinoList.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/AVisitorInterface.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIRowData.h"
#include "pguicore/PGUITableBox.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;

namespace
{

ADialogPictureField* CreatePictureField(const char* name, const char* picture)
{
	auto* field = new ADialogPictureField(name);
	field->AddPicture(picture);
	return field;
}

PGUIRowData* CreateRow(const TLString& text)
{
	constexpr int VALUES[] = {1};
	constexpr unsigned int STATE = 5;
	auto* row = new PGUIRowData(1, VALUES, STATE);
	*row->GetParameterValues(0) = text;
	return row;
}

} // namespace

JPOG_DEFINE_CLASS(AUnitVisitorDialog, AUnitDialog)

const unsigned int AUnitVisitorDialog::sm_uiMaskInvalid = 0;

AUnitVisitorDialog::AUnitVisitorDialog() : AUnitDialog("AUnitVisitorDialog", static_cast<AGUISystem::DialogLocation>(3))
{
	m_oFields.InsertTail(new ADialogLabelField("VisitorName"));
	m_oFields.InsertTail(new ADialogLabelField("VisitorType"));
	m_oFields.InsertTail(new ADialogLabelField("VisitorMoney", TSystem::GetLocale()->Get("FieldFormat_Money")));
	m_oFields.InsertTail(new ADialogLabelField("VisitorDinoSpeciesSeen"));
	m_oFields.InsertTail(new ADialogLabelField("VisitorComment"));
	m_oFields.InsertTail(new ADialogSliderField("VisitorSecurity", 0.0f, 1.0f, 0.1f, nullptr));
	m_oFields.InsertTail(new ADialogLabelField("VisitorDinoExp"));
	m_oFields.InsertTail(CreatePictureField("VisitorUmbrella", "icon_bubble_umbrella"));
	m_oFields.InsertTail(CreatePictureField("VisitorSouvenir", "icon_bubble_souvenir"));
	m_oFields.InsertTail(CreatePictureField("VisitorRescue", "icon_bubble_rescue"));
	m_pDinoList = static_cast<PGUITableBox*>(m_pGUIDialog->FindNamedChild("VisitorDinoSeenList"));
	m_pDinoList->Initialise();
	m_pDinoList->SetSelectionMode(static_cast<PGUITableBox::SelectionMode>(0));
}

AUnitVisitorDialog::~AUnitVisitorDialog()
{
	m_pDinoList->Flush();
}

void AUnitVisitorDialog::ShowNewUnit()
{
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	m_uiShownMask = sm_uiMaskInvalid;
	RefreshDinoList();
}

bool AUnitVisitorDialog::OnActivate()
{
	const bool isActive = AUnitDialog::OnActivate();
	ShowNewUnit();
	m_fRefreshTime = 0.0f;
	return isActive;
}

bool AUnitVisitorDialog::OnDeactivate()
{
	m_pDinoList->RemoveAllItems();
	return AUnitDialog::OnDeactivate();
}

bool AUnitVisitorDialog::OnUpdate(float deltaTime)
{
	static const float period = AConstants::GetFloatConstant(AConstantTypes::ParkDialogRefreshPeriod);
	const bool result = AUnitDialog::OnUpdate(deltaTime);
	m_fRefreshTime += deltaTime;
	if (m_fRefreshTime > period)
		RefreshDinoList();
	return result;
}

void AUnitVisitorDialog::AttachUnit(Toshi::TManagedPtr<AUnitProxy> unit)
{
	if (AUnit::GetUnitFromProxy(unit) == GetAttachedUnit())
		return;
	AUnitDialog::AttachUnit(unit);
	ShowNewUnit();
}

ADialogField* AUnitVisitorDialog::FindField(const char* name)
{
	for (ADialogField* field = m_oFields.Begin(); field != m_oFields.End(); field = field->Next())
	{
		if (TSystem::StringCompare(field->GetGUIName().GetCString().GetString(0), name, -1) == 0)
			return field;
	}
	return nullptr;
}

// Quirk `visitor-dialog-list`: it makes the whole list again each time, as nothing sets m_uiShownMask to what it shows.
void AUnitVisitorDialog::RefreshDinoList()
{
	m_fRefreshTime = 0.0f;
	auto* visitor = static_cast<AVisitorInterface*>(GetAttachedUnit());
	if (!visitor)
		return;
	const unsigned int mask = visitor->GetDinoExperienceQualities()->GetDinoSeenMask();
	PGUIRowData* oldRow = m_pDinoList->GetSelectedItem();
	const TLString selected = oldRow ? oldRow->GetParameterValues(0)->GetTLString() : TLString();
	if (mask == m_uiShownMask && m_uiShownMask != 0)
		return;
	m_pDinoList->RemoveAllItems();
	if (mask == 0)
		return;

	ADinoList& species = *AParkManager::GetDNAManager()->GetDinoList();
	Toshi::TArray<int> indices(10, 0);
	species.ExpandDinoMask(mask, indices);
	species.SortDinoArray(indices, ADinoList::DinoCompareWorthReverse, ADinoList::DinoCompareName);
	PGUIRowData* selectedRow = nullptr;
	const auto addRow = [&](PGUIRowData* row)
	{
		m_pDinoList->AddItem(row);
		if (selected == row->GetParameterValues(0)->GetTLString())
			selectedRow = row;
	};
	int rating = -1;
	for (int i = 0; i < indices.GetNumElements(); ++i)
	{
		const ADinoInfo& dinosaur = *species.GetDinoInfo(indices[i]);
		if (dinosaur.GetWorth() != rating)
		{
			rating = dinosaur.GetWorth();
			addRow(CreateDinoListStarRatingBreak(rating));
		}
		addRow(CreateDinoListRow(&dinosaur));
	}
	if (selectedRow)
		m_pDinoList->SelectItem(selectedRow);
}

PGUIRowData* AUnitVisitorDialog::CreateDinoListRow(const ADinoInfo* species)
{
	return CreateRow(species->GetScreenName());
}

PGUIRowData* AUnitVisitorDialog::CreateDinoListStarRatingBreak(int rating)
{
	constexpr int TEXT_RATING = 0x1014; // our name
	return CreateRow(ALocale::FormatTags(TEXT_RATING, PPropertyValue(rating)));
}

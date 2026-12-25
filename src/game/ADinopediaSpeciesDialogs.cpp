#include "game/ADinopediaSpeciesDialogs.h"

#include "game/ADNAManager.h"
#include "game/ADinopediaState.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "game/WidgetText.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(ADinopediaSpeciesListDialog, ADinopediaDialog)
JPOG_DEFINE_CLASS(ADinopediaSpeciesDialog, ADinopediaDialog)
JPOG_DEFINE_CLASS(ADinopediaSizeDialog, ADinopediaDialog)

const int ADinopediaSpeciesListDialog::s_aDinoTypes[TYPE_COUNT][MAX_TYPE_SPECIES] = {
    {10, 12, 13, 14, 16, 20, -1, -1, -1, -1},
    {3, 4, 6, 8, 11, 15, 17, 19, 21, 22},
    {1, 7, 9, 24, -1, -1, -1, -1, -1, -1},
    {0, 2, 5, 18, 23, -1, -1, -1, -1, -1},
};
const int ADinopediaSpeciesListDialog::s_aDinoInTypes[TYPE_COUNT] = {6, 10, 4, 5};
Toshi::TGUITextureSection* ADinopediaSpeciesListDialog::s_aDinoTextures[SPECIES_COUNT];
ADinopediaSpeciesListDialog::ADinoNotes ADinopediaSpeciesListDialog::s_aDinoNotes[SPECIES_COUNT];
int ADinopediaSpeciesListDialog::s_iCurNotes = 10;
int ADinopediaSpeciesListDialog::s_iCurSlot = -1;
int ADinopediaSpeciesListDialog::s_iCurType = 0;
int ADinopediaSpeciesListDialog::s_iCurPos = 0;
int ADinopediaSpeciesListDialog::s_iCurHighlight = 0;
int ADinopediaSpeciesListDialog::s_iLoadCount = 0;

namespace
{

constexpr int SOUND_END_OF_LIST = 0xB;
constexpr const char* NOTES_FILE = "Data/GUI/Dinoped.ini";
constexpr int UNIT_PREFIX_LENGTH = 5; // of "Unit_"

// A row of the list.
class TypeItem : public PGUIItemData
{
public:
	TypeItem(const char* text, int type)
	    : PGUIItemData(PPropertyValue(TSystem::GetLocale()->Get(text)),
	                   TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE),
	      m_iType(type)
	{
	}

	int m_iType;
};

AGUIGameHUD& GetCurrentHUD()
{
	return jpog::GetRootStateController().GetCurrentGameState().GetHUDState();
}

void SetButtons(AGUICommands::eSimJPCommandEnum third)
{
	GetCurrentHUD().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, third,
	                                   AGUICommands::COMMAND_INDEX);
}

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

Toshi::TWString Format(const char* format, int number)
{
	Toshi::TWString text;
	text.Format(Toshi::TWString(format).GetString(0), number);
	return text;
}

void ReadNumber(const PProperties& notes, const char* name, signed char& number)
{
	if (const PPropertyValue* value = notes.GetProperty(Name(name)))
		number = static_cast<signed char>(value->GetInteger());
}

void ReadText(const PProperties& notes, const char* name, TLString& text)
{
	if (const PPropertyValue* value = notes.GetProperty(Name(name)))
		text = value->GetTLString();
}

} // namespace

// Which species of a kind are shown.
struct jpog::SpeciesList
{
	using List = ADinopediaSpeciesListDialog;

	static void ChooseFirst()
	{
		List::s_iCurPos = 0;
		List::s_iCurNotes = List::s_aDinoTypes[List::s_iCurType][0];
		List::s_iCurHighlight = 0;
	}
	static void Choose(int position)
	{
		List::s_iCurPos = position;
		List::s_iCurNotes = List::s_aDinoTypes[List::s_iCurType][position];
	}
	static bool IsLast() // of its kind
	{
		return List::s_iCurPos == List::MAX_TYPE_SPECIES - 1 ||
		       List::s_aDinoTypes[List::s_iCurType][List::s_iCurPos + 1] == -1;
	}
	static void SelectPanel(const List& dialog)
	{
		for (int i = 0; i < List::VIEW_COUNT; ++i)
			dialog.m_apPanels[i]->SetState(TGUIWidget::STATE_SELECTED, i == List::s_iCurHighlight);
	}
	static void PlayEndSound() { ASoundManager::GetInstance()->PlaySound(SOUND_END_OF_LIST); }
};

ADinopediaSpeciesListDialog::ADinopediaSpeciesListDialog() : ADinopediaDialog("ADinopediaSpeciesListDialog")
{
	m_iNumDialogs = 1;
	m_apDialogs = std::make_unique<const TClass*[]>(1);
	m_apDialogs[0] = &ADinopediaSpeciesDialog::m_sClass;
	for (int i = 0; i < VIEW_COUNT; ++i)
	{
		m_apViews[i] = jpog::FindNumberedChild(*m_pGUIDialog, "DinoView%i", i + 1);
		m_apPanels[i] = jpog::FindNumberedChild(*m_pGUIDialog, "Dino%i", i + 1);
		m_apButtons[i] = jpog::FindNumberedChild(*m_pGUIDialog, "DinoButton%i", i + 1);
	}
	m_pPicture = m_pGUIDialog->FindNamedChild("DinoPanel");
	m_pScrollLeft = m_pGUIDialog->FindNamedChild("ScrollLeft");
	m_pScrollLeft->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pScrollRight = m_pGUIDialog->FindNamedChild("ScrollRight");
	m_pName = m_pGUIDialog->FindNamedChild("DinoName");
	m_pPopulation = m_pGUIDialog->FindNamedChild("DinoPop");
	m_pDNA = m_pGUIDialog->FindNamedChild("DinoDNA");
	m_pDigs1 = m_pGUIDialog->FindNamedChild("Digs1");
	m_pDigs2 = m_pGUIDialog->FindNamedChild("Digs2");
	m_pTypeList = static_cast<PGUIListBox*>(m_pGUIDialog->FindNamedChild("DinoTypeList"));
	m_pTypeList->RemoveAllItems();
	const char* const types[TYPE_COUNT] = {"Dinopedia_SmallHerbivores", "Dinopedia_LargeHerbivores",
	                                       "Dinopedia_SmallCarnivores", "Dinopedia_LargeCarnivores"};
	for (int i = 0; i < TYPE_COUNT; ++i)
		m_pTypeList->AddItem(new TypeItem(types[i], i));
	m_pTypeList->RefreshItemList();
	s_iCurType = 0;
	jpog::SpeciesList::ChooseFirst();
}

// The list doesn't delete its items when it goes; the original leaves them.
ADinopediaSpeciesListDialog::~ADinopediaSpeciesListDialog()
{
	m_pTypeList->RemoveAllItems();
}

bool ADinopediaSpeciesListDialog::OnActivate()
{
	LoadNotes();
	UpdateDinos(false);
	PGUIItemData* item = m_pTypeList->GetItemData()->Begin();
	for (int i = 0; i < s_iCurType; ++i)
		item = item->Next();
	m_pTypeList->SelectItem(item);
	jpog::ListenToPushButton(m_oScrollLeftListener, *m_pGUIDialog, "ScrollLeft", this, OnScrollLeft);
	jpog::ListenToPushButton(m_oScrollRightListener, *m_pGUIDialog, "ScrollRight", this, OnScrollRight);
	if (m_bChoosingDino)
	{
		m_apButtons[s_iCurHighlight]->RequestFocus();
		SetButtons(AGUICommands::COMMAND_SELECT);
	}
	else
	{
		m_pTypeList->RequestFocus();
		SetButtons(AGUICommands::COMMAND_NONE);
	}
	jpog::ListenToPushButton(m_oMoreListener, *m_pGUIDialog, "More", this, OnMoreAction);
	m_oRowListener.Connect(m_pTypeList->GetItemChangeEmitter(), this, OnRowChange, 0);
	for (int i = 0; i < VIEW_COUNT; ++i)
		m_aSelectListeners[i].Connect(static_cast<PGUIButton*>(m_apViews[i])->GetActionEmitter(), this, OnDinoSelect,
		                              0);
	return true;
}

bool ADinopediaSpeciesListDialog::OnDeactivate()
{
	UnloadNotes();
	m_oScrollLeftListener.Disconnect();
	m_oScrollRightListener.Disconnect();
	for (auto& listener : m_aSelectListeners)
		listener.Disconnect();
	m_oMoreListener.Disconnect();
	m_oRowListener.Disconnect();
	return true;
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaSpeciesListDialog::GetType() const
{
	return DINOPEDIA_LIST;
}

const TClass& ADinopediaSpeciesListDialog::GetNextDialog() const
{
	return ADinopediaDialog::GetNextDialog();
}

void ADinopediaSpeciesListDialog::HandleUp()
{
	m_bChoosingDino = false;
	SetButtons(AGUICommands::COMMAND_NONE);
}

void ADinopediaSpeciesListDialog::HandleDown()
{
	if (m_bChoosingDino)
		return;
	jpog::SpeciesList::ChooseFirst();
	m_bChoosingDino = true;
	SetButtons(AGUICommands::COMMAND_NONE);
	UpdateDinos(false);
}

void ADinopediaSpeciesListDialog::HandleLeft()
{
	if (!m_bChoosingDino)
	{
		if (s_iCurType <= 0)
			return jpog::SpeciesList::PlayEndSound();
		--s_iCurType;
		jpog::SpeciesList::ChooseFirst();
		return UpdateDinos(false);
	}
	if (s_iCurPos > 0)
	{
		jpog::SpeciesList::Choose(s_iCurPos - 1);
		if (s_iCurHighlight > 0)
			--s_iCurHighlight;
		UpdateDinos(true);
	}
	else
		jpog::SpeciesList::PlayEndSound();
	if (s_iCurPos == 0)
		m_pScrollLeft->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pScrollRight->SetState(TGUIWidget::STATE_VISIBLE, true);
}

void ADinopediaSpeciesListDialog::HandleRight()
{
	if (!m_bChoosingDino)
	{
		if (s_iCurType >= TYPE_COUNT - 1)
			return jpog::SpeciesList::PlayEndSound();
		++s_iCurType;
		jpog::SpeciesList::ChooseFirst();
		return UpdateDinos(false);
	}
	if (!jpog::SpeciesList::IsLast())
	{
		jpog::SpeciesList::Choose(s_iCurPos + 1);
		if (s_iCurHighlight < VIEW_COUNT - 1)
			++s_iCurHighlight;
		UpdateDinos(false);
	}
	else
		jpog::SpeciesList::PlayEndSound();
	m_pScrollLeft->SetState(TGUIWidget::STATE_VISIBLE, true);
	if (jpog::SpeciesList::IsLast())
		m_pScrollRight->SetState(TGUIWidget::STATE_VISIBLE, false);
}

Toshi::TGUITextureSection* TSTDCALL ADinopediaSpeciesListDialog::GetCurrentTexture()
{
	return s_aDinoTextures[s_iCurNotes];
}

const ADinopediaSpeciesListDialog::ADinoNotes& TSTDCALL ADinopediaSpeciesListDialog::GetCurrentNotes()
{
	return s_aDinoNotes[s_iCurNotes];
}

void TSTDCALL ADinopediaSpeciesListDialog::SetCurrentNotes(int index)
{
	s_iCurNotes = index;
}

void TSTDCALL ADinopediaSpeciesListDialog::LoadNotes()
{
	if (s_iLoadCount++ == 0)
		LoadDinoNotes(NOTES_FILE);
}

// The original does nothing here: it keeps the notes, in the language they were loaded in, until the program ends, when
// the pools that own the texts may be gone already.
void TSTDCALL ADinopediaSpeciesListDialog::UnloadNotes()
{
	if (s_iLoadCount == 0 || --s_iLoadCount > 0)
		return;
	for (int i = 0; i < SPECIES_COUNT; ++i)
	{
		s_aDinoNotes[i] = ADinoNotes();
		s_aDinoTextures[i] = nullptr;
	}
}

int TSTDCALL ADinopediaSpeciesListDialog::LoadDinoNotes(const char* file)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(Toshi::TCString(file), properties))
		return 0;
	int index = 0;
	// The original doesn't check that there is room for all.
	for (auto it = properties.Begin(); it != properties.End() && index < SPECIES_COUNT; ++it, ++index)
	{
		if (it->GetName().GetName() != Name("DinoNotes"))
			continue;
		const PProperties& block = *it->GetValue()->GetProperties();
		ADinoNotes& notes = s_aDinoNotes[index];
		Toshi::TCString species = it->GetName().GetSubName().GetCString();
		const Toshi::TCString meaning = Toshi::TCString("Dinopedia_Meaning") + species;
		species.MakeLower();
		s_aDinoTextures[index] = jpog::FindTextureSection(Name((Toshi::TCString("Dinopedia_") + species).GetString(0)));
		notes.type = Name((Toshi::TCString("Unit_") + species).GetString(0));
		notes.meaning = TSystem::GetLocale()->Get(meaning.GetString(0));
		ReadNumber(block, "popularity", notes.cPopularity);
		ReadNumber(block, "length", notes.cLength);
		ReadText(block, "era", notes.era);
		ReadText(block, "diet", notes.diet);
		ReadText(block, "digs1", notes.digs1);
		ReadText(block, "digs2", notes.digs2);
		ReadText(block, "rarity", notes.rarity);
		ReadText(block, "prey", notes.prey);
		ReadText(block, "security", notes.security);
		ReadText(block, "facts", notes.facts);
	}
	return properties.GetPropertyCount();
}

void ADinopediaSpeciesListDialog::UpdateDinos(bool)
{
	const int (&species)[MAX_TYPE_SPECIES] = s_aDinoTypes[s_iCurType];
	const int current = species[s_iCurPos];
	const ADinoNotes& notes = s_aDinoNotes[current];
	const Toshi::TCString& type = notes.type.GetCString();
	const Toshi::TCString name = type.Mid(UNIT_PREFIX_LENGTH, type.Length() - UNIT_PREFIX_LENGTH);
	m_pPicture->SetParameter(0, s_aDinoTextures[current]);
	m_pDigs1->SetParameter(0, notes.digs1);
	const bool hasSecondDig = !notes.digs2.GetLocalisedString().IsEmpty();
	if (hasSecondDig)
		m_pDigs2->SetParameter(0, notes.digs2);
	m_pDigs2->SetState(TGUIWidget::STATE_VISIBLE, hasSecondDig);
	m_pName->SetParameter(0, TSystem::GetLocale()->Get(notes.type));
	if (AParkManager::GetParkManager())
	{
		ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
		const ADinoInfo& info = *dinos.GetDinoInfo(dinos.FindDinosaur(Name(name.GetString(0))));
		m_pPopulation->SetParameter(0, Format("%d", info.GetPopulation()));
		m_pDNA->SetParameter(0, Format("%d %%", info.GetDNALevel()));
	}
	const int first = s_iCurPos - s_iCurHighlight;
	for (int i = 0; i < VIEW_COUNT; ++i)
	{
		const int shown = species[first + i];
		m_apViews[i]->SetState(TGUIWidget::STATE_VISIBLE, shown != -1);
		if (shown != -1)
			m_apViews[i]->SetParameter(0, s_aDinoTextures[shown]);
	}
}

bool TSTDCALL ADinopediaSpeciesListDialog::OnScrollLeft(ADinopediaSpeciesListDialog* dialog, PGUIPushButton*,
                                                        Toshi::TGUIActionEvent*)
{
	dialog->m_bChoosingDino = true;
	dialog->HandleLeft();
	jpog::SpeciesList::SelectPanel(*dialog);
	return true;
}

bool TSTDCALL ADinopediaSpeciesListDialog::OnScrollRight(ADinopediaSpeciesListDialog* dialog, PGUIPushButton*,
                                                         Toshi::TGUIActionEvent*)
{
	dialog->m_bChoosingDino = true;
	dialog->HandleRight();
	jpog::SpeciesList::SelectPanel(*dialog);
	return true;
}

bool TSTDCALL ADinopediaSpeciesListDialog::OnDinoSelect(ADinopediaSpeciesListDialog* dialog, PGUIButton* button,
                                                        Toshi::TGUIActionEvent*)
{
	int view = -1;
	for (int i = 0; i < VIEW_COUNT && view == -1; ++i)
	{
		if (dialog->m_apViews[i] == button)
			view = i;
	}
	if (view == -1) // the original looks for the widget before the first
		return true;
	dialog->m_apButtons[view]->RequestFocus();
	while (s_iCurHighlight < view)
		OnScrollRight(dialog, nullptr, nullptr);
	while (s_iCurHighlight > view)
		OnScrollLeft(dialog, nullptr, nullptr);
	return true;
}

bool TSTDCALL ADinopediaSpeciesListDialog::OnMoreAction(ADinopediaSpeciesListDialog* dialog, PGUIPushButton*,
                                                        Toshi::TGUIActionEvent*)
{
	jpog::GetRootStateController().TransferControl(new ADinopediaState(&dialog->GetNextDialog()));
	return true;
}

// The pictures go one kind further or back, also if the player chose a row further away, as in the original.
bool TSTDCALL ADinopediaSpeciesListDialog::OnRowChange(ADinopediaSpeciesListDialog* dialog, PGUIListBox*,
                                                       Toshi::PGUIItemChangeEvent* event)
{
	dialog->m_bChoosingDino = false;
	jpog::SpeciesList::ChooseFirst();
	jpog::SpeciesList::SelectPanel(*dialog);
	for (int i = 1; i < VIEW_COUNT; ++i)
		dialog->m_apPanels[i]->SetState(TGUIWidget::STATE_FOCUSED, false);
	dialog->m_pScrollLeft->SetState(TGUIWidget::STATE_VISIBLE, false);
	dialog->m_pScrollRight->SetState(TGUIWidget::STATE_VISIBLE, true);
	const int slot = static_cast<TypeItem*>(event->m_pItem)->m_iType;
	if (slot > s_iCurSlot)
		dialog->HandleRight();
	else if (slot < s_iCurSlot)
		dialog->HandleLeft();
	s_iCurSlot = slot;
	return true;
}

ADinopediaSpeciesDialog::ADinopediaSpeciesDialog() : ADinopediaDialog("ADinopediaSpeciesDialog")
{
}

ADinopediaSpeciesDialog::~ADinopediaSpeciesDialog() = default;

bool ADinopediaSpeciesDialog::OnActivate()
{
	ADinopediaSpeciesListDialog::LoadNotes();
	Toshi::TLocale* locale = TSystem::GetLocale();
	const ADinopediaSpeciesListDialog::ADinoNotes& notes = ADinopediaSpeciesListDialog::GetCurrentNotes();
	m_pGUIDialog->FindNamedChild("Heading")->SetParameter(0, locale->Get(notes.type));
	for (int stars = 5; stars >= 2; --stars)
		jpog::FindNumberedChild(*m_pGUIDialog, "Pop%i", stars)
		    ->SetState(TGUIWidget::STATE_VISIBLE, notes.cPopularity >= stars);
	m_pGUIDialog->FindNamedChild("Length")->SetParameter(
	    0, ALocale::FormatDistanceLong(static_cast<float>(notes.cLength)));
	m_pGUIDialog->FindNamedChild("Era")->SetParameter(0, notes.era);
	m_pGUIDialog->FindNamedChild("Diet")->SetParameter(0, notes.diet);
	m_pGUIDialog->FindNamedChild("Prey")->SetParameter(0, notes.prey);
	m_pGUIDialog->FindNamedChild("Security")->SetParameter(0, notes.security);
	m_pGUIDialog->FindNamedChild("Facts")->SetParameter(0, notes.facts);
	m_pPicture = m_pGUIDialog->FindNamedChild("Icon1");
	m_pPicture->SetParameter(0, ADinopediaSpeciesListDialog::GetCurrentTexture());
	const bool isCarnivore = notes.diet == locale->Get("Dinopedia_Carnivore");
	m_pGUIDialog->FindNamedChild("PreyTitle")
	    ->SetParameter(0, locale->Get(isCarnivore ? "Dinopedia_Prey" : "Dinopedia_Friends"));
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
	return true;
}

bool ADinopediaSpeciesDialog::OnDeactivate()
{
	ADinopediaSpeciesListDialog::UnloadNotes();
	return true;
}

bool ADinopediaSpeciesDialog::OnUpdate(float)
{
	return true;
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaSpeciesDialog::GetType() const
{
	return DINOPEDIA_PICTURE;
}

ADinopediaSizeDialog::ADinopediaSizeDialog() : ADinopediaDialog("ADinopediaSizeDialog")
{
}

ADinopediaSizeDialog::~ADinopediaSizeDialog() = default;

bool ADinopediaSizeDialog::OnActivate()
{
	m_pGUIDialog->FindNamedChild("DinoSizeIcon")->SetState(TGUIWidget::STATE_VISIBLE, false);
	return ADinopediaDialog::OnActivate();
}

bool ADinopediaSizeDialog::OnDeactivate()
{
	return ADinopediaDialog::OnDeactivate();
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaSizeDialog::GetType() const
{
	return DINOPEDIA_PICTURE;
}

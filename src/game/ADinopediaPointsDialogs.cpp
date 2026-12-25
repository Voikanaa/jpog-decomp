#include "game/ADinopediaPointsDialogs.h"

#include "game/WidgetText.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADinopediaPointsDialog, ADinopediaDialog)
JPOG_DEFINE_CLASS(ADinopediaVisionDialog, ADinopediaPointsDialog)

ADinopediaPointsDialog::ADinopediaPointsDialog() : ADinopediaDialog("ADinopediaPointsDialog")
{
}

ADinopediaPointsDialog::ADinopediaPointsDialog(const char* name) : ADinopediaDialog(name)
{
}

ADinopediaPointsDialog::~ADinopediaPointsDialog() = default;

bool ADinopediaPointsDialog::OnActivate()
{
	m_pHeading = m_pGUIDialog->FindNamedChild("Heading");
	m_pIntroText = m_pGUIDialog->FindNamedChild("IntroText");
	for (int i = 0; i < POINT_COUNT; ++i)
	{
		m_apPoints[i] = jpog::FindNumberedChild(*m_pGUIDialog, "Point%i", i + 1);
		m_apPointTexts[i] = jpog::FindNumberedChild(*m_pGUIDialog, "Point%iText", i + 1);
	}
	UpdatePage();
	return true;
}

bool ADinopediaPointsDialog::OnDeactivate()
{
	return true;
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaPointsDialog::GetType() const
{
	return DINOPEDIA_OTHER;
}

void ADinopediaPointsDialog::UpdatePage()
{
	m_pIntroText->SetState(TGUIWidget::STATE_VISIBLE, true);
	for (TGUIWidget* point : m_apPoints)
		point->SetState(TGUIWidget::STATE_VISIBLE, true);
	for (TGUIWidget* text : m_apPointTexts)
		text->SetState(TGUIWidget::STATE_VISIBLE, true);
}

ADinopediaVisionDialog::ADinopediaVisionDialog() = default;

ADinopediaVisionDialog::~ADinopediaVisionDialog() = default;

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaVisionDialog::GetType() const
{
	return DINOPEDIA_PICTURE;
}

void ADinopediaVisionDialog::UpdatePage()
{
	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	m_pHeading->SetParameter(0, locale->Get("Dinopedia_VisionH"));
	m_pIntroText->SetParameter(0, locale->Get("Dinopedia_VisionDesc"));
	const char* const texts[POINT_COUNT] = {"Dinopedia_Vision1", "Dinopedia_Vision2", "Dinopedia_Vision3",
	                                        "Dinopedia_Vision4"};
	for (int i = 0; i < POINT_COUNT; ++i)
		m_apPointTexts[i]->SetParameter(0, locale->Get(texts[i]));
}

#include "game/AHeadOfficePerformanceDialog.h"

#include "game/AHeadOfficePerformanceData.h"
#include "game/ALocale.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AdvisorFace.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AHeadOfficePerformanceDialog, AFullScreenDialog)

namespace
{

constexpr int TEXT_QUARTER = 0x2062;
constexpr int EVENT_REPORT_READ = 0x93;

} // namespace

AHeadOfficePerformanceDialog::AHeadOfficePerformanceDialog() : AFullScreenDialog("AHeadOfficePerformanceDialog")
{
	SetBackgroundPicture("Data/Matlibs/bkg_boardrm.tml");
	m_pSummary = m_pGUIDialog->FindNamedChild("ReportSummary");
	m_pDateName = m_pGUIDialog->FindNamedChild("ReportDateName");
	m_pPagePanel = m_pGUIDialog->FindNamedChild("PagePanel");
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
}

AHeadOfficePerformanceDialog::~AHeadOfficePerformanceDialog()
{
	m_pSummary->SetParameter(0, Toshi::TLString());
	m_pDateName->SetParameter(0, Toshi::TLString());
}

bool AHeadOfficePerformanceDialog::OnActivate()
{
	const auto face = AParkManager::GetParkInfo()->GetHeadOfficePerformanceData()->GetCurrentFaceType();
	jpog::SetAdvisorFace(*m_pGUIDialog,
	                     face == AHeadOfficePerformanceData::FACE_HAMMOND ? "facebuttonHammond" : "facebuttonLudlow");
	UpdateVoiceChoice();
	const bool result = AFullScreenDialog::OnActivate();
	m_oFocusListener.Connect(m_pGUIDialog->GetScreen()->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	SetPanel(0);
	if (m_iQuarter == -1)
		m_iQuarter = 0;
	RefreshReport();
	AParkEventSystem::GetParkEventSystem()->AddEvent(EVENT_REPORT_READ, false, 0, 0.0f);
	return result;
}

bool AHeadOfficePerformanceDialog::OnDeactivate()
{
	m_oFocusListener.Disconnect();
	return AFullScreenDialog::OnDeactivate();
}

bool AHeadOfficePerformanceDialog::OnUpdate(float deltaTime)
{
	const int quarter = AParkManager::GetParkStats()->GetCurrentQuartersCount();
	if (quarter != m_iQuarter)
	{
		m_iQuarter = quarter;
		RefreshReport();
	}
	return AGameDialog::OnUpdate(deltaTime);
}

void AHeadOfficePerformanceDialog::RefreshReport()
{
	m_pDateName->SetParameter(0, ALocale::FormatTags(TEXT_QUARTER, PPropertyValue(m_iQuarter)));
	UpdateSummaryType();
	AGameDialog::UpdateFields();
}

void AHeadOfficePerformanceDialog::UpdateFields()
{
}

void AHeadOfficePerformanceDialog::UpdateSummaryType()
{
	m_pSummary->SetParameter(0, AParkManager::GetParkInfo()->GetHeadOfficePerformanceData()->GetCurrentMessage());
}

void AHeadOfficePerformanceDialog::SetPanel(int)
{
}

bool TSTDCALL AHeadOfficePerformanceDialog::OnFocusChange(AHeadOfficePerformanceDialog*, Toshi::TGUIScreen*,
                                                          Toshi::TGUIFocusChangeEvent*)
{
	return true;
}

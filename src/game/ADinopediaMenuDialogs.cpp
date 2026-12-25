#include "game/ADinopediaMenuDialogs.h"

#include "game/ADinopediaPointsDialogs.h"
#include "game/ADinopediaPopularityDialog.h"
#include "game/ADinopediaSpeciesDialogs.h"
#include "game/ADinopediaState.h"
#include "game/ADinopediaTextDialogs.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "game/PushButtonListener.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <initializer_list>

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADinopediaMainDialog, ADinopediaDialog)
JPOG_DEFINE_CLASS(ADinopediaBasicsDialog, ADinopediaDialog)
JPOG_DEFINE_CLASS(ADinopediaManagementDialog, ADinopediaDialog)

namespace
{

std::unique_ptr<const TClass*[]> MakeList(std::initializer_list<const TClass*> dialogs)
{
	auto list = std::make_unique<const TClass*[]>(dialogs.size());
	std::copy(dialogs.begin(), dialogs.end(), list.get());
	return list;
}

bool ShowNext(const ADinopediaDialog& dialog)
{
	jpog::GetRootStateController().TransferControl(new ADinopediaState(&dialog.GetNextDialog()));
	return true;
}

} // namespace

ADinopediaMainDialog::ADinopediaMainDialog() : ADinopediaDialog("ADinopediaDialog")
{
	m_iNumDialogs = 4;
	m_apDialogs = MakeList({&ADinopediaBasicsDialog::m_sClass, &ADinopediaSpeciesListDialog::m_sClass,
	                        &ADinopediaDiseasesDialog::m_sClass, &ADinopediaManagementDialog::m_sClass});
}

ADinopediaMainDialog::~ADinopediaMainDialog() = default;

bool ADinopediaMainDialog::OnActivate()
{
	jpog::ListenToPushButton(m_oBasicsListener, *m_pGUIDialog, "Basics", this, OnBasicsAction);
	jpog::ListenToPushButton(m_oSpeciesListener, *m_pGUIDialog, "Species", this, OnSpeciesAction);
	jpog::ListenToPushButton(m_oDiseaseListener, *m_pGUIDialog, "Diseases", this, OnDiseaseAction);
	jpog::ListenToPushButton(m_oManagementListener, *m_pGUIDialog, "Management", this, OnManagementAction);
	return ADinopediaDialog::OnActivate();
}

bool ADinopediaMainDialog::OnDeactivate()
{
	m_oBasicsListener.Disconnect();
	m_oSpeciesListener.Disconnect();
	m_oDiseaseListener.Disconnect();
	m_oManagementListener.Disconnect();
	return ADinopediaDialog::OnDeactivate();
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaMainDialog::GetType() const
{
	return DINOPEDIA_MAIN;
}

bool TSTDCALL ADinopediaMainDialog::OnBasicsAction(ADinopediaMainDialog* dialog, PGUIPushButton*,
                                                   Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 0;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaMainDialog::OnSpeciesAction(ADinopediaMainDialog* dialog, PGUIPushButton*,
                                                    Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 1;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaMainDialog::OnDiseaseAction(ADinopediaMainDialog* dialog, PGUIPushButton*,
                                                    Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 2;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaMainDialog::OnManagementAction(ADinopediaMainDialog* dialog, PGUIPushButton*,
                                                       Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 3;
	return ShowNext(*dialog);
}

ADinopediaBasicsDialog::ADinopediaBasicsDialog() : ADinopediaDialog("ADinopediaBasicsDialog")
{
	m_iNumDialogs = 6;
	m_apDialogs = MakeList({&ADinopediaPopularityDialog::m_sClass, &ADinopediaErasDialog::m_sClass,
	                        &ADinopediaSizeDialog::m_sClass, &ADinopediaDietDialog::m_sClass,
	                        &ADinopediaDNADialog::m_sClass, &ADinopediaCompanionsDialog::m_sClass});
}

ADinopediaBasicsDialog::~ADinopediaBasicsDialog() = default;

bool ADinopediaBasicsDialog::OnActivate()
{
	jpog::ListenToPushButton(m_oPopularityListener, *m_pGUIDialog, "Popularity", this, OnPopularityAction);
	jpog::ListenToPushButton(m_oErasListener, *m_pGUIDialog, "Eras", this, OnErasAction);
	jpog::ListenToPushButton(m_oSizeListener, *m_pGUIDialog, "Size", this, OnSizeAction);
	jpog::ListenToPushButton(m_oDietListener, *m_pGUIDialog, "Diet", this, OnDietAction);
	jpog::ListenToPushButton(m_oDNAListener, *m_pGUIDialog, "DNA", this, OnDNAAction);
	jpog::ListenToPushButton(m_oCompanionsListener, *m_pGUIDialog, "Companions", this, OnCompanionsAction);
	return ADinopediaDialog::OnActivate();
}

bool ADinopediaBasicsDialog::OnDeactivate()
{
	m_oPopularityListener.Disconnect();
	m_oErasListener.Disconnect();
	m_oSizeListener.Disconnect();
	m_oDietListener.Disconnect();
	m_oDNAListener.Disconnect();
	m_oCompanionsListener.Disconnect();
	return ADinopediaDialog::OnDeactivate();
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaBasicsDialog::GetType() const
{
	return DINOPEDIA_MENU;
}

bool TSTDCALL ADinopediaBasicsDialog::OnPopularityAction(ADinopediaBasicsDialog* dialog, PGUIPushButton*,
                                                         Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 0;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaBasicsDialog::OnErasAction(ADinopediaBasicsDialog* dialog, PGUIPushButton*,
                                                   Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 1;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaBasicsDialog::OnSizeAction(ADinopediaBasicsDialog* dialog, PGUIPushButton*,
                                                   Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 2;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaBasicsDialog::OnDietAction(ADinopediaBasicsDialog* dialog, PGUIPushButton*,
                                                   Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 3;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaBasicsDialog::OnDNAAction(ADinopediaBasicsDialog* dialog, PGUIPushButton*,
                                                  Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 4;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaBasicsDialog::OnCompanionsAction(ADinopediaBasicsDialog* dialog, PGUIPushButton*,
                                                         Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 5;
	return ShowNext(*dialog);
}

ADinopediaManagementDialog::ADinopediaManagementDialog() : ADinopediaDialog("ADinopediaManagementDialog")
{
	m_iNumDialogs = 5;
	m_apDialogs = MakeList({&ADinopediaVisionDialog::m_sClass, &ADinopediaVisitorDialog::m_sClass,
	                        &ADinopediaExperienceDialog::m_sClass, &ADinopediaEnvironmentDialog::m_sClass,
	                        &ADinopediaSecurityMeasuresDialog::m_sClass});
}

ADinopediaManagementDialog::~ADinopediaManagementDialog() = default;

bool ADinopediaManagementDialog::OnActivate()
{
	jpog::ListenToPushButton(m_oVisionListener, *m_pGUIDialog, "Vision", this, OnVisionAction);
	jpog::ListenToPushButton(m_oVisitorListener, *m_pGUIDialog, "Visitor", this, OnVisitorAction);
	jpog::ListenToPushButton(m_oExperienceListener, *m_pGUIDialog, "Experience", this, OnExperienceAction);
	jpog::ListenToPushButton(m_oEnvironmentListener, *m_pGUIDialog, "Environment", this, OnEnvironmentAction);
	jpog::ListenToPushButton(m_oSecurityListener, *m_pGUIDialog, "Security", this, OnSecurityAction);
	return ADinopediaDialog::OnActivate();
}

bool ADinopediaManagementDialog::OnDeactivate()
{
	m_oVisionListener.Disconnect();
	m_oVisitorListener.Disconnect();
	m_oExperienceListener.Disconnect();
	m_oEnvironmentListener.Disconnect();
	m_oSecurityListener.Disconnect();
	return ADinopediaDialog::OnDeactivate();
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaManagementDialog::GetType() const
{
	return DINOPEDIA_MENU;
}

bool TSTDCALL ADinopediaManagementDialog::OnVisionAction(ADinopediaManagementDialog* dialog, PGUIPushButton*,
                                                         Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 0;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaManagementDialog::OnVisitorAction(ADinopediaManagementDialog* dialog, PGUIPushButton*,
                                                          Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 1;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaManagementDialog::OnExperienceAction(ADinopediaManagementDialog* dialog, PGUIPushButton*,
                                                             Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 2;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaManagementDialog::OnEnvironmentAction(ADinopediaManagementDialog* dialog, PGUIPushButton*,
                                                              Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 3;
	return ShowNext(*dialog);
}

bool TSTDCALL ADinopediaManagementDialog::OnSecurityAction(ADinopediaManagementDialog* dialog, PGUIPushButton*,
                                                           Toshi::TGUIActionEvent*)
{
	dialog->m_iCurDialog = 4;
	return ShowNext(*dialog);
}

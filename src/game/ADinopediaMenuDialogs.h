#pragma once

#include "game/ADinopediaDialog.h"
#include "game/PushButtonListener.h"

// The pages of the Dinopedia (SimJP.exe) with a button for each of those that they lead to.

// The first page.
class ADinopediaMainDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaMainDialog();
	~ADinopediaMainDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	DINOPEDIA_TYPE GetType() const override;

	static bool TSTDCALL OnBasicsAction(ADinopediaMainDialog* dialog, PGUIPushButton* button,
	                                    Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnSpeciesAction(ADinopediaMainDialog* dialog, PGUIPushButton* button,
	                                     Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnDiseaseAction(ADinopediaMainDialog* dialog, PGUIPushButton* button,
	                                     Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnManagementAction(ADinopediaMainDialog* dialog, PGUIPushButton* button,
	                                        Toshi::TGUIActionEvent* event);

private:
	jpog::PushButtonListener<ADinopediaMainDialog> m_oBasicsListener;
	jpog::PushButtonListener<ADinopediaMainDialog> m_oSpeciesListener;
	jpog::PushButtonListener<ADinopediaMainDialog> m_oDiseaseListener;
	jpog::PushButtonListener<ADinopediaMainDialog> m_oManagementListener;
};

// About dinosaurs.
class ADinopediaBasicsDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaBasicsDialog();
	~ADinopediaBasicsDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	DINOPEDIA_TYPE GetType() const override;

	static bool TSTDCALL OnPopularityAction(ADinopediaBasicsDialog* dialog, PGUIPushButton* button,
	                                        Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnErasAction(ADinopediaBasicsDialog* dialog, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnSizeAction(ADinopediaBasicsDialog* dialog, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnDietAction(ADinopediaBasicsDialog* dialog, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnDNAAction(ADinopediaBasicsDialog* dialog, PGUIPushButton* button,
	                                 Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnCompanionsAction(ADinopediaBasicsDialog* dialog, PGUIPushButton* button,
	                                        Toshi::TGUIActionEvent* event);

private:
	jpog::PushButtonListener<ADinopediaBasicsDialog> m_oPopularityListener;
	jpog::PushButtonListener<ADinopediaBasicsDialog> m_oErasListener;
	jpog::PushButtonListener<ADinopediaBasicsDialog> m_oSizeListener;
	jpog::PushButtonListener<ADinopediaBasicsDialog> m_oDietListener;
	jpog::PushButtonListener<ADinopediaBasicsDialog> m_oDNAListener;
	jpog::PushButtonListener<ADinopediaBasicsDialog> m_oCompanionsListener;
};

// About running a park.
class ADinopediaManagementDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaManagementDialog();
	~ADinopediaManagementDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	DINOPEDIA_TYPE GetType() const override;

	static bool TSTDCALL OnVisionAction(ADinopediaManagementDialog* dialog, PGUIPushButton* button,
	                                    Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnVisitorAction(ADinopediaManagementDialog* dialog, PGUIPushButton* button,
	                                     Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnExperienceAction(ADinopediaManagementDialog* dialog, PGUIPushButton* button,
	                                        Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnEnvironmentAction(ADinopediaManagementDialog* dialog, PGUIPushButton* button,
	                                         Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnSecurityAction(ADinopediaManagementDialog* dialog, PGUIPushButton* button,
	                                      Toshi::TGUIActionEvent* event);

private:
	jpog::PushButtonListener<ADinopediaManagementDialog> m_oVisionListener;
	jpog::PushButtonListener<ADinopediaManagementDialog> m_oVisitorListener;
	jpog::PushButtonListener<ADinopediaManagementDialog> m_oExperienceListener;
	jpog::PushButtonListener<ADinopediaManagementDialog> m_oEnvironmentListener;
	jpog::PushButtonListener<ADinopediaManagementDialog> m_oSecurityListener;
};

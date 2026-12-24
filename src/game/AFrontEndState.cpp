#include "game/AFrontEndState.h"

#include "game/AApplication.h"
#include "game/AGUISystem.h"
#include "game/ARootTask.h"
#include "pguicore/PGUIDialog.h"

using namespace Toshi;

TClass AFrontEndState::m_sClass("AFrontEndState", &ARootState::m_sClass, nullptr, nullptr, nullptr, nullptr, 0x10000);
TClass AFrontEndDialogState::m_sClass("AFrontEndDialogState", &AFrontEndState::m_sClass, nullptr, nullptr, nullptr,
                                      nullptr, 0x10000);

int AFrontEndState::sm_iFERefCount;

TClass& AFrontEndState::GetClass() const
{
	return m_sClass;
}

void AFrontEndState::OnInsertion()
{
	ARootState::OnInsertion();
	if (sm_iFERefCount++ == 0)
		g_oTheApp.GetRootTask()->LoadFrontEndController();
}

void AFrontEndState::OnRemoval()
{
	if (--sm_iFERefCount == 0)
		g_oTheApp.GetRootTask()->UnloadFrontEndController();
	ARootState::OnRemoval();
}

AFrontEndDialogState::AFrontEndDialogState(const char* dialog)
    : m_pDialog(AGUISystem::GetGUISystem()->GetSkuDialog(dialog))
{
}

TClass& AFrontEndDialogState::GetClass() const
{
	return m_sClass;
}

void AFrontEndDialogState::OnInsertion()
{
	AFrontEndState::OnInsertion();
	m_pDialog->Layout(-1, -1);
	m_pDialog->Pack();
	AGUISystem::GetGUISystem()->AddDialog(m_pDialog);
}

void AFrontEndDialogState::OnRemoval()
{
	AGUISystem::GetGUISystem()->RemoveDialog(m_pDialog);
	AFrontEndState::OnRemoval();
}

void AFrontEndDialogState::OnActivate()
{
	ARootState::OnActivate();
	m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	m_pDialog->RequestFocus();
}

void AFrontEndDialogState::OnDeactivate()
{
	m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, 0u);
	ARootState::OnDeactivate();
}

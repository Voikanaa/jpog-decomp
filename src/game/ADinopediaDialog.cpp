#include "game/ADinopediaDialog.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADinopediaDialog, AFullScreenDialog)

ADinopediaDialog::ADinopediaDialog() : ADinopediaDialog("ADinopediaDialog")
{
}

ADinopediaDialog::ADinopediaDialog(const char* name) : AFullScreenDialog(name)
{
	SetLocation(AGUISystem::DIALOG_SCREEN);
}

ADinopediaDialog::~ADinopediaDialog() = default;

bool ADinopediaDialog::OnActivate()
{
	m_iCurDialog = 0;
	return AFullScreenDialog::OnActivate();
}

bool ADinopediaDialog::OnDeactivate()
{
	return AFullScreenDialog::OnDeactivate();
}

bool ADinopediaDialog::OnUpdate(float deltaTime)
{
	return AFullScreenDialog::OnUpdate(deltaTime);
}

ADinopediaDialog::DINOPEDIA_TYPE ADinopediaDialog::GetType() const
{
	return DINOPEDIA_OTHER;
}

const TClass& ADinopediaDialog::GetNextDialog() const
{
	if (m_iNumDialogs <= 0 || m_iCurDialog == -1)
		return m_sClass;
	return *m_apDialogs[m_iCurDialog];
}

void ADinopediaDialog::Reset()
{
	m_iCurDialog = 0;
}

void ADinopediaDialog::HandleUp()
{
	m_iCurDialog = (m_iCurDialog == 0 ? m_iNumDialogs : m_iCurDialog) - 1;
}

void ADinopediaDialog::HandleDown()
{
	m_iCurDialog = m_iCurDialog == m_iNumDialogs - 1 ? 0 : m_iCurDialog + 1;
}

void ADinopediaDialog::HandleLeft()
{
}

void ADinopediaDialog::HandleRight()
{
}

void ADinopediaDialog::NextPage()
{
	UpdatePage();
}

void ADinopediaDialog::PrevPage()
{
	UpdatePage();
}

void ADinopediaDialog::UpdatePage()
{
}

void ADinopediaDialog::SetCurDialog(int index)
{
	m_iCurDialog = index;
}

int ADinopediaDialog::GetNumDialogs() const
{
	return m_iNumDialogs;
}

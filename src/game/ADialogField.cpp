#include "game/ADialogField.h"

#include "game/StateLink.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <cstring>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;

JPOG_DEFINE_ABSTRACT_CLASS(ADialogField, TObject)

ADialogField::ADialogField() : m_pTransform(nullptr), m_pDialog(nullptr)
{
}

ADialogField::ADialogField(const char* name, ParamTransformFunction transform)
    : m_pTransform(transform), m_pDialog(nullptr)
{
	SetName(name);
}

ADialogField::~ADialogField() = default;

void ADialogField::SetName(const char* name)
{
	Toshi::TCStringPool& pool = *Toshi::TSystem::GetCStringPool();
	m_sGUIName = pool.Get(name);
	if (const char* end = std::strchr(name, '#'))
	{
		Toshi::TCString varName;
		varName.Copy(name, static_cast<int>(end - name));
		m_sVarName = pool.Get(varName);
	}
	else
	{
		m_sVarName = m_sGUIName;
	}
}

bool ADialogField::Deserialise(const char* name, const PProperties* properties)
{
	SetName(name);
	const PPropertyValue* transform = properties->GetOptionalProperty(
	    Toshi::TSystem::GetCStringPool()->Get("transform"), PPropertyValue::TYPE_TPCSTRING);
	if (transform)
	{
		if (const auto function = jpog::GetDialogFieldManager()->FindParamTransformFunction(transform->GetTPCString()))
			m_pTransform = function;
	}
	return true;
}

void ADialogField::Connect(AGameDialog* dialog)
{
	m_pDialog = dialog;
}

void ADialogField::Update(AUnit*)
{
}

void ADialogField::Update(const PPropertyValue& value, bool canDecrease, bool canIncrease)
{
	if (!m_pTransform)
	{
		UpdateImpl(value, canDecrease, canIncrease);
		return;
	}
	PPropertyValue transformed;
	m_pTransform(value, transformed);
	UpdateImpl(transformed, canDecrease, canIncrease);
}

AGameDialog* ADialogField::GetDialog() const
{
	return m_pDialog;
}

TPCString ADialogField::GetGUIName() const
{
	return m_sGUIName;
}

TPCString ADialogField::GetVarName() const
{
	return m_sVarName;
}

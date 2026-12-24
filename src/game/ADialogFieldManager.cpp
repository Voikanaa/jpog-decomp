#include "game/ADialogFieldManager.h"

#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;

JPOG_DEFINE_CLASS(ADialogFieldManager, TObject)

namespace
{

void SetText(PPropertyValue& value, int id)
{
	value = Toshi::TSystem::GetLocale()->Get(id);
}

} // namespace

ADialogFieldManager::ADialogFieldManager() : m_oFunctions(10)
{
	Toshi::TCStringPool* pool = Toshi::TSystem::GetCStringPool();
	AddParamTransformFunction(pool->Get("TranslateScale100"), TranslateScale100);
	AddParamTransformFunction(pool->Get("TranslateDurationDescription"), TranslateDurationDescription);
	AddParamTransformFunction(pool->Get("TranslateFrequencyDescription"), TranslateFrequencyDescription);
}

ADialogFieldManager::~ADialogFieldManager() = default;

void ADialogFieldManager::AddParamTransformFunction(const TPCString& name, ParamTransformFunction function)
{
	if (m_oFunctions.FindFirst(name) == -1)
		m_oFunctions.Insert(name, function);
}

ADialogFieldManager::ParamTransformFunction ADialogFieldManager::FindParamTransformFunction(const TPCString& name)
{
	const int index = m_oFunctions.FindFirst(name);
	return index == -1 ? nullptr : m_oFunctions[index].second;
}

void TSTDCALL ADialogFieldManager::TranslateNegate(const PPropertyValue& from, PPropertyValue& to)
{
	if (from.GetType() == PPropertyValue::TYPE_FLOAT)
		to.SetFloat(-from.GetFloat());
	else if (from.GetType() == PPropertyValue::TYPE_INT)
		to.SetInteger(-from.GetInteger());
	else
		to = from;
}

void TSTDCALL ADialogFieldManager::TranslateFloatToInt(const PPropertyValue& from, PPropertyValue& to)
{
	to.SetInteger(static_cast<int>(from.GetFloat()));
}

void TSTDCALL ADialogFieldManager::TranslateScale100(const PPropertyValue& from, PPropertyValue& to)
{
	to.SetFloat(from.GetFloat() * 100.0f);
}

void TSTDCALL ADialogFieldManager::TranslateDurationDescription(const PPropertyValue& from, PPropertyValue& to)
{
	const float duration = from.GetFloat();
	if (duration < 0.3f)
		SetText(to, 0x100D);
	else
		SetText(to, duration < 0.6f ? 0x100C : 0x100B);
}

void TSTDCALL ADialogFieldManager::TranslateFrequencyDescription(const PPropertyValue& from, PPropertyValue& to)
{
	const float frequency = from.GetFloat();
	if (frequency <= 0.0f)
		SetText(to, 0x100F);
	else if (frequency < 0.1f)
		SetText(to, 0x1012);
	else if (frequency < 0.25f)
		SetText(to, 0x1010);
	else if (frequency < 0.75f)
		SetText(to, 0x1013);
	else
		SetText(to, frequency < 1.0f ? 0x1011 : 0x100E);
}

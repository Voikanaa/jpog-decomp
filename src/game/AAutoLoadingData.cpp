#include "game/AAutoLoadingData.h"

#include "game/AParamNamedType.h"
#include "game/AUnit.h"
#include "game/AUnitComponent.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitStaticData.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AAutoLoadingData, TObject)

namespace
{

const char* const SECTION = "UnitSpecific";

template <class T> bool Load(const AUnit& unit, const char* name, T& value)
{
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	return unit.GetTypeInfo()->GetUnitAttribute(value, pool.Get(name), pool.Get(SECTION));
}

template <class T> void LoadInto(AParam& variable, const AUnit& unit, const char* name)
{
	T value{};
	if (Load(unit, name, value))
		variable = value;
}

} // namespace

AAutoLoadingData::AAutoLoadingData() = default;
AAutoLoadingData::~AAutoLoadingData() = default;

void AAutoLoadingData::InitialiseAllToshiStatics()
{
	const auto initialise = [](TClass* dataClass, void*) -> bool
	{
		dataClass->InitialiseStatic();
		return true;
	};
	AUnitComponent::m_sClass.RecurseTree(nullptr, nullptr, initialise, nullptr);
	AUnitStaticData::m_sClass.RecurseTree(nullptr, nullptr, initialise, nullptr);
}

void AAutoLoadingData::Initialise(const AUnit& unit)
{
	if (m_bInitialised)
		return;
	const LoadType loadType = GetLoadType();
	if (AParamNamedTypeArray* types = GetVariableTypeArray())
	{
		const int count = types->GetNumRealVariables();
		m_oVariables.SetNumParams(count);
		for (int i = 0; i < count; ++i)
		{
			const AParamNamedType& type = *types->GetRealType(i);
			SetVariable(m_oVariables.Param(type.GetIndex()), type, unit, loadType);
		}
	}
	Imp_Initialise(unit);
	m_bInitialised = true;
}

void AAutoLoadingData::Imp_Initialise(const AUnit&)
{
}

const AParamNamedTypeArray* AAutoLoadingData::GetVariableTypeArray() const
{
	return nullptr;
}

AParamNamedTypeArray* AAutoLoadingData::GetVariableTypeArray()
{
	return nullptr;
}

AAutoLoadingData::LoadType AAutoLoadingData::GetLoadType() const
{
	return LOAD_DEFAULTS;
}

void AAutoLoadingData::SetVariable(int index, float value)
{
	m_oVariables.SetParam(index, AParam(value));
}

void AAutoLoadingData::SetVariable(int index, int value)
{
	m_oVariables.SetParam(index, AParam(value));
}

void AAutoLoadingData::SetParam(int index, const AParam& value)
{
	m_oVariables.SetParam(index, value);
}

AParam& AAutoLoadingData::SetParam(int index)
{
	return m_oVariables.Param(index);
}

const AParam& AAutoLoadingData::GetParam(int index) const
{
	return m_oVariables.GetParam(index);
}

float AAutoLoadingData::GetVariableAsFloat(int index) const
{
	const AParam& variable = GetParam(index);
	return variable.GetType() == PARAM_INT ? static_cast<float>(variable.GetInt32()) : variable.GetFloat();
}

int AAutoLoadingData::GetVariableAsInt(int index) const
{
	const AParam& variable = GetParam(index);
	return variable.GetType() == PARAM_FLOAT ? static_cast<int>(variable.GetFloat()) : variable.GetInt32();
}

AParamNamedType* AAutoLoadingData::FindVariableType(const TPCString& name) const
{
	const AParamNamedTypeArray* types = GetVariableTypeArray();
	return types ? const_cast<AParamNamedTypeArray*>(types)->FindType(name) : nullptr;
}

void AAutoLoadingData::SetVariable(AParam& variable, const AParamNamedType& type, const AUnit& unit, LoadType loadType)
{
	variable = type.GetDefaultParam();
	if (loadType != LOAD_FROM_FILE)
		return;
	const char* name = type.GetName().GetString(0);
	switch (type.GetType())
	{
	case PARAM_FLOAT:
		LoadInto<float>(variable, unit, name);
		break;
	case PARAM_INT:
		LoadInto<int>(variable, unit, name);
		break;
	case PARAM_POOLED_CSTRING:
		LoadInto<TPCString>(variable, unit, name);
		break;
	case PARAM_LSTRING: // the text itself is in the file
	{
		TPCString text;
		if (Load(unit, name, text))
			variable = TSystem::GetLocale()->GetTemporary(Toshi::TWString(text.GetCString().GetString(0)));
		break;
	}
	default:
		break;
	}
}

bool AAutoLoadingData::LoadFromIni(const AUnit& unit, const char* name, TPCString& value)
{
	return Load(unit, name, value);
}

bool AAutoLoadingData::LoadFromIni(const AUnit& unit, const char* name, float& value)
{
	return Load(unit, name, value);
}

bool AAutoLoadingData::LoadFromIni(const AUnit& unit, const char* name, int& value)
{
	return Load(unit, name, value);
}

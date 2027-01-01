#include "game/AParamNamedType.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TWString;

namespace
{

// Only a name, to look for.
class NameToFind final : public AParamNamedType
{
public:
	explicit NameToFind(const TPCString& name) : AParamNamedType(name, AParam(0)) {}

	AParamNamedType* Clone() const override { return new NameToFind(*this); }
	bool IsReal() const override { return false; }
	int GetIndex() const override { return -1; }
	void SetIndex(int) override {}
};

} // namespace

int jpog::ParamNameComparator::Compare(AParamNamedType* const& a, AParamNamedType* const& b)
{
	return a->GetNamePString().Compare(b->GetNamePString());
}

bool TSTDCALL operator<(const AParamNamedType& a, const AParamNamedType& b)
{
	return a.GetNamePString().Compare(b.GetNamePString()) < 0;
}

AParamNamedType::AParamNamedType(const TPCString& name, const AParam& defaultValue)
    : m_oDefault(defaultValue), m_sName(name)
{
}

AParamNamedType::AParamNamedType(const unsigned short* name, const AParam& defaultValue)
    : m_oDefault(defaultValue), m_sName(Toshi::TSystem::GetCStringPool()->Get(TCString(TWString(name))))
{
}

AParamNamedType::AParamNamedType(const AParamNamedType& other) = default;
AParamNamedType::~AParamNamedType() = default;

void AParamNamedType::AccessGet(const AAutoLoadingData&, const AParam& variable, AParam& value)
{
	value = variable;
}

void AParamNamedType::AccessSet(AAutoLoadingData&, AParam& variable, const AParam& value)
{
	variable = value;
}

void AParamNamedType::AccessCanModify(const AAutoLoadingData&, const AParam& variable, bool& canDecrease,
                                      bool& canIncrease)
{
	canDecrease = canIncrease = variable.GetType() == PARAM_INT || variable.GetType() == PARAM_FLOAT;
}

void AParamNamedType::AccessModify(AAutoLoadingData&, AParam& variable, const AParam& difference)
{
	if (variable.GetType() == PARAM_INT)
		variable = variable.GetInt32() + difference.GetInt32();
	else if (variable.GetType() == PARAM_FLOAT)
		variable = difference.GetFloat() + variable.GetFloat();
}

AParamType AParamNamedType::GetType() const
{
	return m_oDefault.GetType();
}

const TCString& AParamNamedType::GetName() const
{
	return m_sName.GetCString();
}

const TPCString& AParamNamedType::GetNamePString() const
{
	return m_sName;
}

const AParam& AParamNamedType::GetDefaultParam() const
{
	return m_oDefault;
}

AParamNamedTypeArray::AParamNamedTypeArray() : m_oReal(10), m_oFake(10)
{
}

AParamNamedTypeArray::~AParamNamedTypeArray()
{
	ClearArray(m_oReal);
	ClearArray(m_oFake);
}

void AParamNamedTypeArray::Initialise(int)
{
	// The original reserves memory for the variables.
}

void AParamNamedTypeArray::Initialise(AParamNamedTypeArray& other, int expectedCount)
{
	CopyArray(m_oReal, other.m_oReal);
	CopyArray(m_oFake, other.m_oFake);
	Initialise(expectedCount);
}

void AParamNamedTypeArray::AddReal(int index, AParamNamedType* type)
{
	type->SetIndex(index);
	m_oReal.Insert(type);
}

void AParamNamedTypeArray::AddFake(AParamNamedType* type)
{
	m_oFake.Insert(type);
}

AParamNamedType* AParamNamedTypeArray::FindType(const TPCString& name)
{
	NameToFind wanted(name);
	AParamNamedType* type = FindTypeInArray(&wanted, m_oReal);
	return type != nullptr ? type : FindTypeInArray(&wanted, m_oFake);
}

AParamNamedType* AParamNamedTypeArray::GetRealType(int number)
{
	return m_oReal[number];
}

int AParamNamedTypeArray::GetNumRealVariables() const
{
	return m_oReal.GetNumElements();
}

int AParamNamedTypeArray::GetNumFakeVariables() const
{
	return m_oFake.GetNumElements();
}

int AParamNamedTypeArray::GetTotalNumVariableTypes() const
{
	return m_oReal.GetNumElements() + m_oFake.GetNumElements();
}

void AParamNamedTypeArray::ClearArray(Types& types)
{
	for (int i = 0; i < types.GetNumElements(); ++i)
		delete types[i];
	types = Types(10);
}

void AParamNamedTypeArray::CopyArray(Types& to, const Types& from)
{
	if (from.GetNumElements() == 0)
		ClearArray(to); // the original doesn't delete the elements
	for (int i = 0; i < from.GetNumElements(); ++i)
		to.Insert(from[i]->Clone());
}

AParamNamedType* AParamNamedTypeArray::FindTypeInArray(AParamNamedType* type, Types& types)
{
	const int index = types.Find(type);
	return index == -1 ? nullptr : types[index];
}

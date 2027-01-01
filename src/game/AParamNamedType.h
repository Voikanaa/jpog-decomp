#pragma once

#include "common/layout.h"
#include "game/AParam.h"
#include "toshi/kernel/containers/TSortedArray.h"

class AAutoLoadingData;
class AParamNamedType;

namespace jpog
{

struct ParamNameComparator
{
	static int Compare(AParamNamedType* const& a, AParamNamedType* const& b);
};

} // namespace jpog

bool TSTDCALL operator<(const AParamNamedType& a, const AParamNamedType& b); // by name

// A named variable of an object's data that is loaded from the game's files (SimJP.exe): its name, its default value
// and how to change it. "Real" variables have a place in the data; "fake" ones only act like variables.
class AParamNamedType
{
	friend class AParamNamedTypeArray;

protected:
	struct Comparator : jpog::ParamNameComparator
	{
	};

public:
	AParamNamedType(const Toshi::TPCString& name, const AParam& defaultValue);
	AParamNamedType(const unsigned short* name, const AParam& defaultValue);
	AParamNamedType(const AParamNamedType& other);
	AParamNamedType& operator=(const AParamNamedType&) = delete;
	virtual ~AParamNamedType();

	// Our names.
	virtual AParamNamedType* Clone() const = 0;
	virtual bool IsReal() const = 0;
	virtual int GetIndex() const = 0;
	virtual void SetIndex(int index) = 0;

	// `variable` is the one in `data`.
	virtual void AccessGet(const AAutoLoadingData& data, const AParam& variable, AParam& value);
	virtual void AccessSet(AAutoLoadingData& data, AParam& variable, const AParam& value);
	virtual void AccessCanModify(const AAutoLoadingData& data, const AParam& variable, bool& canDecrease,
	                             bool& canIncrease); // numbers can
	virtual void AccessModify(AAutoLoadingData& data, AParam& variable, const AParam& difference);

	AParamType GetType() const;
	const Toshi::TCString& GetName() const;
	const Toshi::TPCString& GetNamePString() const;
	const AParam& GetDefaultParam() const;

private:
	AParam m_oDefault;
	Toshi::TPCString m_sName;
};

JPOG_ASSERT_SIZE(AParamNamedType, 0x10);

// The variables of a class of objects, by name. Owns them.
class AParamNamedTypeArray
{
public:
	AParamNamedTypeArray();
	AParamNamedTypeArray(const AParamNamedTypeArray&) = delete;
	AParamNamedTypeArray& operator=(const AParamNamedTypeArray&) = delete;
	~AParamNamedTypeArray();

	// The number is how many real variables will be added. The second one first adds copies of another class's.
	void Initialise(int expectedCount);
	void Initialise(AParamNamedTypeArray& other, int expectedCount);
	void AddReal(int index, AParamNamedType* type);
	void AddFake(AParamNamedType* type);

	AParamNamedType* FindType(const Toshi::TPCString& name); // null if there is none
	AParamNamedType* GetRealType(int number);                // in the order of the names
	int GetNumRealVariables() const;
	int GetNumFakeVariables() const;
	int GetTotalNumVariableTypes() const;

private:
	using Types = Toshi::TSortedArray<AParamNamedType*, AParamNamedType::Comparator>;

	void ClearArray(Types& types);
	void CopyArray(Types& to, const Types& from);
	AParamNamedType* FindTypeInArray(AParamNamedType* type, Types& types);

	Types m_oReal;
	Types m_oFake;
};

JPOG_ASSERT_SIZE(AParamNamedTypeArray, 0x20);

#pragma once

#include "common/layout.h"
#include "game/AParam.h"
#include "game/DeclareClass.h"

class JPOG_MULTIPLE_INHERITANCE AUnit;
class AParamNamedType;
class AParamNamedTypeArray;

// The data of a type of unit that is loaded from the section "UnitSpecific" of its file (SimJP.exe): numbered
// variables, which a class describes in an AParamNamedTypeArray.
class AAutoLoadingData : public Toshi::TObject
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum LoadType : int // our names
	{
		LOAD_DEFAULTS,
		LOAD_FROM_FILE
	};

	AAutoLoadingData();
	~AAutoLoadingData() override;

	static void TSTDCALL InitialiseAllToshiStatics(); // of the classes of data and of components

	void Initialise(const AUnit& unit); // only once

	// Numbers are converted.
	float GetVariableAsFloat(int index) const;
	int GetVariableAsInt(int index) const;

protected:
	virtual void Imp_Initialise(const AUnit& unit); // after the variables are loaded
	virtual const AParamNamedTypeArray* GetVariableTypeArray() const;
	virtual AParamNamedTypeArray* GetVariableTypeArray();
	virtual LoadType GetLoadType() const;

	const AParam& GetParam(int index) const;
	AParam& SetParam(int index);
	void SetParam(int index, const AParam& value);
	void SetVariable(int index, float value);
	void SetVariable(int index, int value);
	AParamNamedType* FindVariableType(const Toshi::TPCString& name) const; // null if there is none

	// False, without a change, if the file doesn't have it.
	bool LoadFromIni(const AUnit& unit, const char* name, Toshi::TPCString& value);
	bool LoadFromIni(const AUnit& unit, const char* name, float& value);
	bool LoadFromIni(const AUnit& unit, const char* name, int& value);

private:
	void SetVariable(AParam& variable, const AParamNamedType& type, const AUnit& unit, LoadType loadType);

	bool m_bInitialised = false;
	AParams m_oVariables;
};

JPOG_ASSERT_SIZE(AAutoLoadingData, 0x14);

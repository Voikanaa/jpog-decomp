#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{
class TClass;
class TVector2;
class TVector3;
} // namespace Toshi

class AGeomTemplate;
class APrim;
class ASteerTraits;
class AUnitStaticData;
class PProperties;
class PPropertyName;
class PPropertyValue;
struct ATerrainFootprintObstructionData;

namespace jpog
{

// Named pairs of texts. Nothing in the game fills them any more.
struct UnitTypeText : Toshi::TNodeList<UnitTypeText>::TNode
{
	Toshi::TCString m_sName;
	Toshi::TCString m_sValue;
};
struct UnitTypeTexts : Toshi::TNodeList<UnitTypeTexts>::TNode
{
	Toshi::TCString m_sName;
	Toshi::TNodeList<UnitTypeText> m_oTexts;
};

} // namespace jpog

// A type of units (SimJP.exe): a dinosaur, a building, a kind of tree. AUnitFactory reads it from Data/Units.
class AUnitFactoryUnitType : public Toshi::TNodeList<AUnitFactoryUnitType>::TNode
{
public:
	AUnitFactoryUnitType();
	AUnitFactoryUnitType(const AUnitFactoryUnitType&) = delete;
	AUnitFactoryUnitType& operator=(const AUnitFactoryUnitType&) = delete;
	~AUnitFactoryUnitType();

	const char* GetName() const;
	const Toshi::TPCString& GetTypeName() const; // the file's, in lower case
	const Toshi::TLString& GetScreenName() const;
	const Toshi::TClass* GetTClass() const; // of the units

	const PProperties* GetProperties();
	// A section of the file, such as "Traits"; the second variant is for "name[index]". Null if there is none.
	const PProperties* GetSubSection(const PPropertyName& name);
	const PProperties* GetSubSection(const char* name);
	const PProperties* GetSubSection(const char* name, int index);
	static const PProperties* TSTDCALL GetSubSection(const PPropertyName& name, const PProperties* properties);
	static const PProperties* TSTDCALL GetSubSection(const char* name, const PProperties* properties);
	static const PProperties* TSTDCALL GetSubSection(const char* name, int index, const PProperties* properties);

	// A value of a section. The other variants give false, and leave `value` alone, if there is none of the right type.
	const PPropertyValue* GetUnitAttribute(const Toshi::TPCString& name, const Toshi::TPCString& section);
	const PPropertyValue* GetUnitAttribute(const char* name, const char* section);
	bool GetUnitAttribute(Toshi::TVector3& value, const Toshi::TPCString& name, const Toshi::TPCString& section);
	bool GetUnitAttribute(Toshi::TVector3& value, const char* name, const char* section);
	bool GetUnitAttribute(Toshi::TVector2& value, const Toshi::TPCString& name, const Toshi::TPCString& section);
	bool GetUnitAttribute(Toshi::TVector2& value, const char* name, const char* section);
	bool GetUnitAttribute(Toshi::TPCString& value, const Toshi::TPCString& name, const Toshi::TPCString& section);
	bool GetUnitAttribute(Toshi::TPCString& value, const char* name, const char* section);
	bool GetUnitAttribute(Toshi::TLString& value, const Toshi::TPCString& name, const Toshi::TPCString& section);
	bool GetUnitAttribute(Toshi::TLString& value, const char* name, const char* section);
	bool GetUnitAttribute(float& value, const Toshi::TPCString& name, const Toshi::TPCString& section);
	bool GetUnitAttribute(float& value, const char* name, const char* section);
	bool GetUnitAttribute(unsigned int& value, const Toshi::TPCString& name, const Toshi::TPCString& section);
	bool GetUnitAttribute(unsigned int& value, const char* name, const char* section);
	bool GetUnitAttribute(int& value, const Toshi::TPCString& name, const Toshi::TPCString& section);
	bool GetUnitAttribute(int& value, const char* name, const char* section);
	static const PPropertyValue* TSTDCALL GetUnitAttribute(const Toshi::TPCString& name, const PProperties* properties);
	static const PPropertyValue* TSTDCALL GetUnitAttribute(const char* name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(Toshi::TVector3& value, const Toshi::TPCString& name,
	                                      const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(Toshi::TVector3& value, const char* name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(Toshi::TVector2& value, const Toshi::TPCString& name,
	                                      const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(Toshi::TVector2& value, const char* name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(Toshi::TPCString& value, const Toshi::TPCString& name,
	                                      const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(Toshi::TPCString& value, const char* name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(Toshi::TLString& value, const Toshi::TPCString& name,
	                                      const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(Toshi::TLString& value, const char* name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(float& value, const Toshi::TPCString& name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(float& value, const char* name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(unsigned int& value, const Toshi::TPCString& name,
	                                      const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(unsigned int& value, const char* name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(int& value, const Toshi::TPCString& name, const PProperties* properties);
	static bool TSTDCALL GetUnitAttribute(int& value, const char* name, const PProperties* properties);

	const ASteerTraits* GetSteerTraits() const;
	const AGeomTemplate& GetCollisionTemplate() const;

	// What the units' components have in common, one for each kind of component. This class owns it.
	int AddUnitStaticData(AUnitStaticData* data); // gives its index
	int GetNumUnitStaticData() const;
	AUnitStaticData* GetUnitStaticData(int index);
	const AUnitStaticData* GetUnitStaticData(int index) const;
	int FindUnitStaticDataIndex(const Toshi::TClass* dataClass); // -1 if there is none

	unsigned int GetNumUnits() const;
	int GetNumUnitsAllowed() const;
	void IncrUnitCount();
	void DecrUnitCount();
	void ReassignUnitCountIdentifiers(); // numbers the units again, from 1

	bool BeenSelected();
	void SetSelectedFlag();
	void ClearSelectedFlag();

	// Which cells a building blocks, for each of its four directions. This class owns the data.
	ATerrainFootprintObstructionData* GetTerrainFootprintObstructionData(int direction);
	void SetTerrainFootprintObstructionData(int direction, ATerrainFootprintObstructionData* data);
	bool HaveCalcTerrainFootprintObstructionData(int direction);

private:
	friend class AUnitFactory;

	Toshi::TPCString m_sTypeName;
	Toshi::TLString m_sScreenName;
	PProperties* m_pProperties;
	const Toshi::TClass* m_pClass;
	unsigned int m_uiNumUnits;
	Toshi::TArray<AUnitStaticData*> m_aStaticData;
	ASteerTraits* m_pSteerTraits;
	int m_iNumUnitsAllowed;
	Toshi::TNodeList<jpog::UnitTypeTexts> m_oTexts;
	bool m_bBeenSelected;
	AGeomTemplate* m_pCollisionTemplate;
	Toshi::TArray<APrim*> m_aPrims; // of the template
	ATerrainFootprintObstructionData* m_apObstructions[4];
	bool m_abIsObstructionKnown[4];
};

JPOG_ASSERT_SIZE(AUnitFactoryUnitType, 0x74);

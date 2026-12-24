#pragma once

#include "common/abi.h"
#include "toshi/kernel/TObject.h"

class PPropertyValue;

// Makes the values of the items in lists and tables (PGUICore.dll).
class PGUIPropertyValueFactory : public Toshi::TObject
{
public:
	PGUIPropertyValueFactory();
	PGUIPropertyValueFactory(const PGUIPropertyValueFactory& other);
	~PGUIPropertyValueFactory() override;
	static PGUIPropertyValueFactory* TSTDCALL GetSingleton(); // made when first needed

	PPropertyValue* AllocateValueArray(int count);
	PPropertyValue** AllocateValueArray(const int* const counts, int arrayCount);
	void DeallocateValueArray(PPropertyValue* values);
	void DeallocateValueArray(int arrayCount, PPropertyValue** arrays);
	// Value arrays, and a state for each.
	void AllocateRowData(const int* const counts, int arrayCount, PPropertyValue**& arrays, unsigned int*& states);
	void DeallocateRowData(int arrayCount, PPropertyValue** arrays, unsigned int* states);

private:
	static PGUIPropertyValueFactory* ms_pSingleton;
};

JPOG_ASSERT_SIZE(PGUIPropertyValueFactory, 4);

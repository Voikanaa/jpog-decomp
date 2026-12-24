#include "pguicore/PGUIPropertyValueFactory.h"

#include "pguicore/ValueArrays.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/memory/TMemory.h"

#include <algorithm>
#include <memory>

using namespace jpog::pguicore;

PGUIPropertyValueFactory* PGUIPropertyValueFactory::ms_pSingleton = nullptr;

namespace
{

// The number of values comes before them, where MSVC keeps it for the original's new[].
constexpr std::size_t HEADER_SIZE = std::max(sizeof(int), alignof(PPropertyValue));

char* GetMemory(PPropertyValue* values)
{
	return reinterpret_cast<char*>(values) - HEADER_SIZE;
}

} // namespace

int jpog::pguicore::GetValueCount(const PPropertyValue* values)
{
	return values != nullptr ? *reinterpret_cast<int*>(GetMemory(const_cast<PPropertyValue*>(values))) : 0;
}

PPropertyValue* jpog::pguicore::CopyValues(const PPropertyValue* values)
{
	if (values == nullptr)
		return nullptr;
	const int count = GetValueCount(values);
	PPropertyValue* copy = PGUIPropertyValueFactory::GetSingleton()->AllocateValueArray(count);
	std::copy_n(values, count, copy);
	return copy;
}

PGUIPropertyValueFactory::PGUIPropertyValueFactory()
{
}

PGUIPropertyValueFactory::PGUIPropertyValueFactory(const PGUIPropertyValueFactory&) : TObject()
{
}

PGUIPropertyValueFactory::~PGUIPropertyValueFactory()
{
}

PGUIPropertyValueFactory* PGUIPropertyValueFactory::GetSingleton()
{
	if (ms_pSingleton == nullptr)
		ms_pSingleton = new PGUIPropertyValueFactory();
	return ms_pSingleton;
}

PPropertyValue* PGUIPropertyValueFactory::AllocateValueArray(int count)
{
	char* memory = static_cast<char*>(
	    tmalloc(static_cast<int>(HEADER_SIZE + static_cast<std::size_t>(count) * sizeof(PPropertyValue)), nullptr, -1));
	*reinterpret_cast<int*>(memory) = count;
	auto* values = reinterpret_cast<PPropertyValue*>(memory + HEADER_SIZE);
	std::uninitialized_default_construct_n(values, count);
	return values;
}

PPropertyValue** PGUIPropertyValueFactory::AllocateValueArray(const int* const counts, int arrayCount)
{
	auto** arrays = new PPropertyValue*[static_cast<std::size_t>(arrayCount)];
	for (int i = 0; i < arrayCount; ++i)
		arrays[i] = AllocateValueArray(counts[i]);
	return arrays;
}

void PGUIPropertyValueFactory::DeallocateValueArray(PPropertyValue* values)
{
	if (values == nullptr)
		return;
	std::destroy_n(values, GetValueCount(values));
	tfree(GetMemory(values));
}

void PGUIPropertyValueFactory::DeallocateValueArray(int arrayCount, PPropertyValue** arrays)
{
	for (int i = 0; i < arrayCount; ++i)
		DeallocateValueArray(arrays[i]);
	delete[] arrays;
}

void PGUIPropertyValueFactory::AllocateRowData(const int* const counts, int arrayCount, PPropertyValue**& arrays,
                                               unsigned int*& states)
{
	arrays = AllocateValueArray(counts, arrayCount);
	states = new unsigned int[static_cast<std::size_t>(arrayCount)]();
}

void PGUIPropertyValueFactory::DeallocateRowData(int arrayCount, PPropertyValue** arrays, unsigned int* states)
{
	DeallocateValueArray(arrayCount, arrays);
	delete[] states;
}

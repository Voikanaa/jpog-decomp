#pragma once

#include "toshi/kernel/containers/SortedArray.h"

namespace Toshi
{

// Growable array that keeps its elements in order (the original defines it inline). An element goes after equal ones.
template <class T, class Comparator> class TSortedArray
{
public:
	explicit TSortedArray(int growSize, int capacity = 0) : m_oElements(growSize, capacity) {}
	TSortedArray(const TSortedArray& other) : m_oElements(other.m_oElements.growSize)
	{
		m_oElements.CopyFrom(other.m_oElements);
	}
	TSortedArray& operator=(const TSortedArray& other)
	{
		if (this != &other)
			m_oElements.CopyFrom(other.m_oElements);
		return *this;
	}

	int GetNumElements() const { return m_oElements.count; }
	const T& operator[](int index) const { return m_oElements[index]; }
	// The index of the first equal element, or -1.
	int Find(const T& element) const { return m_oElements.FindFirst(element, Comparator::Compare); }
	int Insert(const T& element)
	{
		bool found;
		const int index = m_oElements.Search(element, Comparator::Compare, found);
		m_oElements.InsertSlots(index, 1);
		m_oElements[index] = element;
		return index;
	}
	void Clear() { m_oElements.count = 0; } // keeps the memory
	void RemoveLast() { m_oElements.RemoveAt(m_oElements.count - 1); }
	void RemoveAt(int index) { m_oElements.RemoveAt(index); }

private:
	jpog::kernel::SortedArray<T> m_oElements;
};

} // namespace Toshi

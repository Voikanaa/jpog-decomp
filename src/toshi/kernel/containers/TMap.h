#pragma once

#include "toshi/kernel/containers/SortedArray.h"
#include "toshi/kernel/containers/TArray.h"

namespace Toshi
{

// Default map ordering. The original compares by subtraction, so keys more than 2^31 apart
// order the wrong way round.
template <typename T> struct TComparator
{
	static int Compare(const T& a, const T& b)
	{
		if (static_cast<int>(static_cast<unsigned int>(a) - static_cast<unsigned int>(b)) < 0)
			return -1;
		return a == b ? 0 : 1;
	}
};

// A key and its value in a TMap. The comparator is part of the name only.
template <typename Key, typename Value, typename Comparator> class TMap_TPair
{
public:
	TMap_TPair() : first(), second() {}
	~TMap_TPair() {} // user-declared, so arrays of pairs carry a count cookie like the original's

	Key first;
	Value second;
};

// Sorted array map with duplicate keys (TKernelInterface.dll; the original defines it inline).
// Lookups are binary searches; Insert places a pair after any equal keys.
template <typename Key, typename Value, typename Comparator> class TMap
{
public:
	using TPair = TMap_TPair<Key, Value, Comparator>;

	using Iterator = typename TArray<TPair>::Iterator;

	explicit TMap(int growSize, int capacity = 0) : m_oPairs(growSize, capacity) {}

	int Count() const { return m_oPairs.GetNumElements(); }
	TPair& operator[](int index) { return m_oPairs[index]; }
	const TPair& operator[](int index) const { return m_oPairs[index]; }

	// Index after the last pair with `key`; `found` tells whether there is one.
	int Search(const Key& key, bool& found) const
	{
		return jpog::kernel::SearchSorted(m_oPairs.Data(), Count(), key, ComparePair, found);
	}
	// Index of the first pair with `key`, or -1.
	int FindFirst(const Key& key) const
	{
		return jpog::kernel::FindFirstSorted(m_oPairs.Data(), Count(), key, ComparePair);
	}
	// The same as iterators.
	Iterator Find(const Key& key) { return Iterator(FindFirst(key), &m_oPairs); }
	Iterator Begin() { return Iterator(Count() == 0 ? -1 : 0, &m_oPairs); }

	void Insert(const Key& key, const Value& value)
	{
		bool found = false;
		TPair pair;
		pair.first = key;
		pair.second = value;
		m_oPairs.Insert(Search(key, found), pair);
	}

	// As in the original there is no range check: -1 (not found) removes the first pair.
	void RemoveAt(int index) { m_oPairs.RemoveAt(index < 0 ? 0 : index); }

	// Drops all pairs and the array (the growth size stays).
	void Clear() { m_oPairs.Resize(0); }

private:
	static int ComparePair(const Key& key, const TPair& pair) { return Comparator::Compare(key, pair.first); }

	TArray<TPair> m_oPairs;
};

} // namespace Toshi

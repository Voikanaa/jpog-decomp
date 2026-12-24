#pragma once

namespace Toshi
{

template <class T> struct THash
{
	static unsigned int Hash(const T& value) { return static_cast<unsigned int>(value); }
};

template <class T> struct TEqual
{
	static bool Equal(const T& a, const T& b) { return a == b; }
};

// A table of linked lists (the original defines it inline). Layout: count, number of lists, lists.
template <class Key, class Value, class Hasher = THash<Key>, class Equality = TEqual<Key>> class THashMap
{
public:
	explicit THashMap(int numLists = 17) : m_iNumLists(numLists), m_apLists(new Node*[numLists]()) {}
	~THashMap()
	{
		Clear();
		delete[] m_apLists;
	}
	THashMap(const THashMap&) = delete;
	THashMap& operator=(const THashMap&) = delete;

	int Count() const { return m_iCount; }
	bool Contains(const Key& key) const { return *FindLink(key) != nullptr; }
	// Null if there is none.
	const Value* Find(const Key& key) const
	{
		const Node* node = *FindLink(key);
		return node == nullptr ? nullptr : &node->m_oValue;
	}
	// Replaces the value of an existing key.
	void Insert(const Key& key, const Value& value)
	{
		Node** link = FindLink(key);
		if (*link != nullptr)
		{
			(*link)->m_oValue = value;
			return;
		}
		*link = new Node{key, value, nullptr};
		++m_iCount;
	}
	bool Remove(const Key& key)
	{
		Node** link = FindLink(key);
		Node* node = *link;
		if (node == nullptr)
			return false;
		*link = node->m_pNext;
		delete node;
		--m_iCount;
		return true;
	}
	// Calls the function with each key and value.
	template <class Function> void ForEach(Function function) const
	{
		for (int i = 0; i < m_iNumLists; ++i)
		{
			for (const Node* node = m_apLists[i]; node != nullptr; node = node->m_pNext)
				function(node->m_oKey, node->m_oValue);
		}
	}
	void Clear()
	{
		for (int i = 0; i < m_iNumLists; ++i)
		{
			while (Node* node = m_apLists[i])
			{
				m_apLists[i] = node->m_pNext;
				delete node;
			}
		}
		m_iCount = 0;
	}

private:
	struct Node
	{
		Key m_oKey;
		Value m_oValue;
		Node* m_pNext;
	};

	// What points to the key's node, or to the end of the list it belongs into.
	Node** FindLink(const Key& key) const
	{
		Node** link = &m_apLists[Hasher::Hash(key) % static_cast<unsigned int>(m_iNumLists)];
		while (*link != nullptr && !Equality::Equal((*link)->m_oKey, key))
			link = &(*link)->m_pNext;
		return link;
	}

	int m_iCount = 0;
	int m_iNumLists;
	Node** m_apLists;
};

} // namespace Toshi

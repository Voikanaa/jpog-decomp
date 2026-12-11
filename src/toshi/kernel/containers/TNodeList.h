#pragma once

namespace Toshi
{

// Intrusive circular list of polymorphic nodes (the original defines it inline; the renderer's
// adapter and mode lists use it). T derives from TNode after its vtable pointer, and the links
// point at the T objects. The root is a bare TNode: End() is the root seen as a T (it does not
// point at a real T and must only be compared).
template <class T> class TNodeList
{
public:
	class TNode
	{
	public:
		TNodeList* List() const { return m_pList; }
		T* Next() const { return m_pNext; }
		T* Prev() const { return m_pPrev; }

	private:
		friend class TNodeList;

		TNodeList* m_pList = nullptr;
		T* m_pNext = nullptr;
		T* m_pPrev = nullptr;
	};

	// An empty list: the root links to itself.
	TNodeList() { m_oRoot.m_pNext = m_oRoot.m_pPrev = End(); }

	T* Begin() const { return m_oRoot.m_pNext; }
	T* End() const { return static_cast<T*>(const_cast<TNode*>(&m_oRoot)); }
	int Count() const { return m_iCount; }
	bool IsEmpty() const { return Begin() == End(); }

	void InsertHead(T& item)
	{
		TNode& node = item;
		node.m_pList = this;
		node.m_pNext = m_oRoot.m_pNext;
		node.m_pPrev = End();
		Node(m_oRoot.m_pNext).m_pPrev = &item;
		m_oRoot.m_pNext = &item;
		m_iCount++;
	}

	void InsertTail(T& item)
	{
		TNode& node = item;
		node.m_pList = this;
		node.m_pNext = End();
		node.m_pPrev = m_oRoot.m_pPrev;
		Node(m_oRoot.m_pPrev).m_pNext = &item;
		m_oRoot.m_pPrev = &item;
		m_iCount++;
	}

	// Unlinks the item from the list it is in; it is left linked to itself.
	static void Remove(T& item)
	{
		TNode& node = item;
		TNodeList* list = node.m_pList;
		node.m_pList = nullptr;
		Node(node.m_pPrev).m_pNext = node.m_pNext;
		Node(node.m_pNext).m_pPrev = node.m_pPrev;
		node.m_pNext = node.m_pPrev = &item;
		list->m_iCount--;
	}

private:
	// The links of an item, or of the root when it is End().
	static TNode& Node(T* item) { return *static_cast<TNode*>(item); }

	TNode m_oRoot;
	int m_iCount = 0;
};

} // namespace Toshi

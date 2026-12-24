#pragma once

#include "common/layout.h"

namespace Toshi
{

// Intrusive circular list of polymorphic nodes (the original defines it inline; the renderer's
// adapter and mode lists and the input devices use it). T derives from TNode after its vtable
// pointer, and the links point at the T objects. The root is a bare TNode: End() is the root seen
// as a T (it does not point at a real T and must only be compared). The list owns its nodes.
template <class T> class TNodeList
{
public:
	class TNode
	{
	public:
		TNode() { Unlink(); }

		TNodeList* List() const { return m_pList; }
		T* Next() const { return m_pNext; }
		T* Prev() const { return m_pPrev; }

	private:
		friend class TNodeList;

		JPOG_NO_SANITIZE_VPTR void Unlink()
		{
			m_pList = nullptr;
			m_pNext = m_pPrev = static_cast<T*>(this);
		}

		TNodeList* m_pList;
		T* m_pNext;
		T* m_pPrev;
	};

	// A node, or none.
	class Iterator
	{
	public:
		Iterator(T* node = nullptr) : m_pNode(node) {}

		operator T*() const { return m_pNode; }
		T* operator->() const { return m_pNode; }

	private:
		T* m_pNode;
	};

	TNodeList() = default;
	~TNodeList() { DeleteAll(); }
	TNodeList(const TNodeList&) = delete;
	TNodeList& operator=(const TNodeList&) = delete;

	T* Begin() const { return m_oRoot.m_pNext; }
	T* Last() const { return m_oRoot.m_pPrev; } // End() if there is none
	JPOG_NO_SANITIZE_VPTR T* End() const { return static_cast<T*>(const_cast<TNode*>(&m_oRoot)); }
	int Count() const { return m_iCount; }
	bool IsEmpty() const { return Begin() == End(); }

	void InsertHead(T* object)
	{
		TNode* node = object;
		TNode* first = m_oRoot.m_pNext;
		node->m_pList = this;
		node->m_pNext = m_oRoot.m_pNext;
		node->m_pPrev = End();
		first->m_pPrev = object;
		m_oRoot.m_pNext = object;
		++m_iCount;
	}

	void InsertTail(T* object)
	{
		TNode* node = object;
		TNode* last = m_oRoot.m_pPrev;
		node->m_pList = this;
		node->m_pNext = End();
		node->m_pPrev = m_oRoot.m_pPrev;
		last->m_pNext = object;
		m_oRoot.m_pPrev = object;
		++m_iCount;
	}

	// `next` can be End().
	void InsertBefore(T* object, T* next)
	{
		TNode* node = object;
		TNode* nextNode = next == End() ? &m_oRoot : next;
		TNode* prev = nextNode->m_pPrev;
		node->m_pList = this;
		node->m_pNext = next;
		node->m_pPrev = nextNode->m_pPrev;
		prev->m_pNext = object;
		nextNode->m_pPrev = object;
		++m_iCount;
	}

	void DeleteAll()
	{
		while (Begin() != End())
		{
			T* node = Begin();
			Remove(node);
			delete node;
		}
	}

	// Moves the nodes of the other list to the end of this one.
	void TakeAll(TNodeList& other)
	{
		while (other.Begin() != other.End())
		{
			T* node = other.Begin();
			other.Remove(node);
			InsertTail(node);
		}
	}

	// The original does not check that the node is in this list.
	void Remove(T* object)
	{
		TNode* node = object;
		TNode* prev = node->m_pPrev;
		TNode* next = node->m_pNext;
		prev->m_pNext = node->m_pNext;
		next->m_pPrev = node->m_pPrev;
		node->Unlink();
		--m_iCount;
	}

private:
	TNode m_oRoot;
	int m_iCount = 0;
};

// Puts an object in a list without being its node or owner.
template <class T> class TNodeWrapper : public TNodeList<TNodeWrapper<T>>::TNode
{
public:
	explicit TNodeWrapper(T* object) : m_pObject(object) {}

	T* m_pObject; // our name
};

template <class T> class TConstNodeWrapper : public TNodeList<TConstNodeWrapper<T>>::TNode
{
public:
	explicit TConstNodeWrapper(const T* object) : m_pObject(object) {}

	const T* m_pObject; // our name
};

} // namespace Toshi

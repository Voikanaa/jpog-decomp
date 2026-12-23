#pragma once

namespace Toshi
{

// A stack of up to Size items that always has a top: it starts with one item and never becomes empty
// (the original defines it inline; scenes use it for their matrices). Items beyond Size are counted
// but not kept; the original writes them past its end.
template <class T, int Size> class TStack
{
public:
	// Back to one item, whose value is up to the caller.
	T& Reset()
	{
		m_iTop = 0;
		return m_aItems[0];
	}
	void Push(const T& item)
	{
		if (++m_iTop < Size)
			m_aItems[m_iTop] = item;
	}
	void Pop()
	{
		if (m_iTop > 0)
			--m_iTop;
	}
	const T& Top() const { return m_aItems[m_iTop < Size ? m_iTop : Size - 1]; }

private:
	int m_iTop = 0;
	T m_aItems[Size];
};

} // namespace Toshi

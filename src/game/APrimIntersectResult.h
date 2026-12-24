#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/math/TVector3.h"

// Where two collision primitives touch (SimJP.exe, which defines it inline; member names are ours).
class APrimIntersectResult
{
public:
	struct Contact
	{
		Toshi::TVector3 position;
		Toshi::TVector3 normal; // from the first primitive to the second
		float depth;
	};

	APrimIntersectResult() : m_bSwapped(false), m_Contacts(10, 0) {}
	APrimIntersectResult(const APrimIntersectResult&) = default;
	APrimIntersectResult& operator=(const APrimIntersectResult&) = default;
	virtual ~APrimIntersectResult() = default;

	// `normal` points from the primitive being tested to the other one; it is turned around if the
	// test runs with the two swapped.
	void AddContact(const Toshi::TVector3& position, const Toshi::TVector3& normal, float depth)
	{
		Contact contact = {position, normal, depth};
		if (m_bSwapped)
			contact.normal.Multiply(-1.0f);
		m_Contacts.Push(contact);
	}

	void RemoveContacts() { m_Contacts.Clear(); }
	int GetContactCount() const { return m_Contacts.GetNumElements(); }
	const Contact& GetContact(int index) const { return m_Contacts[index]; }

	bool IsSwapped() const { return m_bSwapped; }
	void SetSwapped(bool swapped) { m_bSwapped = swapped; }

private:
	bool m_bSwapped;
	Toshi::TArray<Contact> m_Contacts;
};

JPOG_ASSERT_SIZE(APrimIntersectResult::Contact, 0x1C);
JPOG_ASSERT_SIZE(APrimIntersectResult, 0x18);

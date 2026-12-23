#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TArray.h"

namespace Toshi
{

class TResource;

// A name with its length (TRenderInterface.dll). Names are at most 14 characters long here; the
// original doesn't check.
class ResourceName
{
public:
	ResourceName() = default;
	ResourceName(const ResourceName& other) = default;
	ResourceName& operator=(const ResourceName& other);

	// All ignore case.
	bool Compare(ResourceName& other);
	bool Compare(const char* name);
	bool Compare(const char* name, int length);
	const char* GetName();
	int GetNameLength();
	void SetName(const char* name);
	void SetName(const char* name, int length);

private:
	unsigned char m_uiLength;
	char m_szName[15];
};

JPOG_ASSERT_SIZE(ResourceName, 0x10);

// Resources by name (TRenderInterface.dll). Names are at most 15 characters long.
class TResourceNameMap
{
public:
	class Item
	{
	public:
		Item();
		Item(const Item& other) = default;
		Item& operator=(const Item& other);

		bool IsValid(); // it has a resource
		const char* GetName() const;
		void SetName(const char* name);
		TResource* GetResource();
		void SetResource(TResource* resource);

	private:
		char m_szName[16];
		TResource* m_pResource;
	};

	TResourceNameMap(int growSize = 0);
	~TResourceNameMap();

	Item* AddItem();
	// Null if there is none; ignores case.
	Item* Find(const char* name);
	TArray<Item>& GetItemList();
	// Makes room for `count` items.
	bool SetNum(int count);

private:
	TArray<Item> m_oItems;
};

JPOG_ASSERT_SIZE(TResourceNameMap, 0x10);
JPOG_ASSERT_SIZE(TResourceNameMap::Item, 0x14);

} // namespace Toshi

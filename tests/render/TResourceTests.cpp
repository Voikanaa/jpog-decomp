#include "support/Differential.h"
#include "support/OriginalModule.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TResourceNameMap.h"

#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace jpog::test;
using Toshi::ResourceName;
using Toshi::TNodeTree;
using Toshi::TNullResource;
using Toshi::TRenderInterface;
using Toshi::TResource;
using Toshi::TResourceNameMap;

// ---------------------------------------------------------------------------------------------
// Unit tests (all platforms)
// ---------------------------------------------------------------------------------------------

TEST_SUITE("TResource")
{
	TEST_CASE("state")
	{
		TNullResource resource;
		CHECK_FALSE(resource.IsCreated());
		CHECK(resource.Validate());
		CHECK_FALSE(resource.IsValid()); // only once it is created too
		CHECK(resource.Create());
		CHECK(resource.IsValid());
		resource.Invalidate();
		CHECK_FALSE(resource.IsValid());
		CHECK_FALSE(resource.IsDying());
		CHECK_FALSE(resource.IsSceneObject());
		resource.MarkAsSceneObject();
		CHECK(resource.IsSceneObject());
		CHECK(resource.OnLostDevice());
		CHECK(resource.OnResetDevice());
		CHECK(resource.GetRenderer() == nullptr);
		CHECK(&resource.GetClass() == &TNullResource::m_sClass);
	}

	TEST_CASE("names")
	{
		TNullResource resource;
		CHECK(std::string(resource.GetName()).empty());
		resource.SetName(nullptr);
		CHECK(std::string(resource.GetName()) == "res:0");
		resource.SetName("a name that is too long");
		CHECK(std::string(resource.GetName()) == "a name that is");
		CHECK_FALSE(resource.IsCreated()); // the flags follow the name
	}

	TEST_CASE("tree")
	{
		TNullResource a, b, c;
		TNodeTree<TResource> tree;
		tree.InsertTail(tree.Root(), &a);
		tree.InsertTail(tree.Root(), &b);
		tree.InsertTail(&a, &c);
		CHECK(a.Parent() == nullptr);
		CHECK(c.Parent() == &a);
		CHECK(a.Child() == &c);
		CHECK(a.Next() == &b);
		CHECK(b.Next() == &a);
		c.SetParent(&b);
		CHECK(a.Child() == nullptr);
		CHECK(b.Child() == &c);
		c.SetParent(nullptr);
		CHECK(c.Parent() == nullptr);
		CHECK(tree.Count() == 3);
		std::vector<TResource*> visited;
		const TResource::RecurseCallback visit = [](TResource* resource, void* data)
		{
			static_cast<std::vector<TResource*>*>(data)->push_back(resource);
			return true;
		};
		a.RecurseSimple(visit, nullptr, &visited);
		CHECK(visited == std::vector<TResource*>{&a, &b, &c});
		visited.clear();
		a.RecurseSimple(visit, &b, &visited);
		CHECK(visited == std::vector<TResource*>{&b});
	}

	TEST_CASE("ResourceName")
	{
		ResourceName name, other;
		name.SetName("Tree");
		other.SetName("tREE");
		CHECK(name.GetNameLength() == 4);
		CHECK(name.Compare(other));
		CHECK(name.Compare("TREE"));
		CHECK_FALSE(name.Compare("Trees"));
		CHECK(name.Compare("Trees", 4));
		other = name;
		CHECK(std::string(other.GetName()) == "Tree");
	}

	TEST_CASE("TResourceNameMap")
	{
		TNullResource resource;
		TResourceNameMap map(2);
		CHECK(map.Find("one") == nullptr);
		for (const char* name : {"one", "two", "three"})
			map.AddItem()->SetName(name);
		map.Find("TWO")->SetResource(&resource);
		CHECK(map.GetItemList().GetNumElements() == 3);
		CHECK(map.GetItemList().GetSize() == 4);
		CHECK(map.GetItemList()[1].GetResource() == &resource);
		CHECK(map.GetItemList()[1].IsValid());
		CHECK_FALSE(map.Find("three")->IsValid());
		CHECK(map.SetNum(10));
		CHECK(map.GetItemList().GetNumElements() == 3);
		CHECK(map.GetItemList().GetSize() == 10);
		CHECK(std::string(map.Find("Three")->GetName()) == "three");
	}
}

// ---------------------------------------------------------------------------------------------
// Differential tests against the original DLL (x86)
// ---------------------------------------------------------------------------------------------

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

bool RenderInterfaceMissing()
{
	return !OriginalModule::TRenderInterface().IsLoaded();
}

template <typename Fn> Fn OriginalRender(const char* mangledName)
{
	const Fn fn = OriginalModule::TRenderInterface().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

// A renderer built by the original constructor. Its layout is ours, so our functions work on it too;
// a whole renderer of ours has to wait until the rest of the class is reimplemented (#88).
class Renderer
{
public:
	Renderer() { OriginalRender<Method<void*>>("??0TRenderInterface@Toshi@@QAE@XZ")(m_aMemory); }
	~Renderer() { OriginalRender<Method<void>>("??1TRenderInterface@Toshi@@UAE@XZ")(m_aMemory); }

	Renderer(const Renderer&) = delete;
	Renderer& operator=(const Renderer&) = delete;

	TRenderInterface* Get() { return reinterpret_cast<TRenderInterface*>(m_aMemory); }

private:
	alignas(8) unsigned char m_aMemory[0x200] = {};
};

class RendererAccess : public TRenderInterface
{
public:
	using TRenderInterface::DestroyAllResources;
};

int g_iVisitsLeft = 0;

bool TSTDCALL Visit(TResource* resource, void* data)
{
	static_cast<std::vector<unsigned int>*>(data)->push_back(resource->GetUId());
	return --g_iVisitsLeft != 0;
}

void AddResources(TResource* first, std::vector<TResource*>& list)
{
	for (TResource* resource = first; resource != nullptr;)
	{
		list.push_back(resource);
		AddResources(resource->Child(), list);
		resource = resource->Next() == first ? nullptr : resource->Next();
	}
}

std::vector<TResource*> Resources(TRenderInterface* renderer)
{
	std::vector<TResource*> list;
	AddResources(renderer->GetResourceTree()->Attached(), list);
	return list;
}

std::string Describe(TRenderInterface* renderer)
{
	std::string text = std::to_string(renderer->GetResourceTree()->Count()) + ":";
	for (TResource* resource : Resources(renderer))
	{
		CHECK(resource->GetRenderer() == renderer);
		unsigned char flags; // at +0x2B, after the name
		std::memcpy(&flags, reinterpret_cast<unsigned char*>(resource) + 0x2B, 1);
		text += " " + std::to_string(resource->GetUId()) + "'" + resource->GetName() + "'" + std::to_string(flags) +
		        "<" + (resource->Parent() != nullptr ? std::to_string(resource->Parent()->GetUId()) : "");
	}
	return text;
}

int Id(const TResource* resource)
{
	return resource == nullptr ? -1 : static_cast<int>(resource->GetUId());
}

} // namespace

TEST_SUITE("TResource (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("the renderer's resource tree")
	{
		using Find = Method<TResource*, const char*, TResource*>;
		const auto create = OriginalRender<Method<TResource*, const void*, const char*, TResource*>>(
		    "?CreateResource@TRenderInterface@Toshi@@QAEPAVTResource@2@PBVTClass@2@PBDPAV32@@Z");
		const auto createInPlace = OriginalRender<Method<TResource*, const void*, void*, const char*, TResource*>>(
		    "?CreateResourceInPlace@TRenderInterface@Toshi@@QAEPAVTResource@2@PBVTClass@2@PAXPBDPAV32@@Z");
		const auto find = OriginalRender<Find>("?FindResource@TRenderInterface@Toshi@@QAEPAVTResource@2@PBDPAV32@@Z");
		const auto findOrphaned =
		    OriginalRender<Find>("?FindOrphanedResource@TRenderInterface@Toshi@@QAEPAVTResource@2@PBDPAV32@@Z");
		const auto findNext = OriginalRender<Method<TResource*, TRenderInterface::FindFirstData*>>(
		    "?FindNextResource@TRenderInterface@Toshi@@QAEPAVTResource@2@AAVFindFirstData@12@@Z");
		const auto findNextInit =
		    OriginalRender<Method<void, TRenderInterface::FindFirstData*, const char*, TResource*>>(
		        "?FindNextResourceInit@TRenderInterface@Toshi@@QAEXAAVFindFirstData@12@PBDPAVTResource@2@@Z");
		const auto flush = OriginalRender<Method<void>>("?FlushDyingResources@TRenderInterface@Toshi@@QAEXXZ");
		const auto destroyAll = OriginalRender<Method<void>>("?DestroyAllResources@TRenderInterface@Toshi@@IAEXXZ");
		const auto setAsLastChild =
		    OriginalRender<Method<void, TResource*>>("?SetAsLastChild@TRenderInterface@Toshi@@QAEXPAVTResource@2@@Z");
		const auto setParent = OriginalRender<Method<void, TResource*>>("?SetParent@TResource@Toshi@@QAEXPAV12@@Z");
		const auto setName = OriginalRender<Method<void, const char*>>("?SetName@TResource@Toshi@@QAEXPBD@Z");
		const auto recurse = OriginalRender<Method<void, TResource::RecurseCallback, TResource*, void*>>(
		    "?RecurseSimple@TResource@Toshi@@QAEXP6G_NPAV12@PAX@Z01@Z");
		const auto* nullClass = OriginalRender<const void*>("?m_sClass@TNullResource@Toshi@@2VTClass@2@A");

		static const char* const kNames[] = {"a", "B", "b", "Tree", "tree", "Meshes", nullptr};
		static const char* const kPaths[] = {"a",      "a/b",  "\\B\\a", "tree/meshes/a", "a//b/", "",
		                                     "/",      "tre",  "trees",  "b/TREE",        "res:3", "a/b/a/b/a/b/a",
		                                     "Meshes", "b\\b", "none/a"};
		int found = 0;
		for (unsigned int seed = 0; seed < 60; ++seed)
		{
			std::mt19937 random(seed);
			const auto pick = [&random](std::size_t count) { return static_cast<std::size_t>(random() % count); };
			std::vector<std::unique_ptr<std::uint64_t[]>> memory; // for resources created in place
			Renderer originalRenderer, ourRenderer;
			TRenderInterface* original = originalRenderer.Get();
			TRenderInterface* ours = ourRenderer.Get();
			for (int step = 0; step < 150; ++step)
			{
				// Both trees have the same shape, so a position stands for the same resource in both.
				const std::vector<TResource*> theirList = Resources(original);
				const std::vector<TResource*> ourList = Resources(ours);
				REQUIRE(theirList.size() == ourList.size());
				const bool some = !ourList.empty();
				const std::size_t index = some ? pick(ourList.size()) : 0;
				TResource* theirs = some ? theirList[index] : nullptr;
				TResource* mine = some ? ourList[index] : nullptr;
				const bool top = !some || pick(4) == 0;
				TResource* theirParent = top ? nullptr : theirs;
				TResource* ourParent = top ? nullptr : mine;
				const char* name = kNames[pick(std::size(kNames))];
				const std::size_t action = pick(16);
				CAPTURE(seed);
				CAPTURE(step);
				CAPTURE(action);
				if (action < 5)
				{
					CHECK(Id(create(original, nullClass, name, theirParent)) ==
					      Id(ours->CreateResource(&TNullResource::m_sClass, name, ourParent)));
				}
				else if (action == 5)
				{
					memory.push_back(std::make_unique<std::uint64_t[]>(6));
					void* theirMemory = memory.back().get();
					memory.push_back(std::make_unique<std::uint64_t[]>(6));
					CHECK(createInPlace(original, nullClass, theirMemory, name, theirParent) == theirMemory);
					CHECK(ours->CreateResourceInPlace(&TNullResource::m_sClass, memory.back().get(), name, ourParent) ==
					      static_cast<void*>(memory.back().get()));
				}
				else if (action == 6)
				{
					const char* path = kPaths[pick(std::size(kPaths))];
					const int result = Id(ours->FindResource(path, ourParent));
					found += result != -1;
					CHECK(Id(find(original, path, theirParent)) == result);
				}
				else if (action == 7 && name != nullptr)
				{
					CHECK(Id(findOrphaned(original, name, theirParent)) ==
					      Id(ours->FindOrphanedResource(name, ourParent)));
					TRenderInterface::FindFirstData theirData{}, ourData{};
					findNextInit(original, &theirData, name, theirParent);
					ours->FindNextResourceInit(ourData, name, ourParent);
					for (int result = 0; result != -1;)
					{
						result = Id(ours->FindNextResource(ourData));
						CHECK(Id(findNext(original, &theirData)) == result);
						CHECK(theirData.m_iFound == ourData.m_iFound);
					}
				}
				else if (action == 8)
				{
					flush(original);
					ours->FlushDyingResources();
				}
				else if (!some)
				{
					continue;
				}
				else if (action == 9)
				{
					theirs->DestroyResource(); // virtual: the original's
					mine->DestroyResource();
				}
				else if (action == 10)
				{
					setAsLastChild(original, theirs);
					ours->SetAsLastChild(mine);
				}
				else if (action == 11)
				{
					const std::size_t target = pick(ourList.size());
					bool below = false; // a resource can't move below itself
					for (TResource* parent = ourList[target]; parent != nullptr; parent = parent->Parent())
						below = below || parent == mine;
					setParent(theirs, below ? nullptr : theirList[target]);
					mine->SetParent(below ? nullptr : ourList[target]);
				}
				else if (action == 12)
				{
					setName(theirs, name);
					mine->SetName(name);
				}
				else if (action == 13)
				{
					const int visits = static_cast<int>(pick(8)); // 0: no limit
					std::vector<unsigned int> theirVisits, ourVisits;
					g_iVisitsLeft = visits;
					recurse(theirs, Visit, theirParent, &theirVisits);
					g_iVisitsLeft = visits;
					mine->RecurseSimple(Visit, ourParent, &ourVisits);
					CHECK(theirVisits == ourVisits);
				}
				else if (action == 14)
				{
					CHECK(theirs->Create() == mine->Create());
				}
				else
				{
					CHECK(theirs->Validate() == mine->Validate());
				}
				REQUIRE(Describe(original) == Describe(ours));
			}
			destroyAll(original);
			static_cast<RendererAccess*>(ours)->DestroyAllResources();
			CHECK(Describe(original) == "0:");
			CHECK(Describe(ours) == "0:");
		}
		CHECK(found > 20); // the paths do match something
	}

	TEST_CASE("TResourceNameMap")
	{
		using Item = TResourceNameMap::Item;
		const auto add = OriginalRender<Method<Item*>>("?AddItem@TResourceNameMap@Toshi@@QAEPAVItem@12@XZ");
		const auto findItem =
		    OriginalRender<Method<Item*, const char*>>("?Find@TResourceNameMap@Toshi@@QAEPAVItem@12@PBD@Z");
		const auto setNum = OriginalRender<Method<bool, int>>("?SetNum@TResourceNameMap@Toshi@@QAE_NH@Z");
		const auto setItemName =
		    OriginalRender<Method<void, const char*>>("?SetName@Item@TResourceNameMap@Toshi@@QAEXPBD@Z");
		for (int growSize : {0, 1, 7})
		{
			alignas(TResourceNameMap) unsigned char memory[sizeof(TResourceNameMap)];
			OriginalRender<Method<void*, int>>("??0TResourceNameMap@Toshi@@QAE@H@Z")(memory, growSize);
			auto* original = reinterpret_cast<TResourceNameMap*>(memory);
			TResourceNameMap ours(growSize);
			for (int i = 0; i < 40; ++i)
			{
				const std::string name = "Name" + std::to_string(i * 7 % 30);
				setItemName(add(original), name.c_str());
				ours.AddItem()->SetName(name.c_str());
				if (i == 20)
					CHECK(setNum(original, 50) == ours.SetNum(50));
				REQUIRE(original->GetItemList().GetNumElements() == ours.GetItemList().GetNumElements());
				CHECK(original->GetItemList().GetSize() == ours.GetItemList().GetSize());
				const std::string wanted = "nAME" + std::to_string(i);
				const Item* theirItem = findItem(original, wanted.c_str());
				const Item* ourItem = ours.Find(wanted.c_str());
				REQUIRE((theirItem == nullptr) == (ourItem == nullptr));
				if (ourItem != nullptr)
					CHECK(theirItem - original->GetItemList().Data() == ourItem - ours.GetItemList().Data());
			}
			OriginalRender<Method<void>>("??1TResourceNameMap@Toshi@@QAE@XZ")(memory);
		}
	}
}

#endif // JPOG_HAS_ORIGINAL_MODULES

#include "render/OriginalRender.h"
#include "support/FloatCompare.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/file/TNativeFile.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TKeyframeLibrary.h"

#include <cstring>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

// The Windows headers define a macro with this name.
#undef LoadLibrary

using namespace jpog::test;
using namespace Toshi;
namespace fs = std::filesystem;

namespace
{

// Our file manager with one file system, "local", that opens files of a folder.
class LocalFiles
{
public:
	explicit LocalFiles(const fs::path& folder)
	    : m_pManager(std::make_unique<TFileManager>()), m_pLocal(std::make_unique<TNativeFileSystem>("local"))
	{
		m_pLocal->SetPrefix(folder.string().c_str());
	}
	~LocalFiles()
	{
		m_pLocal.reset();
		m_pManager.reset();
	}

private:
	std::unique_ptr<TFileManager> m_pManager;
	std::unique_ptr<TNativeFileSystem> m_pLocal;
};

void Append(std::string& data, const void* bytes, std::size_t size)
{
	data.append(static_cast<const char*>(bytes), size);
}

// A `.tkl` file whose keys count up from 0.
std::string MakeFile(const char* name, int countT, int countQ, int countS)
{
	const int numbers = countT * 3 + countQ * 4 + countS;
	const int keyBytes = numbers * 4;
	const int head[] = {0x4C4B5054, 0, 0x2C + keyBytes};
	const int counts[] = {countT, countQ, countS, 12, 16, 4, keyBytes};
	char paddedName[16] = {};
	std::memcpy(paddedName, name, std::strlen(name));
	std::string data;
	Append(data, head, sizeof(head));
	Append(data, paddedName, sizeof(paddedName));
	Append(data, counts, sizeof(counts));
	for (int i = 0; i < numbers; ++i)
	{
		const float value = static_cast<float>(i);
		Append(data, &value, sizeof(value));
	}
	return data;
}

} // namespace

TEST_SUITE("TKeyframeLibrary")
{
	TEST_CASE("loading, finding and unloading")
	{
		const fs::path folder = fs::temp_directory_path() / "jpog_keyframe_test";
		fs::create_directories(folder);
		const auto write = [&](const char* file, const std::string& data)
		{
			std::ofstream(folder / file, std::ios::binary)
			    .write(data.data(), static_cast<std::streamsize>(data.size()));
		};
		write("one.tkl", MakeFile("One", 2, 3, 4));
		write("two.tkl", MakeFile("Two", 0, 1, 0));
		write("short.tkl", MakeFile("Short", 1, 1, 1).substr(0, 40));
		write("negative.tkl", MakeFile("Negative", -1, 0, 0));
		{
			LocalFiles files(folder);
			TKeyframeLibraryManager manager;
			TKeyframeLibrary* one = manager.LoadLibrary("local:one.tkl");
			TKeyframeLibrary* two = manager.LoadLibrary("local:two.tkl");
			REQUIRE(one != nullptr);
			REQUIRE(two != nullptr);
			CHECK(manager.LoadLibrary("local:missing.tkl") == nullptr);
			CHECK(manager.LoadLibrary("local:short.tkl") == nullptr);
			CHECK(manager.LoadLibrary("local:negative.tkl") == nullptr);
			CHECK(manager.GetLibraryCount() == 2);
			CHECK(manager.GetLibraryList().Begin().Get() == two); // the newest comes first
			CHECK(manager.GetLibrary("oNE") == one);
			CHECK(manager.GetLibrary("On") == nullptr);

			CHECK(one->GetTCount() == 2);
			CHECK(one->GetQCount() == 3);
			CHECK(one->GetSCount() == 4);
			CHECK(one->GetT(1)->z == 5.0f);
			CHECK(one->GetQ(2)->w == 17.0f);
			CHECK(one->GetS(3) == 21.0f);

			{
				TKeyframeLibraryInstance instance;
				CHECK(instance.Create(one) == nullptr);
				CHECK(instance.CreateEx(one, 1, 1, 1, 1, 2, 3) == one);
				CHECK(one->GetReferenceCount() == 1);
				CHECK(instance.GetT(0) == one->GetT(1));
				CHECK(instance.GetQ(0) == one->GetQ(2));
				CHECK(instance.GetS(0) == 21.0f);
				CHECK(instance.CreateEx(two, 0, 1, 0, 0, 0, 0) == one);
				CHECK(one->GetReferenceCount() == 0);
				CHECK(two->GetReferenceCount() == 1);
			}
			CHECK(two->GetReferenceCount() == 0);

			manager.UnloadLibrary(one);
			CHECK(manager.GetLibrary("One") == nullptr);
			CHECK(manager.GetLibraryCount() == 1);
			manager.UnloadLibrary(two);
			CHECK(manager.GetLibraryCount() == 0);
		}
		fs::remove_all(folder);
	}

	TEST_CASE("keys")
	{
		TAnimVector vector;
		vector.Set(TVector4(1.0f, 2.0f, 3.0f, 4.0f));
		TVector4 position;
		vector.Get(position);
		CHECK(position.z == 3.0f);
		CHECK(position.w == 1.0f);
		TAnimQuaternion key;
		key.Set(TQuaternion(1.0f, 2.0f, 3.0f, 4.0f));
		TQuaternion rotation;
		key.Get(rotation);
		CHECK(rotation.x == 1.0f);
		CHECK(rotation.w == 4.0f);
		CHECK(key.Get().y == 2.0f);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_SUITE("TKeyframeLibrary (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("the game's libraries")
	{
		const fs::path folder = OriginalModuleDirectory() / "Data" / "Models";
		std::vector<std::string> names;
		if (fs::is_directory(folder))
		{
			for (const auto& entry : fs::directory_iterator(folder))
			{
				if (entry.path().extension() == ".tkl")
					names.push_back(entry.path().filename().string());
			}
		}
		if (names.empty())
		{
			MESSAGE("no .tkl files, skipped");
			return;
		}

		const TCString prefix(folder.string().c_str());
		alignas(void*) unsigned char originalFiles[sizeof(TFileManager)];
		alignas(void*) unsigned char originalLocal[sizeof(TNativeFileSystem)];
		Original<Method<void>>("??0TFileManager@Toshi@@QAE@XZ")(originalFiles);
		Original<Method<void, const char*>>("??0TNativeFileSystem@Toshi@@QAE@PBD@Z")(originalLocal, "local");
		Original<Method<void, const TCString*>>("?SetPrefix@TFileSystem@Toshi@@UAEXABVTCString@2@@Z")(originalLocal,
		                                                                                              &prefix);
		{
			LocalFiles files(folder);
			alignas(void*) unsigned char original[sizeof(TKeyframeLibraryManager)];
			OriginalRender<Method<void>>("??0TKeyframeLibraryManager@Toshi@@QAE@XZ")(original);
			TKeyframeLibraryManager ours;
			const auto load = OriginalRender<Method<TKeyframeLibrary*, const char*>>(
			    "?LoadLibrary@TKeyframeLibraryManager@Toshi@@QAEPAVTKeyframeLibrary@2@PBD@Z");
			const auto find = OriginalRender<Method<TKeyframeLibrary*, const char*>>(
			    "?GetLibrary@TKeyframeLibraryManager@Toshi@@QAEPAVTKeyframeLibrary@2@PBD@Z");
			const auto unload = OriginalRender<Method<void, TKeyframeLibrary*>>(
			    "?UnloadLibrary@TKeyframeLibraryManager@Toshi@@QAEXPAVTKeyframeLibrary@2@@Z");
			const auto createEx =
			    OriginalRender<Method<TKeyframeLibrary*, TKeyframeLibrary*, int, int, int, int, int, int>>(
			        "?CreateEx@TKeyframeLibraryInstance@Toshi@@QAEPAVTKeyframeLibrary@2@PAV32@HHHHHH@Z");

			InputGenerator gen;
			for (const std::string& name : names)
			{
				INFO(name);
				const std::string path = "local:" + name;
				TKeyframeLibrary* a = load(original, path.c_str());
				TKeyframeLibrary* b = ours.LoadLibrary(path.c_str());
				REQUIRE(a != nullptr);
				REQUIRE(b != nullptr);
				CHECK(std::string(a->GetResourceName().GetName()) == b->GetResourceName().GetName());
				REQUIRE(a->GetTCount() == b->GetTCount());
				REQUIRE(a->GetQCount() == b->GetQCount());
				REQUIRE(a->GetSCount() == b->GetSCount());
				const std::size_t bytes = b->GetTCount() * sizeof(TAnimVector) +
				                          b->GetQCount() * sizeof(TAnimQuaternion) + b->GetSCount() * sizeof(float);
				CHECK(std::memcmp(a->GetKeyMemoryBase(), b->GetKeyMemoryBase(), bytes) == 0);
				CHECK(find(original, b->GetResourceName().GetName()) == a);
				CHECK(ours.GetLibrary(b->GetResourceName().GetName()) == b);

				// Ranges of the keys: the instances are the same apart from the libraries' addresses.
				TKeyframeLibraryInstance instanceA, instanceB;
				const int baseT = gen.NextInt(0, b->GetTCount()), baseQ = gen.NextInt(0, b->GetQCount());
				createEx(&instanceA, a, 1, 2, 3, baseT, baseQ, 0);
				instanceB.CreateEx(b, 1, 2, 3, baseT, baseQ, 0);
				CHECK(instanceA.GetTBaseIndex() == instanceB.GetTBaseIndex());
				CHECK(instanceA.GetQBaseIndex() == instanceB.GetQBaseIndex());
				CHECK(instanceA.GetTCount() == instanceB.GetTCount());
				CHECK(instanceA.GetQCount() == instanceB.GetQCount());
				CHECK(instanceA.GetSCount() == instanceB.GetSCount());
				CHECK(instanceA.GetT(0) - a->GetTKeys() == instanceB.GetT(0) - b->GetTKeys());
				CHECK(instanceA.GetQ(0) - a->GetQKeys() == instanceB.GetQ(0) - b->GetQKeys());
				CHECK(a->GetReferenceCount() == b->GetReferenceCount());
			}
			for (const std::string& name : names)
			{
				const std::string stem = fs::path(name).stem().string();
				unload(original, find(original, stem.c_str()));
				ours.UnloadLibrary(ours.GetLibrary(stem.c_str()));
				CHECK(find(original, stem.c_str()) == nullptr);
			}
			CHECK(ours.GetLibraryCount() == 0);
			OriginalRender<Method<void>>("??1TKeyframeLibraryManager@Toshi@@QAE@XZ")(original);
		}
		Original<Method<void>>("??1TNativeFileSystem@Toshi@@UAE@XZ")(originalLocal);
		Original<Method<void>>("??1TFileManager@Toshi@@QAE@XZ")(originalFiles);
	}
}

#endif

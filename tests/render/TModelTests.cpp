#include "render/GameFiles.h"
#include "render/SceneFixtures.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;
namespace fs = std::filesystem;

namespace
{

using Bytes = std::vector<unsigned char>;

// Logs what the model instance set up for its meshes.
class SkinLogMesh : public LogMesh
{
public:
	bool Render() override
	{
		TRenderContext* context = GetRenderer()->GetCurrentRenderContext();
		auto* shader =
		    static_cast<FakeSkinShader*>(GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSKIN));
		s_aLog.push_back(std::string("model mesh ") + GetName());
		LogBits("alpha ", shader->GetAlpha());
		LogBits("clip flags ", context->GetClipFlags());
		REQUIRE(context->GetSkeletonInstance() != nullptr);
		if (context->GetSkeletonInstance()->GetSkeleton()->GetAutoBoneCount() > 0)
			LogBits("first bone ", *context->GetSkeletonInstance()->GetBone(0));
		return LogMesh::Render();
	}
};

FakeClass<SkinLogMesh> s_oSkinLogMeshClass("TSkinLogMesh", TMesh::m_sClass);

// Has three LODs with one mesh each instead of those in the file.
class TestModel : public TModel
{
public:
	using LoadFunction = bool (*)(TestModel& model, const char* path);
	using DeleteFunction = void (*)(TSkeleton* skeleton);

	explicit TestModel(LoadFunction load = &LoadOurs, DeleteFunction deleteSkeleton = &DeleteOurs)
	    : m_fnLoad(load), m_fnDeleteSkeleton(deleteSkeleton)
	{
	}

	bool Create(const char* path, bool load) override
	{
		m_uiFlags |= FLAG_CREATED;
		return !load || Load(path);
	}
	void Delete() override
	{
		Unload();
		delete this;
	}
	bool Load(const char* path) override
	{
		if (!m_fnLoad(*this, path))
			return false;
		m_uiFlags |= FLAG_LOADED;
		return true;
	}
	void Unload() override
	{
		if (m_pSkeleton != nullptr)
			m_fnDeleteSkeleton(m_pSkeleton);
		m_pSkeleton = nullptr;
	}

	void SetRadius(float radius) { m_fCoarseBoundingRadius = radius; }

	using TModel::LoadTMD;

private:
	static bool LoadOurs(TestModel& model, const char* path) { return model.LoadTMD(path); }
	static void DeleteOurs(TSkeleton* skeleton) { skeleton->Delete(); }

	bool LoadTMDHAL(TFile*) override
	{
		static const char* const NAMES[] = {"lod0", "lod1", "lod2"};
		m_iLODCount = 3;
		for (int i = 0; i < m_iLODCount; ++i)
		{
			m_apMeshes[i] = static_cast<TMesh*>(
			    TRenderInterface::GetRenderer()->CreateResource(&s_oSkinLogMeshClass, NAMES[i], nullptr));
			m_aLODs[i].m_iMeshCount = 1;
			m_aLODs[i].m_apMeshes = &m_apMeshes[i];
		}
		return true;
	}

	LoadFunction m_fnLoad;
	DeleteFunction m_fnDeleteSkeleton;
	TMesh* m_apMeshes[3] = {};
};

// --- Made up files ---

constexpr std::uint32_t kBase = 0x12345600;

template <class T> void Append(Bytes& bytes, const T& value)
{
	const auto* data = reinterpret_cast<const unsigned char*>(&value);
	bytes.insert(bytes.end(), data, data + sizeof(T));
}

void AppendName(Bytes& bytes, const char* name)
{
	char buffer[16] = {};
	buffer[0] = static_cast<char>(std::strlen(name));
	std::memcpy(buffer + 1, name, std::strlen(name));
	Append(bytes, buffer);
}

struct SkeletonOptions
{
	std::int16_t iFirstParent = -1;
	std::int16_t iManualBones = 1;
	std::uint16_t uiKeyIndex = 1;
	std::uint32_t uiBones = kBase + 0x40;
	std::uint16_t uiKeys = 2;
};

// Three bones in a row along x, one apart, of which the last is manual. "turn" loops and moves and turns
// the first bone; "Nod" is an overlay that plays once and only turns the second one.
Bytes MakeSkeleton(const SkeletonOptions& options = {})
{
	constexpr std::uint32_t kSequences = 0x40 + 3 * 0xB0;
	Bytes bytes;
	Append(bytes, std::int32_t{0});
	for (const std::int16_t value :
	     {std::int16_t{3}, options.iManualBones, std::int16_t{2}, std::int16_t{2}, std::int16_t{0}, std::int16_t{0}})
		Append(bytes, value);
	for (int i = 0; i < 10; ++i)
		Append(bytes, std::uint32_t{0});
	Append(bytes, options.uiBones);
	Append(bytes, kBase + kSequences);
	for (std::int16_t i = 0; i < 3; ++i)
	{
		TMatrix44 transform, inverse;
		transform.Identity();
		inverse.Identity();
		transform.SetTranslate(TVector3(static_cast<float>(i), 0.0f, 0.0f));
		inverse.SetTranslate(TVector3(static_cast<float>(-i), 0.0f, 0.0f));
		Append(bytes, TQuaternion(0.0f, 0.0f, 0.0f, 1.0f));
		Append(bytes, transform);
		Append(bytes, inverse);
		AppendName(bytes, i == 0 ? "Root" : i == 1 ? "Neck" : "Hat");
		Append(bytes, i == 0 ? options.iFirstParent : static_cast<std::int16_t>(i - 1));
		Append(bytes, static_cast<std::uint16_t>(i == 2));
		Append(bytes, TVector3(i == 0 ? 0.0f : 1.0f, 0.0f, 0.0f));
	}

	constexpr std::uint32_t kKeysSize = 4 + 2 * 8;
	constexpr std::uint32_t kSequenceSize = 0x20 + 3 * 4 + 3 * kKeysSize;
	constexpr std::uint32_t kFirst = kSequences + 2 * 4;
	Append(bytes, kBase + kFirst);
	Append(bytes, kBase + kFirst + kSequenceSize);
	for (std::uint32_t i = 0; i < 2; ++i)
	{
		const std::uint32_t start = kFirst + i * kSequenceSize;
		AppendName(bytes, i == 0 ? "turn" : "Nod");
		Append(bytes, i); // overlay
		Append(bytes, i); // once
		Append(bytes, std::uint32_t{3});
		Append(bytes, 2.0f);
		for (std::uint32_t bone = 0; bone < 3; ++bone)
			Append(bytes, kBase + start + 0x2C + bone * kKeysSize);
		for (std::uint32_t bone = 0; bone < 3; ++bone)
		{
			const bool animated = bone == i;
			Append(bytes, static_cast<std::uint16_t>(i == 1 ? (animated ? 0 : 2) : (animated ? 1 : 0)));
			Append(bytes, options.uiKeys);
			for (std::uint16_t key = 0; key < 2; ++key)
			{
				const auto index = static_cast<std::uint16_t>(animated ? key * options.uiKeyIndex : 0);
				Append(bytes, static_cast<float>(key) * 2.0f);
				Append(bytes, index);
				Append(bytes, index);
			}
		}
	}
	const auto size = static_cast<std::int32_t>(bytes.size());
	std::memcpy(bytes.data(), &size, sizeof(size));
	return bytes;
}

Bytes MakeModel(const Bytes& skeleton)
{
	Bytes bytes;
	Append(bytes, std::uint32_t{0x4C444D54});
	Append(bytes, std::uint32_t{0});
	Append(bytes, static_cast<std::uint32_t>(skeleton.size() + 0x30));
	const char library[16] = "Test";
	Append(bytes, library);
	Append(bytes, static_cast<std::uint32_t>(skeleton.size()));
	Append(bytes, kBase);
	for (const std::int32_t value : {2, 2, 0, 0, 0, 0}) // the number of keys and the first one
		Append(bytes, value);
	bytes.insert(bytes.end(), skeleton.begin(), skeleton.end());
	return bytes;
}

// From no rotation and no translation to a quarter turn around z and 4 along y.
Bytes MakeLibrary()
{
	Bytes bytes;
	Append(bytes, std::uint32_t{0x4C4B5054});
	Append(bytes, std::uint32_t{0});
	Append(bytes, std::uint32_t{0});
	const char name[16] = "Test";
	Append(bytes, name);
	for (const std::int32_t value : {2, 2, 0, 12, 16, 4, 2 * 12 + 2 * 16})
		Append(bytes, value);
	for (const float value : {0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 0.0f})
		Append(bytes, value);
	for (const float value : {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.70710678f, 0.70710678f})
		Append(bytes, value);
	return bytes;
}

TSkeleton* LoadSkeleton(const Bytes& bytes)
{
	return jpog::SkeletonLoader::Load(bytes.data(), static_cast<int>(bytes.size()), kBase, 2, 2);
}

// A folder with files that is deleted again.
class TemporaryFolder
{
public:
	TemporaryFolder() : m_oPath(fs::temp_directory_path() / "jpog_model_tests") { fs::create_directories(m_oPath); }
	~TemporaryFolder()
	{
		std::error_code error;
		fs::remove_all(m_oPath, error);
	}
	void Write(const char* name, const Bytes& bytes) const
	{
		std::ofstream file(m_oPath / name, std::ios::binary);
		file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	}
	const fs::path& Get() const { return m_oPath; }

private:
	fs::path m_oPath;
};

void NextFrame(TRenderInterface& renderer)
{
	renderer.BeginScene();
	renderer.EndScene();
}

class ModelRenderer : public SceneRenderer
{
public:
	TModel* CreateModel(const char* path, bool load) override
	{
		auto* model = new TestModel(m_fnLoad, m_fnDelete);
		if (model->Create(path, load))
			return model;
		model->Delete();
		return nullptr;
	}

	TestModel::LoadFunction m_fnLoad = [](TestModel& model, const char* path) { return model.LoadTMD(path); };
	TestModel::DeleteFunction m_fnDelete = [](TSkeleton* skeleton) { skeleton->Delete(); };
};

} // namespace

TEST_SUITE("TModel")
{
	TEST_CASE("a skeleton from a file")
	{
		TSkeleton* skeleton = LoadSkeleton(MakeSkeleton());
		REQUIRE(skeleton != nullptr);
		CHECK(skeleton->GetBoneCount() == 3);
		CHECK(skeleton->GetAutoBoneCount() == 2);
		CHECK(skeleton->GetManualBoneCount() == 1);
		CHECK(skeleton->GetSequenceCount() == 2);
		CHECK(skeleton->GetAnimationMaxCount() == 2);
		CHECK(skeleton->GetBoneID("NECK", 0) == 1);
		CHECK(skeleton->GetBoneID("Necklace", 4) == 1);
		CHECK(skeleton->GetBoneID("Tail", 0) == -1);
		CHECK(skeleton->GetBone("Tail", 0) == nullptr);
		CHECK(skeleton->GetBone("hat", 0)->IsManual());
		CHECK(skeleton->GetBone(0)->IsRoot());
		CHECK(skeleton->GetBone(2)->GetParent() == 1);
		CHECK(skeleton->GetSequence("tail", 0) == nullptr);
		TSkeletonSequence* turn = skeleton->GetSequence("Turn", 0);
		REQUIRE(turn == skeleton->GetSequence(0));
		CHECK(turn->IsLooping());
		CHECK(!turn->IsOverlay());
		CHECK(turn->GetLength() == 2.0f);
		CHECK(turn->GetBone(0)->IsTranslateAnimating());
		CHECK(turn->GetBone(0)->GetKeyCount() == 2);
		CHECK(turn->GetBone(0)->GetKey(1).fTime == 2.0f);
		CHECK(skeleton->GetSequence(1)->IsOverlay());
		CHECK(skeleton->GetSequence(1)->GetBone(0)->IsLocked());
		skeleton->Delete();
	}

	TEST_CASE("broken skeletons are refused")
	{
		Bytes bytes = MakeSkeleton();
		for (std::size_t size = 0; size < bytes.size(); size += 7)
		{
			INFO("size ", size);
			CHECK(LoadSkeleton(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size))) == nullptr);
		}
		SkeletonOptions options;
		options.iFirstParent = 0; // its own parent
		CHECK(LoadSkeleton(MakeSkeleton(options)) == nullptr);
		options = {};
		options.iManualBones = 4;
		CHECK(LoadSkeleton(MakeSkeleton(options)) == nullptr);
		options = {};
		options.uiKeyIndex = 2; // outside the library
		CHECK(LoadSkeleton(MakeSkeleton(options)) == nullptr);
		options = {};
		options.uiBones = kBase - 1;
		CHECK(LoadSkeleton(MakeSkeleton(options)) == nullptr);
		options = {};
		options.uiKeys = 0;
		CHECK(LoadSkeleton(MakeSkeleton(options)) == nullptr);
	}

	TEST_CASE("key pairs")
	{
		TSkeleton* skeleton = LoadSkeleton(MakeSkeleton());
		REQUIRE(skeleton != nullptr);
		TSkeletonSequenceBone& bone = *skeleton->GetSequence(0)->GetBone(0);
		unsigned short hint = 0;
		unsigned int from, to;
		CHECK(bone.GetKeyPair(0.5f, hint, from, to) == 0.25f);
		CHECK(from == 0);
		CHECK(to == 1);
		CHECK(bone.GetKeyPair(5.0f, hint, from, to) == 0.0f);
		CHECK(from == 1);
		CHECK(hint == 1);
		CHECK(bone.GetKeyPair(1.0f, hint, from, to) == 0.5f);
		CHECK(from == 0);
		CHECK(bone.GetKeyPair(-1.0f, hint, from, to) == 0.0f);
		CHECK(to == 0);
		skeleton->Delete();
	}

	TEST_CASE("playing sequences")
	{
		TemporaryFolder folder;
		folder.Write("model.tmd", MakeModel(MakeSkeleton()));
		folder.Write("test.tkl", MakeLibrary());
		Bytes broken = MakeModel(MakeSkeleton());
		broken[0] = 'X';
		folder.Write("broken.tmd", broken);
		LocalFiles files(folder.Get());
		SceneRenderer renderer;
		TKeyframeLibrary* library = renderer.GetKeyframeLibraryManager().LoadLibrary("local:test.tkl");
		REQUIRE(library != nullptr);

		auto* model = new TestModel();
		CHECK(!model->Create("local:missing.tmd", true));
		CHECK(!model->Load("local:broken.tmd"));
		CHECK(!model->IsLoaded());
		REQUIRE(model->Load("local:model.tmd"));
		CHECK(library->GetReferenceCount() == 1);
		TModelInstance* instance = model->CreateInstance();
		REQUIRE(instance != nullptr);
		CHECK(model->GetInstanceCount() == 1);
		CHECK(model->GetSkeleton()->GetInstanceCount() == 1);
		TSkeletonInstance* skeleton = instance->GetSkeletonInstance();
		CHECK(skeleton->AddAnimation(2, 1.0f, 0.0f) == nullptr);

		TAnimation* turn = skeleton->AddAnimation(0, 1.0f, 0.0f);
		REQUIRE(turn != nullptr);
		CHECK(skeleton->IsAnimating(0) == turn);
		CHECK(skeleton->AddAnimation(0, 2.0f, 0.0f) == turn);
		CHECK(turn->GetWeight() == 1.0f);
		CHECK(skeleton->GetActiveAnimationCount() == 1);
		NextFrame(renderer);
		instance->Update(3.0f); // half way in the second round
		CHECK(turn->GetTotalTime() == 3.0f);
		CHECK(turn->GetSeqTime() == 1.0f);
		instance->Update(3.0f); // still the same frame
		CHECK(turn->GetTotalTime() == 3.0f);
		skeleton->UpdateState();
		const TMatrix44 neck = skeleton->GetBoneTransformCurrent(1);
		CHECK(neck(3, 0) == doctest::Approx(0.70710678f)); // one along the root's x axis, turned by 45 degrees
		CHECK(neck(3, 1) == doctest::Approx(2.70710678f));
		CHECK(skeleton->GetBoneTransformCurrent(2)(3, 0) == 2.0f); // manual
		TMatrix44 direct;
		model->GetSkeleton()->GetBoneTransform(1, 0, 1.0f, direct);
		CHECK(direct(3, 1) == doctest::Approx(neck(3, 1)));

		TAnimation* nod = skeleton->AddManagedAnimation(1, 1.0f, 0.5f, 0.5f);
		CHECK(skeleton->GetOverlayAnimationCount() == 1);
		NextFrame(renderer);
		instance->Update(0.25f);
		CHECK(nod->GetWeight() == 0.5f);
		NextFrame(renderer);
		instance->Update(2.0f);
		CHECK(nod->GetMode() == TAnimation::MODE_ON);
		CHECK(nod->GetSeqTime() == 2.0f);
		NextFrame(renderer);
		instance->Update(0.0f);
		CHECK(nod->GetMode() == TAnimation::MODE_BLEND_OUT);
		NextFrame(renderer);
		instance->Update(1.0f);
		CHECK(skeleton->IsAnimating(1) == nullptr);
		CHECK(skeleton->GetOverlayAnimationCount() == 0);
		turn->RemoveAnimation(0.0f);
		CHECK(skeleton->GetActiveAnimationCount() == 0);

		instance->Delete();
		CHECK(model->GetInstanceCount() == 0);
		CHECK(model->GetSkeleton()->GetInstanceCount() == 0);
		model->Delete();
		CHECK(library->GetReferenceCount() == 0);
		renderer.GetKeyframeLibraryManager().UnloadLibrary(library);
	}

	TEST_CASE("models in a scene")
	{
		TemporaryFolder folder;
		folder.Write("model.tmd", MakeModel(MakeSkeleton()));
		folder.Write("test.tkl", MakeLibrary());
		LocalFiles files(folder.Get());
		ModelRenderer renderer;
		REQUIRE(renderer.CreateSystemResources());
		TKeyframeLibrary* library = renderer.GetKeyframeLibraryManager().LoadLibrary("local:test.tkl");
		REQUIRE(library != nullptr);
		auto* scene = static_cast<TScene*>(renderer.CreateResource(&TScene::m_sClass, "scene", nullptr));
		scene->Create();
		TViewport* viewport = scene->CreateViewport("view", nullptr, true);
		TCameraObject* camera = scene->GetDefaultCamera(TScene::DEFCAMERA_USER);
		camera->SetViewport(viewport);
		camera->SetNear(1.0f);
		camera->SetFar(101.0f);

		auto* file = static_cast<TGFXFileObject*>(renderer.CreateResource(&TGFXFileObject::m_sClass, "file", nullptr));
		char missing[] = "local:missing.tmd";
		char path[] = "local:model.tmd";
		CHECK(!file->Create(missing));
		REQUIRE(file->Create(path));
		TGFXFileInstanceObject* instance = file->CreateInstance("instance", scene);
		REQUIRE(instance->IsCreated());
		CHECK(instance->Parent() == instance->GetTransformObject());
		CHECK(instance->GetTransformObject()->Parent() == scene);
		CHECK(file->GetModel()->GetInstanceCount() == 1);

		const auto draw = [&](float distance)
		{
			instance->GetTransformObject()->SetTranslate(TVector3(0.0f, 0.0f, distance));
			s_aLog.clear();
			scene->Begin();
			scene->Render();
			scene->End();
			std::string name;
			for (const std::string& line : s_aLog)
			{
				if (line.rfind("model mesh ", 0) == 0)
					name = line.substr(11);
			}
			return name;
		};
		const auto alpha = [](float value)
		{
			std::vector<std::string> saved;
			saved.swap(s_aLog);
			LogBits("alpha ", value);
			const std::string line = s_aLog.back();
			saved.swap(s_aLog);
			return std::find(s_aLog.begin(), s_aLog.end(), line) != s_aLog.end();
		};
		CHECK(draw(11.0f) == "lod0");
		CHECK(alpha(0.9f));
		CHECK(draw(51.0f) == "lod1");
		CHECK(alpha(0.5f));
		CHECK(draw(91.0f) == "lod2");
		CHECK(draw(0.0f) == "lod0");
		CHECK(alpha(1.0f));
		CHECK(draw(102.0f).empty());
		CHECK(instance->EnableDistanceAlphaFade(false));
		CHECK(draw(102.0f) == "lod2");
		CHECK(instance->SetVisible(false));
		CHECK(draw(11.0f).empty());
		CHECK(!instance->SetVisible(true));

		instance->DestroyResource();
		renderer.FlushDyingResources();
		CHECK(file->GetModel()->GetInstanceCount() == 0);
		file->DestroyResource();
		renderer.FlushDyingResources();
		CHECK(library->GetReferenceCount() == 0);
		renderer.GetKeyframeLibraryManager().UnloadLibrary(library);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

// A short line for a lot of data.
void LogHash(const char* what, const void* data, std::size_t size)
{
	std::uint64_t hash = 14695981039346656037ull;
	for (std::size_t i = 0; i < size; ++i)
		hash = (hash ^ static_cast<const unsigned char*>(data)[i]) * 1099511628211ull;
	LogBits(what, hash);
}

Bytes ReadFile(const fs::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return Bytes(std::istreambuf_iterator<char>(file), {});
}

template <class T> T ReadAt(const Bytes& bytes, std::size_t offset)
{
	T value;
	REQUIRE(offset + sizeof(T) <= bytes.size());
	std::memcpy(&value, bytes.data() + offset, sizeof(T));
	return value;
}

// Two models have another format, which the original can't read either.
bool HasKnownFormat(const Bytes& bytes)
{
	return ReadAt<std::uint32_t>(bytes, 0x3C + 0x38) - ReadAt<std::uint32_t>(bytes, 0x20) == 0x40;
}

std::vector<fs::path> ModelFiles(const fs::path& folder)
{
	std::vector<fs::path> files;
	if (fs::is_directory(folder))
	{
		for (const auto& entry : fs::directory_iterator(folder))
		{
			if (entry.path().extension() == ".tmd")
				files.push_back(entry.path());
		}
	}
	return files;
}

TRenderInterface*& OriginalInterface()
{
	return *OriginalRender<TRenderInterface**>("?s_Interface@TRenderInterface@Toshi@@0PAV12@A");
}

void LogSkeleton(TSkeleton* skeleton)
{
	LogBits("size ", skeleton->GetSize());
	LogBits("counts ", *reinterpret_cast<const std::uint64_t*>(reinterpret_cast<const char*>(skeleton) + 4));
	LogHash("bones ", skeleton->GetBones(), static_cast<std::size_t>(skeleton->GetBoneCount()) * sizeof(TSkeletonBone));
	for (int i = 0; i < skeleton->GetSequenceCount(); ++i)
	{
		TSkeletonSequence* sequence = skeleton->GetSequence(i);
		LogHash("sequence ", sequence, sizeof(*sequence));
		for (int j = 0; j < skeleton->GetBoneCount(); ++j)
		{
			TSkeletonSequenceBone* bone = sequence->GetBone(j);
			LogHash("keys ", bone, sizeof(*bone) + bone->GetKeyCount() * sizeof(TAnimationTQKey));
		}
	}
}

// Changes one of the animations at random.
void ChangeAnimations(const Side& side, TSkeletonInstance* instance, InputGenerator& random)
{
	TSkeleton* skeleton = instance->GetSkeleton();
	const auto sequence = static_cast<short>(random.NextInt(0, skeleton->GetSequenceCount())); // one too many
	TAnimation* playing = side.Call(&TSkeletonInstance::IsAnimating,
	                                "?IsAnimating@TSkeletonInstance@Toshi@@QAEPAVTAnimation@2@F@Z", instance, sequence);
	const float weight = random.NextFloat(-0.2f, 1.2f);
	const float blendIn = random.NextInt(0, 1) == 0 ? 0.0f : random.NextFloat(0.0f, 0.5f);
	const float blendOut = random.NextInt(0, 2) == 0 ? 0.0f : random.NextFloat(0.01f, 0.5f);
	const int action = random.NextInt(0, playing == nullptr ? 2 : 10);
	switch (action)
	{
	case 0:
		side.Call(&TSkeletonInstance::AddAnimation, "?AddAnimation@TSkeletonInstance@Toshi@@QAEPAVTAnimation@2@FMM@Z",
		          instance, sequence, weight, blendIn);
		break;
	case 1:
		side.Call(&TSkeletonInstance::AddManagedAnimation,
		          "?AddManagedAnimation@TSkeletonInstance@Toshi@@QAEPAVTAnimation@2@FMMM@Z", instance, sequence, weight,
		          blendIn, 0.25f);
		break;
	case 2:
		side.Call(&TSkeletonInstance::AddAnimationFull,
		          "?AddAnimationFull@TSkeletonInstance@Toshi@@QAEPAVTAnimation@2@FMMMI@Z", instance, sequence, weight,
		          blendIn, 0.25f, static_cast<unsigned int>(random.NextInt(0, 1) * 8 + random.NextInt(0, 1) * 2));
		break;
	case 3:
		side.Call(&TAnimation::RemoveAnimation, "?RemoveAnimation@TAnimation@Toshi@@QAEXM@Z", playing, blendOut);
		break;
	case 4:
		LogBits("old speed ", side.Call(&TAnimation::SetSpeed, "?SetSpeed@TAnimation@Toshi@@QAEMM@Z", playing,
		                                random.NextFloat(-2.0f, 3.0f)));
		break;
	case 5:
		LogBits("old weight ",
		        side.Call(&TAnimation::SetWeight, "?SetWeight@TAnimation@Toshi@@QAEMM@Z", playing, weight));
		break;
	case 6:
		LogBits("old dest weight ", side.Call(&TAnimation::SetDestWeight, "?SetDestWeight@TAnimation@Toshi@@QAEMMM@Z",
		                                      playing, weight, blendIn));
		break;
	case 7:
		LogBits("old time ", side.Call(&TAnimation::SetTime, "?SetTime@TAnimation@Toshi@@QAEMM@Z", playing,
		                               random.NextFloat(-1.0f, 8.0f)));
		break;
	case 8:
		side.Call(&TAnimation::ChangeToManaged, "?ChangeToManaged@TAnimation@Toshi@@QAEXM@Z", playing, 0.2f);
		break;
	default:
		LogBits("old flag ", side.Call(&TAnimation::SetUpdateStateOnRemove,
		                               "?SetUpdateStateOnRemove@TAnimation@Toshi@@QAE_N_N@Z", playing, action == 9));
	}
}

void LogInstance(const Side& side, TSkeletonInstance* instance, InputGenerator& random)
{
	TSkeleton* skeleton = instance->GetSkeleton();
	LogBits("base ", instance->GetBaseAnimationCount());
	LogBits("overlay ", instance->GetOverlayAnimationCount());
	for (short i = 0; i < skeleton->GetSequenceCount(); ++i)
	{
		TAnimation* animation = instance->IsAnimating(i);
		if (animation == nullptr)
			continue;
		// Everything but the pointers and the two padding bytes at 0x12.
		LogHash("animation ", reinterpret_cast<const char*>(animation) + 0xC, 0x12 - 0xC);
		LogHash("times ", reinterpret_cast<const char*>(animation) + 0x14, 0x34 - 0x14);
		LogHash("hints ", animation->GetBones(),
		        static_cast<std::size_t>(skeleton->GetAutoBoneCount()) * sizeof(TAnimationBone));
	}
	const auto numBones = static_cast<std::size_t>(skeleton->GetAutoBoneCount());
	LogHash("pose ", instance->GetBones(), numBones * sizeof(TSkeletonInstanceBone));
	const int bone = random.NextInt(0, skeleton->GetBoneCount() - 1);
	LogBits("bone ",
	        side.Call(
	            static_cast<const TMatrix44& (TSkeletonInstance::*)(int)>(&TSkeletonInstance::GetBoneTransformCurrent),
	            "?GetBoneTransformCurrent@TSkeletonInstance@Toshi@@QAEABVTMatrix44@2@H@Z", instance, bone));
}

// Loads a model, plays its sequences and draws it. `seed` chooses what happens.
std::vector<std::string> RunModel(bool original, const std::string& name, const std::string& libraryName,
                                  unsigned int seed)
{
	const Side side(original);
	InputGenerator random(seed);
	ModelRenderer renderer;
	REQUIRE(renderer.CreateSystemResources());
	if (original)
	{
		OriginalInterface() = &renderer;
		renderer.m_fnLoad = [](TestModel& model, const char* path)
		{ return OriginalRender<Method<bool, const char*>>("?LoadTMD@TModel@Toshi@@IAE_NPBD@Z")(&model, path); };
		renderer.m_fnDelete = [](TSkeleton* skeleton)
		{ OriginalRender<Method<void>>("?Delete@TSkeleton@Toshi@@QAEXXZ")(skeleton); };
	}
	TKeyframeLibrary* library =
	    renderer.GetKeyframeLibraryManager().LoadLibrary(("local:" + libraryName + ".tkl").c_str());
	REQUIRE(library != nullptr);
	auto* scene = side.Create<TScene>(renderer, "scene", nullptr);
	scene->Create();
	TViewport* viewport =
	    side.Call(&TScene::CreateViewport, "?CreateViewport@TScene@Toshi@@QAEPAVTViewport@2@PBDPAVTResource@2@_N@Z",
	              scene, "view", nullptr, true);
	TCameraObject* camera =
	    side.Call(&TScene::GetDefaultCamera, "?GetDefaultCamera@TScene@Toshi@@QAEPAVTCameraObject@2@W4DEFCAMERA@12@@Z",
	              scene, TScene::DEFCAMERA_USER);
	side.Call(&TCameraObject::SetViewport, "?SetViewport@TCameraObject@Toshi@@QAEPAVTViewport@2@PAV32@@Z", camera,
	          viewport);
	s_aLog.clear();

	auto* file = side.Create<TGFXFileObject>(renderer, "file", nullptr);
	std::string path = "local:" + name;
	REQUIRE(file->Create(path.data()));
	auto* model = static_cast<TestModel*>(file->GetModel());
	LogSkeleton(model->GetSkeleton());
	TGFXFileInstanceObject* instance =
	    side.Call(&TGFXFileObject::CreateInstance,
	              "?CreateInstance@TGFXFileObject@Toshi@@QAEPAVTGFXFileInstanceObject@2@PBDPAVTResource@2@@Z", file,
	              "instance", scene);
	TSkeletonInstance* skeleton = instance->GetModelInstance()->GetSkeletonInstance();
	LogInstance(side, skeleton, random);
	LogHash("instance ", reinterpret_cast<const char*>(instance) + 0x40, 0x54 - 0x40);

	for (int frame = 0; frame < 24; ++frame)
	{
		NextFrame(renderer);
		if (frame % 6 == 0)
			RandomizeCamera(side, camera, random);
		if (frame % 2 == 0)
		{
			RandomizeTransform(
			    side,
			    side.Call(&TGFXFileInstanceObject::GetTransformObject,
			              "?GetTransformObject@TGFXFileInstanceObject@Toshi@@QAEPAVTTransformObject@2@XZ", instance),
			    random);
			model->SetRadius(random.NextInt(0, 2) == 0 ? 0.0f : random.NextFloat(0.0f, 100.0f));
			// The original chooses a LOD below 0 for a camera closer than its near plane and a short fade.
			const float start = random.NextInt(0, 2) == 0 ? 0.0f : random.NextFloat(1.0f, 100.0f);
			side.Call(&TGFXFileInstanceObject::SetFade, "?SetFade@TGFXFileInstanceObject@Toshi@@QAEXMM@Z", instance,
			          start, start == 0.0f ? 0.0f : start + random.NextFloat(40.0f, 100.0f));
			side.Call(&TGFXFileInstanceObject::EnableDistanceAlphaFade,
			          "?EnableDistanceAlphaFade@TGFXFileInstanceObject@Toshi@@QAE_N_N@Z", instance,
			          random.NextInt(0, 3) != 0);
			LogBits("was visible ", side.Call(&TGFXFileInstanceObject::SetVisible,
			                                  "?SetVisible@TGFXFileInstanceObject@Toshi@@QAE_N_N@Z", instance,
			                                  random.NextInt(0, 7) != 0));
			const signed char stages[] = {1, -1, 2, -1};
			const unsigned char alphas[] = {128, 200, 3, 4};
			side.Call(&TGFXFileInstanceObject::SetTextureStages,
			          "?SetTextureStages@TGFXFileInstanceObject@Toshi@@QAEXCCCC@Z", instance, stages[0], stages[1],
			          stages[2], stages[3]);
			side.Call(&TGFXFileInstanceObject::SetTextureAlphas,
			          "?SetTextureAlphas@TGFXFileInstanceObject@Toshi@@QAEXEEEE@Z", instance, alphas[0], alphas[1],
			          alphas[2], alphas[3]);
		}
		ChangeAnimations(side, skeleton, random);
		ChangeAnimations(side, skeleton, random);
		side.Call(&TScene::Begin, "?Begin@TScene@Toshi@@QAE_NXZ", scene);
		side.Call(&TScene::Update, "?Update@TScene@Toshi@@QAE_NM@Z", scene, random.NextFloat(0.0f, 0.4f));
		side.Call(&TScene::Render, "?Render@TScene@Toshi@@QAE_NXZ", scene);
		side.Call(&TScene::End, "?End@TScene@Toshi@@QAE_NXZ", scene);
		if (frame % 3 != 0) // also when it wasn't drawn
			side.Call(&TSkeletonInstance::UpdateState, "?UpdateState@TSkeletonInstance@Toshi@@QAEXXZ", skeleton);
		LogInstance(side, skeleton, random);

		TMatrix44 transform;
		const int sequence = random.NextInt(0, model->GetSkeleton()->GetSequenceCount() - 1);
		side.Call(&TSkeleton::GetBoneTransform, "?GetBoneTransform@TSkeleton@Toshi@@QAEXHHMAAVTMatrix44@2@@Z",
		          model->GetSkeleton(), random.NextInt(0, model->GetSkeleton()->GetAutoBoneCount() - 1), sequence,
		          random.NextFloat(-1.0f, 5.0f), transform);
		LogBits("transform ", transform);
	}
	const std::vector<std::string> log = s_aLog;

	instance->DestroyResource();
	renderer.FlushDyingResources();
	CHECK(model->GetInstanceCount() == 0);
	file->DestroyResource();
	scene->DestroyResource();
	renderer.FlushDyingResources();
	CHECK(library->GetReferenceCount() == 0);
	renderer.GetKeyframeLibraryManager().UnloadLibrary(library);
	if (original)
		OriginalInterface() = nullptr;
	return log;
}

} // namespace

TEST_SUITE("TModel (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("the game's models")
	{
		const fs::path folder = OriginalModuleDirectory() / "Data" / "Models";
		const std::vector<fs::path> paths = ModelFiles(folder);
		if (paths.empty())
		{
			MESSAGE("no .tmd files, skipped");
			return;
		}
		const OriginalLocalFiles originalFiles(folder);
		LocalFiles files(folder);
		const GamePrecisionScope precision;
		std::size_t drawn = 0;
		int unknown = 0;
		unsigned int seed = 0;
		for (const fs::path& path : paths)
		{
			const std::string name = path.filename().string();
			INFO(name);
			const Bytes bytes = ReadFile(path);
			if (!HasKnownFormat(bytes))
			{
				++unknown;
				TestModel model;
				CHECK(!model.LoadTMD(("local:" + name).c_str()));
				continue;
			}
			const std::string library(reinterpret_cast<const char*>(bytes.data()) + 0xC);
			++seed;
			const std::vector<std::string> theirs = RunModel(true, name, library, seed);
			const std::vector<std::string> ours = RunModel(false, name, library, seed);
			REQUIRE(theirs.size() == ours.size());
			for (std::size_t i = 0; i < ours.size(); ++i)
			{
				if (theirs[i] != ours[i])
				{
					INFO("line ", i);
					REQUIRE(theirs[i] == ours[i]);
				}
				drawn += ours[i].rfind("model mesh ", 0) == 0 ? 1 : 0;
			}
		}
		CHECK(unknown == 2);
		MESSAGE("models: ", seed, ", drawn: ", drawn);
		CHECK(drawn > 500);
	}

	TEST_CASE("relocating a skeleton in memory")
	{
		for (const fs::path& path : ModelFiles(OriginalModuleDirectory() / "Data" / "Models"))
		{
			INFO(path.filename().string());
			const Bytes bytes = ReadFile(path);
			if (!HasKnownFormat(bytes))
				continue;
			const auto size = ReadAt<std::uint32_t>(bytes, 0x1C);
			const auto base = ReadAt<std::uint32_t>(bytes, 0x20);
			std::vector<std::uint32_t> theirs((size + 3) / 4);
			std::memcpy(theirs.data(), bytes.data() + 0x3C, size);
			std::vector<std::uint32_t> ours = theirs;
			auto* a = reinterpret_cast<TSkeleton*>(theirs.data());
			auto* b = reinterpret_cast<TSkeleton*>(ours.data());
			CHECK(OriginalRender<Method<bool, unsigned int>>("?Create@TSkeleton@Toshi@@QAE_NI@Z")(a, base));
			CHECK(b->Create(base));
			const auto offset = [](const void* pointer, const void* start)
			{ return static_cast<const char*>(pointer) - static_cast<const char*>(start); };
			CHECK(offset(a->GetBones(), a) == offset(b->GetBones(), b));
			CHECK(offset(a->GetSequences(), a) == offset(b->GetSequences(), b));
			bool same = true;
			for (int i = 0; i < b->GetSequenceCount(); ++i)
			{
				same = same && offset(a->GetSequence(i), a) == offset(b->GetSequence(i), b);
				for (int j = 0; j < b->GetBoneCount(); ++j)
					same = same && offset(a->GetSequence(i)->GetBone(j), a) == offset(b->GetSequence(i)->GetBone(j), b);
			}
			CHECK(same);
		}
	}
}

#endif

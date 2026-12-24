#include "render/GameFiles.h"
#include "render/SceneFixtures.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TAABox.h"
#include "toshi/render/TDImp.h"
#include "toshi/render/TSkeleton.h"

#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

void AppendBlock(Bytes& bytes, const char* name)
{
	bytes.insert(bytes.end(), name, name + 5);
}

void AppendName(Bytes& bytes, const std::string& name)
{
	char buffer[15] = {};
	std::memcpy(buffer, name.c_str(), std::min<std::size_t>(name.size(), 14));
	Append(bytes, buffer);
}

void AppendBone(Bytes& bytes, std::uint32_t type, const std::string& name, const std::string& parent,
                const TQuaternion& rotation, const TVector3& translation)
{
	AppendBlock(bytes, "BONE");
	Append(bytes, type);
	AppendName(bytes, name);
	AppendName(bytes, parent);
	Append(bytes, rotation);
	Append(bytes, translation);
}

struct Vertex
{
	float afValues[8]; // position, normal, UV
	float afWeights[4];
	std::uint8_t auiBones[4];
};

void AppendVertex(Bytes& bytes, const Vertex& vertex, bool boneNumbers)
{
	Append(bytes, vertex.afValues);
	Append(bytes, vertex.afWeights);
	if (boneNumbers)
		Append(bytes, vertex.auiBones);
}

// "Root" with the children "Arm", which moves, and "Hat", which doesn't, and an unused node on the arm. One
// triangle uses all four of them.
Bytes MakeImport(std::size_t* skeletonEnd = nullptr)
{
	Bytes bytes;
	AppendBlock(bytes, "MSE2");
	for (const float value : {1.0f, 2.0f, 3.0f, 4.0f}) // centre and radius
		Append(bytes, value);
	Append(bytes, std::uint32_t{1});
	Append(bytes, std::uint32_t{0});
	AppendBlock(bytes, "PRMS");
	Append(bytes, std::uint32_t{1});
	AppendBlock(bytes, "MATL");
	Append(bytes, std::uint32_t{2}); // 2 x 1 pixels
	Append(bytes, std::uint32_t{1});
	Append(bytes, std::uint32_t{0xF800001F});
	AppendBlock(bytes, "SMSH");
	for (const std::uint32_t value : {0u, 1u, 3u, 3u, 4u})
		Append(bytes, value);
	for (const char* name : {"Root", "Arm", "@@Null", "Hat"})
		AppendName(bytes, name);
	AppendBlock(bytes, "IAUX");
	Append(bytes, std::uint32_t{3});
	Append(bytes, std::uint32_t{3});
	for (const std::uint32_t bone : {0u, 1u, 2u, 3u})
		Append(bytes, bone);
	for (const std::uint16_t index : {std::uint16_t{0}, std::uint16_t{1}, std::uint16_t{2}})
		Append(bytes, index);
	for (int i = 0; i < 3; ++i)
		AppendVertex(bytes, {{static_cast<float>(i), 0, 0, 0, 0, 1, 0, 0}, {0.5f, 0.5f, 0, 0}, {}}, false);

	const TQuaternion none(0.0f, 0.0f, 0.0f, 1.0f);
	const TVector3 zero(0.0f, 0.0f, 0.0f);
	AppendBlock(bytes, "SKEL");
	Append(bytes, std::uint32_t{4});
	AppendBone(bytes, 2, "Root", "", none, zero);
	AppendBone(bytes, 0, "Hat", "Root", none, TVector3(0.0f, 9.0f, 0.0f));
	AppendBone(bytes, 0, "Arm", "Root", none, TVector3(1.0f, 0.0f, 0.0f));
	AppendBone(bytes, 1, "@@Null", "Arm", none, zero);
	if (skeletonEnd != nullptr)
		*skeletonEnd = bytes.size();

	AppendBlock(bytes, "SSET");
	Append(bytes, std::uint32_t{1});
	AppendBlock(bytes, "ASE2");
	AppendName(bytes, "wave");
	Append(bytes, std::uint16_t{1}); // once
	Append(bytes, std::uint32_t{2});
	Append(bytes, 2.0f);
	for (int bone = 0; bone < 2; ++bone)
	{
		AppendBlock(bytes, "SKE2");
		AppendName(bytes, bone == 0 ? "ARM" : "Hat");
		Append(bytes, std::uint32_t{3});
		Append(bytes, static_cast<std::uint8_t>(bone == 0)); // locked
		for (const std::int16_t value : {std::int16_t{0}, std::int16_t{256}, std::int16_t{0}})
			Append(bytes, value);
		AppendBlock(bytes, bone == 0 ? "PKEY" : "PQKE");
		for (int key = 0; key < 3; ++key)
		{
			Append(bytes, static_cast<std::uint16_t>(key * 0x4000));
			for (const std::int16_t value : {std::int16_t{0}, std::int16_t{0}, std::int16_t{0}, std::int16_t{0x4000}})
				Append(bytes, value);
			if (bone == 0)
			{
				for (const int value : {256, key * 512, 0})
					Append(bytes, static_cast<std::int16_t>(value));
			}
		}
	}
	return bytes;
}

template <class List> auto Get(List& list, int index)
{
	auto* node = list.Begin();
	for (int i = 0; i < index; ++i)
		node = node->Next();
	return node;
}

} // namespace

TEST_SUITE("TDImp")
{
	TEST_CASE("importing a model")
	{
		TemporaryFolder folder("jpog_import_tests");
		folder.Write("model.tdi", MakeImport());
		LocalFiles files(folder.Get());
		TDImp import;
		CHECK(!import.Create("local:missing.tdi"));
		REQUIRE(import.Create("local:model.tdi"));
		CHECK(import.GetBoundingCenter() == TVector3(1.0f, 2.0f, 3.0f));
		CHECK(import.GetBoundingRadius() == 4.0f);
		REQUIRE(import.GetLODCount() == 1);
		REQUIRE(import.GetSkinMeshList(0)->Count() == 1);

		TDImp::TSkinMesh* mesh = import.GetSkinMeshList(0)->Begin();
		CHECK(mesh->GetNumBones() == 4);
		CHECK(std::string(mesh->GetBoneNames() + 15) == "Arm");
		const TDImp::TDImpMaterial* material = mesh->GetMaterial();
		CHECK(material->GetImageFormat() == 2);
		CHECK(material->GetImageBytes() == 4);
		CHECK(static_cast<const unsigned char*>(material->GetImage())[0] == 0x1F);
		CHECK(material->GetCodebook() == nullptr);

		// The bones that never move come last, and those that do nothing are gone.
		TNodeList<TDImp::TBone>& bones = *import.GetSkeleton()->GetBoneList();
		REQUIRE(bones.Count() == 3);
		CHECK(import.GetManualCount() == 1);
		CHECK(std::string(Get(bones, 0)->GetName()) == "Root");
		CHECK(std::string(Get(bones, 1)->GetName()) == "Arm");
		CHECK(std::string(Get(bones, 2)->GetName()) == "Hat");
		CHECK(Get(bones, 2)->IsManual());
		CHECK(Get(bones, 0)->HasChildren());
		CHECK(Get(bones, 2)->GetIndex() == 1);
		CHECK(import.GetManualRemapTable()[2] == 1);
		CHECK(import.GetManualRemapTableInverse()[1] == 2);

		TDImp::TSubMesh* subMesh = mesh->GetSubMeshList()->Begin();
		unsigned int numIndices, numVertices, vertexBones[4];
		subMesh->GetDimensions(numIndices, numVertices, vertexBones);
		CHECK(numIndices == 3);
		CHECK(numVertices == 3);
		CHECK(vertexBones[0] == 0);
		CHECK(vertexBones[1] == 0); // the hat's vertices belong to its parent
		CHECK(vertexBones[2] == 1);
		CHECK(vertexBones[3] == 1);
		CHECK(subMesh->GetIndices()[2] == 2);
		CHECK(subMesh->GetVertices()[2].afPosition[0] == 2.0f);
		CHECK(import.ComputeBoneBox(nullptr, nullptr, false));

		REQUIRE(import.GetSequenceSet()->Count() == 1);
		TDBase::TSequence* wave = import.GetSequenceSet()->Begin();
		CHECK(std::string(wave->GetSeqName()) == "wave");
		CHECK(!wave->IsLooping());
		TNodeList<TDBase::TKeySequence>& keySequences = wave->GetKeySeqs();
		REQUIRE(keySequences.Count() == 3);
		TDBase::TKeySequence* arm = Get(keySequences, 2);
		CHECK(std::string(arm->GetAssociatedBoneName()) == "ARM");
		CHECK(arm->IsTranslateAnimating());
		CHECK(arm->IsLocked());
		CHECK(arm->GetNumKeys() == 3);
		CHECK(Get(arm->GetKeys(), 2)->GetTime() == 2.0f);
		CHECK(Get(arm->GetKeys(), 2)->GetTranslation().y == 4.0f);
		TDBase::TKeyFrame key;
		arm->GenerateKey(key, 0.5f);
		CHECK(key.GetTranslation().y == 1.0f);
		arm->GenerateExportCloseKey(key, 0.75f);
		CHECK(key.GetTime() == 1.0f);

		for (const unsigned int alignment : {0u, 32u})
		{
			TSkeleton* skeleton = TSkeleton::Create(&import, alignment);
			REQUIRE(skeleton != nullptr);
			CHECK(skeleton->GetBoneCount() == 3);
			CHECK(skeleton->GetAutoBoneCount() == 2);
			CHECK(skeleton->GetBone("hat", 0)->IsManual());
			CHECK(skeleton->GetBone(2)->GetParent() == 0);
			REQUIRE(skeleton->GetSequenceCount() == 1);
			CHECK(skeleton->GetSequence(0)->GetLength() == 2.0f);
			CHECK(skeleton->GetSequence(0)->IsOverlay());
			TMatrix44 transform;
			skeleton->GetBoneTransform(1, 0, 1.5f, transform);
			CHECK(transform(3, 0) == 1.0f);
			CHECK(transform(3, 1) == 3.0f);
			TKeyframeLibrary* library = skeleton->GetKeyLibraryInstance().GetLibrary();
			CHECK(library->GetTCount() == 3);
			skeleton->Delete();
			library->Delete();
		}
	}

	TEST_CASE("broken files")
	{
		TemporaryFolder folder("jpog_import_tests");
		std::size_t skeletonEnd;
		const Bytes bytes = MakeImport(&skeletonEnd);
		LocalFiles files(folder.Get());
		for (std::size_t size = 0; size < bytes.size(); ++size)
		{
			folder.Write("broken.tdi", Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)));
			TDImp import;
			INFO("size ", size);
			CHECK(import.Create("local:broken.tdi") == (size >= skeletonEnd));
		}
		// Every number of the file in turn.
		for (std::size_t offset = 5; offset + 4 <= skeletonEnd; ++offset)
		{
			Bytes changed = bytes;
			std::memset(changed.data() + offset, 0xFF, 4);
			folder.Write("broken.tdi", changed);
			TDImp import;
			if (import.Create("local:broken.tdi"))
			{
				import.ComputeBoneBox(nullptr, nullptr, false);
				if (TSkeleton* skeleton = TSkeleton::Create(&import, 0))
				{
					TKeyframeLibrary* library = skeleton->GetKeyLibraryInstance().GetLibrary();
					skeleton->Delete();
					library->Delete();
				}
			}
		}
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

// The original's object or ours.
class ImportSide
{
public:
	explicit ImportSide(bool original) : m_bOriginal(original), m_oSide(original)
	{
		if (original)
			OriginalRender<Method<void>>("??0TDImp@Toshi@@QAE@XZ")(m_aMemory);
		else
			new (m_aMemory) TDImp();
	}
	~ImportSide()
	{
		if (m_bOriginal)
			OriginalModule::TRenderInterface().Get<Method<void>>("??1TDImp@Toshi@@QAE@XZ")(m_aMemory);
		else
			Get()->~TDImp();
	}
	ImportSide(const ImportSide&) = delete;
	ImportSide& operator=(const ImportSide&) = delete;

	TDImp* Get() { return reinterpret_cast<TDImp*>(m_aMemory); }
	const Side& GetSide() const { return m_oSide; }
	bool IsOriginal() const { return m_bOriginal; }

private:
	void* m_aMemory[sizeof(TDImp) / sizeof(void*)] = {};
	bool m_bOriginal;
	Side m_oSide;
};

struct RandomBone
{
	std::string szName;
	bool bStill; // all its keys are nearly the same
	TQuaternion oRotation;
	TVector3 oTranslation;
};

std::string RandomCase(InputGenerator& random, std::string name)
{
	for (char& c : name)
	{
		if (random.NextInt(0, 3) == 0)
			c = static_cast<char>(std::isupper(c) ? std::tolower(c) : std::toupper(c));
	}
	return name;
}

TQuaternion RandomRotation(InputGenerator& random)
{
	return {RandomVector(random, 1.0f), random.NextFloat(-3.0f, 3.0f)};
}

void AppendMaterial(Bytes& bytes, InputGenerator& random)
{
	AppendBlock(bytes, "MATL");
	const auto pixels = [&](unsigned int count)
	{
		for (unsigned int i = 0; i < count; ++i)
			Append(bytes, static_cast<std::uint8_t>(random.NextInt(0, 255)));
	};
	const auto width = static_cast<std::uint32_t>(random.NextInt(0, 7));
	const auto height = static_cast<std::uint32_t>(random.NextInt(0, 7));
	switch (random.NextInt(0, 3))
	{
	case 0:
	{
		Append(bytes, std::uint32_t{0x80000001});
		const char name[32] = "material";
		Append(bytes, name);
		break;
	}
	case 1:
		Append(bytes, width);
		Append(bytes, height);
		pixels(width * height * 2);
		break;
	default:
	{
		const auto format = static_cast<std::uint32_t>(random.NextInt(0, 14));
		const auto codebookFormat = static_cast<std::uint32_t>(random.NextInt(0, 3));
		const auto codebookSize = static_cast<std::uint32_t>(random.NextInt(0, 9));
		for (const std::uint32_t value : {0x80000000, format, width, height, codebookFormat, codebookSize})
			Append(bytes, value);
		const unsigned int size = width * height;
		const unsigned int sizes[15] = {
		    size * 4, size * 3, size * 2,       size, (size + 1) / 2, (width / 2) * (height / 2), 0, 0, 0, 0, 0,
		    0,        size,     (size + 1) / 2, 0};
		pixels(sizes[format]);
		pixels(codebookFormat > 2 ? 0 : codebookSize * (4 - codebookFormat) * (format == 5 ? 4 : 1));
	}
	}
}

void AppendSubMesh(Bytes& bytes, InputGenerator& random, int numBones)
{
	const bool boneNumbers = random.NextInt(0, 1) == 0;
	const int numSubMeshBones = boneNumbers ? random.NextInt(1, 9) : 4;
	const int numIndices = random.NextInt(0, 12);
	const int numVertices = random.NextInt(1, 9);
	AppendBlock(bytes, boneNumbers ? "IAPX" : "IAUX");
	Append(bytes, static_cast<std::uint32_t>(numIndices));
	Append(bytes, static_cast<std::uint32_t>(numVertices));
	if (boneNumbers)
		Append(bytes, static_cast<std::uint32_t>(numSubMeshBones));
	for (int i = 0; i < numSubMeshBones; ++i)
		Append(bytes, static_cast<std::int32_t>(random.NextInt(-1, numBones - 1)));
	for (int i = 0; i < numIndices; ++i)
		Append(bytes, static_cast<std::uint16_t>(random.NextInt(0, numVertices - 1)));
	for (int i = 0; i < numVertices; ++i)
	{
		Vertex vertex;
		for (float& value : vertex.afValues)
			value = random.NextFloat(-10.0f, 10.0f);
		for (int j = 0; j < 4; ++j)
		{
			vertex.afWeights[j] = random.NextFloat(-1.0f, 1.0f);
			vertex.auiBones[j] = static_cast<std::uint8_t>(random.NextInt(0, numSubMeshBones - 1));
		}
		AppendVertex(bytes, vertex, boneNumbers);
	}
}

void AppendKeySequence(Bytes& bytes, InputGenerator& random, const RandomBone& bone, bool packed)
{
	const int format = packed ? random.NextInt(0, 4) : 0; // KEYF, KEY1, QKEY, PKEY, PQKE
	const int count = random.NextInt(0, 6);
	const TVector3 step = bone.bStill ? TVector3(0.0f, 0.0f, 0.0f) : RandomVector(random, random.NextFloat(0.0f, 0.1f));
	const auto translation = [&](int key)
	{
		const auto factor = static_cast<float>(key);
		return TVector3(bone.oTranslation.x + step.x * factor, bone.oTranslation.y + step.y * factor,
		                bone.oTranslation.z + step.z * factor);
	};
	const auto packTranslation = [&](const TVector3& value)
	{
		for (const float component : {value.x, value.y, value.z})
			Append(bytes, static_cast<std::int16_t>(component * 256.0f));
	};
	AppendBlock(bytes, format < 1 ? "SKEY" : format < 3 ? "SKE1" : "SKE2");
	AppendName(bytes, RandomCase(random, bone.szName));
	Append(bytes, static_cast<std::uint32_t>(count));
	Append(bytes, static_cast<std::uint8_t>(random.NextInt(0, 3) == 0 ? 7 : 0));
	if (format >= 1)
		packTranslation(bone.oTranslation);
	if (format >= 3)
		AppendBlock(bytes, format == 3 ? "PKEY" : "PQKE");
	for (int i = 0; i < count; ++i)
	{
		TQuaternion rotation = bone.bStill ? bone.oRotation : RandomRotation(random);
		rotation.x += random.NextFloat(0.0f, 0.0004f);
		TVector3 position = translation(i);
		position.y += random.NextFloat(0.0f, 0.004f);
		if (format < 3)
			AppendBlock(bytes, format == 0 ? "KEYF" : format == 1 ? "KEY1" : "QKEY");
		if (format == 0)
		{
			Append(bytes, static_cast<float>(i) * 0.3f);
			Append(bytes, rotation);
			Append(bytes, position);
			continue;
		}
		Append(bytes, static_cast<std::uint16_t>(i * 5000));
		for (const float component : {rotation.x, rotation.y, rotation.z, rotation.w})
			Append(bytes, static_cast<std::int16_t>(component * 16384.0f));
		if (format == 1 || format == 3)
			packTranslation(position);
	}
}

Bytes RandomImport(InputGenerator& random)
{
	Bytes bytes;
	const int numBones = random.NextInt(1, 12);
	const bool centre = random.NextInt(0, 1) == 0;
	AppendBlock(bytes, centre ? "MSE2" : "MSET");
	if (centre)
		Append(bytes, RandomVector(random, 10.0f));
	Append(bytes, random.NextFloat(0.0f, 10.0f));
	const int numMeshes = random.NextInt(0, 2);
	const int numMoreMeshes = random.NextInt(0, 1);
	Append(bytes, static_cast<std::uint32_t>(numMeshes));
	Append(bytes, static_cast<std::uint32_t>(numMoreMeshes));
	const int numLODs = random.NextInt(0, 3);
	for (int i = 0; i < numMeshes + numMoreMeshes; ++i)
	{
		AppendBlock(bytes, "PRMS");
		Append(bytes, static_cast<std::uint32_t>(numLODs));
		for (int lod = 0; lod < numLODs; ++lod)
		{
			AppendMaterial(bytes, random);
			AppendBlock(bytes, random.NextInt(0, 1) == 0 ? "SMSH" : "SMPX");
			const int numSubMeshes = random.NextInt(0, 3);
			const int numMeshBones = random.NextInt(1, 3);
			for (const int value : {random.NextInt(0, 3), numSubMeshes, 11, 22, numMeshBones})
				Append(bytes, static_cast<std::uint32_t>(value));
			for (int bone = 0; bone < numMeshBones; ++bone)
				AppendName(bytes, "Bone" + std::to_string(bone));
			for (int subMesh = 0; subMesh < numSubMeshes; ++subMesh)
				AppendSubMesh(bytes, random, numBones);
		}
	}

	std::vector<RandomBone> bones;
	AppendBlock(bytes, "SKEL");
	Append(bytes, static_cast<std::uint32_t>(numBones));
	for (int i = 0; i < numBones; ++i)
	{
		const int kind = random.NextInt(0, 7);
		RandomBone bone;
		bone.szName = (kind <= 1 ? "@@Bone" : kind == 2 ? "PathHook" : "Bone") + std::to_string(i);
		bone.bStill = random.NextInt(0, 2) != 0;
		bone.oRotation = RandomRotation(random);
		bone.oTranslation = RandomVector(random, 10.0f);
		if (kind == 0)
		{
			bone.oRotation = TQuaternion(0.0f, 0.0f, 0.0f, 1.0f);
			bone.oTranslation = TVector3(0.0f, 0.0f, 0.0f);
		}
		const bool root = i == 0 || random.NextInt(0, 9) == 0;
		const std::string parent =
		    root ? "" : RandomCase(random, bones[static_cast<std::size_t>(random.NextInt(0, i - 1))].szName);
		AppendBone(bytes, root ? 2u : static_cast<std::uint32_t>(random.NextInt(0, 1)), bone.szName, parent,
		           bone.oRotation, bone.oTranslation);
		bones.push_back(bone);
	}

	const int numSequences = random.NextInt(0, 10);
	AppendBlock(bytes, "SSET");
	Append(bytes, static_cast<std::uint32_t>(numSequences));
	for (int i = 0; i < numSequences; ++i)
	{
		std::vector<RandomBone> animated;
		for (const RandomBone& bone : bones)
		{
			if (random.NextInt(0, 3) != 0)
				animated.insert(animated.begin() + random.NextInt(0, static_cast<int>(animated.size())), bone);
		}
		if (random.NextInt(0, 3) == 0)
			animated.push_back({"Nobody", false, RandomRotation(random), RandomVector(random, 1.0f)});
		const int format = random.NextInt(0, 2);
		AppendBlock(bytes, format == 0 ? "ASEQ" : format == 1 ? "ASE1" : "ASE2");
		AppendName(bytes, "sequence" + std::to_string(i));
		if (format == 2)
			Append(bytes, static_cast<std::uint16_t>(random.NextInt(0, 3)));
		Append(bytes, static_cast<std::uint32_t>(animated.size()));
		if (format != 0)
			Append(bytes, random.NextFloat(0.1f, 5.0f));
		for (const RandomBone& bone : animated)
			AppendKeySequence(bytes, random, bone, format != 0);
	}
	return bytes;
}

void LogText(const char* what, const char* text)
{
	s_aLog.push_back(std::string(what) + text);
}

void LogKey(TDBase::TKeyFrame& key)
{
	LogBits("key time ", key.GetTime());
	LogBits("key rotation ", key.GetRotation());
	LogBits("key translation ", key.GetTranslation());
}

template <class T> void LogArray(const char* what, const T* data, std::size_t count)
{
	LogBits(what, count);
	for (std::size_t i = 0; i < count; ++i)
		LogBits(" ", data[i]);
}

void LogMeshes(TDImp& import)
{
	for (unsigned int lod = 0; lod < import.GetLODCount(); ++lod)
	{
		TNodeList<TDImp::TSkinMesh>& meshes = *import.GetSkinMeshList(lod);
		for (TDImp::TSkinMesh* mesh = meshes.Begin(); mesh != meshes.End(); mesh = mesh->Next())
		{
			unsigned int dimensions[4];
			mesh->GetDimensions(dimensions[0], dimensions[1], dimensions[2], dimensions[3]);
			LogBits("mesh ", dimensions);
			LogBits("mesh type ", mesh->GetMeshType());
			LogArray("bone names ", mesh->GetBoneNames(), mesh->GetNumBones() * 15);
			TDImp::TDImpMaterial* material = mesh->GetMaterial();
			const unsigned int values[] = {material->GetFlags(),        material->GetImageFormat(),
			                               material->GetWidth(),        material->GetHeight(),
			                               material->GetImageBytes(),   material->GetCodebookFormat(),
			                               material->GetCodebookSize(), material->GetCodebookBytes()};
			LogBits("material ", values);
			if (material->GetFlags() != 0)
				LogText("name ", material->GetName());
			LogArray("image ", static_cast<unsigned char*>(material->GetImage()), material->GetImageBytes());
			LogArray("codebook ", static_cast<unsigned char*>(material->GetCodebook()), material->GetCodebookBytes());
			TNodeList<TDImp::TSubMesh>& subMeshes = *mesh->GetSubMeshList();
			for (TDImp::TSubMesh* subMesh = subMeshes.Begin(); subMesh != subMeshes.End(); subMesh = subMesh->Next())
			{
				std::uint32_t raw[sizeof(TDImp::TSubMesh) / 4]; // the number of bones has no accessor
				std::memcpy(raw, subMesh, sizeof(raw));
				LogBits("sub mesh ", raw[9]);
				LogArray("bones ", reinterpret_cast<const std::uint32_t*>(raw[6]), raw[5]);
				LogArray("indices ", subMesh->GetIndices(), raw[3]);
				LogArray("vertices ", reinterpret_cast<const unsigned char*>(subMesh->GetVertices()), raw[4] * 0x30);
			}
		}
	}
}

void LogBones(TDImp& import)
{
	TNodeList<TDImp::TBone>& bones = *import.GetSkeleton()->GetBoneList();
	for (TDImp::TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next())
	{
		LogText("bone ", bone->GetName());
		LogText("parent name ", bone->GetParentName());
		// The original only sets the parent of first children, and of bones without children.
		bool first = true;
		bool found = false;
		for (TDImp::TBone* other = bones.Begin(); other != bones.End(); other = other->Next())
		{
			found = found || TSystem::StringCompareNoCase(other->GetName(), bone->GetParentName(), -1) == 0;
			if (other->GetIndex() < bone->GetIndex() &&
			    TSystem::StringCompareNoCase(other->GetParentName(), bone->GetParentName(), -1) == 0)
				first = false;
		}
		if (!bone->HasChildren() || (first && found))
			LogText("parent ", bone->GetParent() != nullptr ? bone->GetParent()->GetName() : "none");
		LogBits("type ", bone->GetType());
		LogBits("index ", bone->GetIndex());
		LogBits("index 2 ", bone->GetIndex2());
		LogBits("manual ", bone->IsManual());
		LogBits("hook ", bone->IsPathHook());
		LogBits("children ", bone->HasChildren());
		TQuaternion rotation;
		TVector4 translation;
		bone->GetPose(rotation, translation);
		LogBits("rotation ", rotation);
		LogBits("translation ", translation);
	}
	LogBits("manual bones ", import.GetManualCount());
	LogArray("table ", import.GetManualRemapTable(), static_cast<std::size_t>(bones.Count()));
	LogArray("inverse ", import.GetManualRemapTableInverse(), static_cast<std::size_t>(bones.Count()));
}

void LogSequences(ImportSide& side, InputGenerator& random)
{
	using KeySequence = TDBase::TKeySequence;
	TNodeList<TDBase::TSequence>& sequences = *side.Get()->GetSequenceSet();
	for (TDBase::TSequence* sequence = sequences.Begin(); sequence != sequences.End(); sequence = sequence->Next())
	{
		LogText("sequence ", sequence->GetSeqName());
		unsigned int count;
		sequence->GetNumKeySeqs(count);
		LogBits("count ", count);
		TNodeList<KeySequence>& keySequences = sequence->GetKeySeqs();
		for (KeySequence* keys = keySequences.Begin(); keys != keySequences.End(); keys = keys->Next())
		{
			LogText("keys ", keys->GetAssociatedBoneName());
			LogBits("count ", keys->GetNumKeys());
			LogBits("locked ", keys->IsLocked());
			LogBits("moves ", keys->IsTranslateAnimating());
			for (TDBase::TKeyFrame* key = keys->GetKeys().Begin(); key != keys->GetKeys().End(); key = key->Next())
				LogKey(*key);

			using Generate = void (KeySequence::*)(TDBase::TKeyFrame&, float);
			const struct
			{
				Generate fnOurs;
				const char* szName;
			} functions[] = {{&KeySequence::GenerateKey, "GenerateKey"},
			                 {&KeySequence::GenerateCloseKey, "GenerateCloseKey"},
			                 {&KeySequence::GenerateExportCloseKey, "GenerateExportCloseKey"}};
			for (const auto& function : functions)
			{
				const int kind = random.NextInt(0, 2);
				float time = random.NextFloat(-0.5f, 2.0f);
				if (kind != 0 && keys->GetKeys().Count() != 0)
				{
					time = Get(keys->GetKeys(), random.NextInt(0, keys->GetKeys().Count() - 1))->GetTime();
					time += kind == 1 ? 0.0f : random.NextFloat(-0.03f, 0.03f);
				}
				TDBase::TKeyFrame key;
				const std::string symbol =
				    std::string("?") + function.szName + "@TKeySequence@TDBase@Toshi@@QAEXAAVTKeyFrame@23@M@Z";
				side.GetSide().Call(function.fnOurs, symbol.c_str(), keys, key, time);
				LogKey(key);
			}
		}
	}
}

void LogSkeleton(ImportSide& side, unsigned int alignment)
{
	using CreateFunction = TSkeleton*(TSTDCALL*)(TDImp*, unsigned int);
	CreateFunction create = &TSkeleton::Create;
	if (side.IsOriginal())
		create = OriginalRender<CreateFunction>("?Create@TSkeleton@Toshi@@SGPAV12@PAVTDImp@2@I@Z");
	// The earlier formats have no flags, and the original leaves them as they were in memory.
	unsigned short flags = 0;
	TNodeList<TDBase::TSequence>& sequences = *side.Get()->GetSequenceSet();
	for (TDBase::TSequence* sequence = sequences.Begin(); sequence != sequences.End(); sequence = sequence->Next())
		sequence->SetFlag(flags++);

	TSkeleton* skeleton = create(side.Get(), alignment);
	REQUIRE(skeleton != nullptr);
	LogBits("size ", skeleton->GetSize());
	const short counts[] = {skeleton->GetBoneCount(), skeleton->GetManualBoneCount(), skeleton->GetSequenceCount(),
	                        skeleton->GetAnimationMaxCount(), skeleton->GetInstanceCount()};
	LogBits("counts ", counts);
	if (alignment != 0)
		CHECK(reinterpret_cast<std::uintptr_t>(skeleton->GetBones()) % alignment == 0);
	for (int i = 0; i < skeleton->GetBoneCount(); ++i)
		LogArray("bone ", reinterpret_cast<const unsigned char*>(skeleton->GetBone(i)), sizeof(TSkeletonBone));
	for (int i = 0; i < skeleton->GetSequenceCount(); ++i)
	{
		TSkeletonSequence* sequence = skeleton->GetSequence(i);
		LogArray("sequence ", reinterpret_cast<const unsigned char*>(sequence), sizeof(TSkeletonSequence));
		for (int j = 0; j < skeleton->GetBoneCount(); ++j)
		{
			TSkeletonSequenceBone* bone = sequence->GetBone(j);
			LogBits("offset ",
			        reinterpret_cast<const char*>(bone) - reinterpret_cast<const char*>(skeleton->GetBones()));
			LogBits("header ", *bone);
			LogArray("keys ", &bone->GetKey(0), bone->GetKeyCount());
		}
	}
	TKeyframeLibraryInstance& instance = skeleton->GetKeyLibraryInstance();
	TKeyframeLibrary* library = instance.GetLibrary();
	LogText("library ", library->GetResourceName().GetName());
	LogBits("references ", library->GetReferenceCount());
	LogArray("T ", library->GetTKeys(), static_cast<std::size_t>(instance.GetTCount()));
	LogArray("Q ", library->GetQKeys(), static_cast<std::size_t>(instance.GetQCount()));
	side.GetSide().Call(&TSkeleton::Delete, "?Delete@TSkeleton@Toshi@@QAEXXZ", skeleton);
	side.GetSide().Call(&TKeyframeLibrary::Delete, "?Delete@TKeyframeLibrary@Toshi@@QAEXXZ", library);
}

std::vector<std::string> RunImport(bool original, unsigned int seed)
{
	s_aLog.clear();
	InputGenerator random(seed);
	ImportSide side(original);
	REQUIRE(side.GetSide().Call(&TDImp::Create, "?Create@TDImp@Toshi@@QAE_NPBD@Z", side.Get(), "local:random.tdi"));
	LogBits("centre ", side.Get()->GetBoundingCenter());
	LogBits("radius ", side.Get()->GetBoundingRadius());
	LogMeshes(*side.Get());
	LogBones(*side.Get());
	LogSkeleton(side, 0);
	LogSkeleton(side, 4); // with more, the original can write past the end of its memory
	LogSequences(side, random);
	// Manual bones last, also in the sequences.
	TNodeList<TDImp::TBone>& bones = *side.Get()->GetSkeleton()->GetBoneList();
	for (TDImp::TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next())
		side.GetSide().Call(&TDImp::TBone::ReorderKeySeqs, "?ReorderKeySeqs@TBone@TDImp@Toshi@@QAEXPAV23@@Z", bone,
		                    side.Get());
	LogSequences(side, random);
	return std::move(s_aLog);
}

} // namespace

TEST_SUITE("TDImp (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("random files")
	{
		TemporaryFolder folder("jpog_import_tests");
		const OriginalLocalFiles originalFiles(folder.Get());
		LocalFiles files(folder.Get());
		const GamePrecisionScope precision;
		std::size_t lines = 0;
		for (unsigned int seed = 1; seed <= 400; ++seed)
		{
			INFO("seed ", seed);
			InputGenerator random(seed);
			folder.Write("random.tdi", RandomImport(random));
			const std::vector<std::string> theirs = RunImport(true, seed);
			const std::vector<std::string> ours = RunImport(false, seed);
			REQUIRE(theirs.size() == ours.size());
			for (std::size_t i = 0; i < ours.size(); ++i)
			{
				if (theirs[i] != ours[i])
				{
					INFO("line ", i, " after ", i == 0 ? "" : ours[i - 1]);
					REQUIRE(theirs[i] == ours[i]);
				}
			}
			lines += ours.size();
		}
		MESSAGE("lines compared: ", lines);
	}

	TEST_CASE("block names and poses")
	{
		const auto* names = OriginalRender<const char*>("?s_BlockNames@TDBase@Toshi@@2PAY04DA");
		CHECK(std::memcmp(names, TDBase::s_BlockNames, sizeof(TDBase::s_BlockNames)) == 0);
		CHECK(*OriginalRender<const float*>("?s_fDeltaTransEpsilon@TDBase@Toshi@@2MA") == TDBase::s_fDeltaTransEpsilon);
		CHECK(*OriginalRender<const float*>("?s_fDeltaTransDeviation@TDBase@Toshi@@2MA") ==
		      TDBase::s_fDeltaTransDeviation);

		const GamePrecisionScope precision;
		InputGenerator random(5);
		TDImp import;
		for (int i = 0; i < 1000; ++i)
		{
			TDImp::TBone parent, child;
			for (TDImp::TBone* bone : {&parent, &child})
			{
				TQuaternion rotation = RandomRotation(random);
				const TVector3 position = RandomVector(random, 10.0f);
				TVector4 translation(position.x, position.y, position.z, 1.0f);
				bone->SetPose(rotation, translation);
			}
			child.SetParent(&parent);
			parent.ComposeWithParent();
			TVector3 vertex = RandomVector(random, 10.0f);
			TVector3 vertex2 = RandomVector(random, 10.0f);
			const auto run = [&](const Side& side)
			{
				s_aLog.clear();
				side.Call(&TDImp::TBone::ComposeWithParent, "?ComposeWithParent@TBone@TDImp@Toshi@@QAEXXZ", &child);
				TQuaternion rotation;
				TVector4 translation;
				child.GetPoseC(rotation, translation);
				LogBits("rotation ", rotation);
				LogBits("translation ", translation);
				TAABox box;
				bool started = false;
				const char* symbol =
				    "?BoneSpaceTransform@TDImp@Toshi@@QAEXPAVTBone@12@AAVTVector3@2@AAVTAABox@2@AA_N@Z";
				side.Call(&TDImp::BoneSpaceTransform, symbol, &import, &child, vertex, box, started);
				LogBits("box ", box);
				CHECK(!started);
				started = true;
				side.Call(&TDImp::BoneSpaceTransform, symbol, &import, &child, vertex2, box, started);
				LogBits("box ", box);
				return std::move(s_aLog);
			};
			CHECK(run(Side(true)) == run(Side(false)));
		}
	}
}

#endif

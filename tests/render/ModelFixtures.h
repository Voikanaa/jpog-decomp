#pragma once

// Models for the tests: made up files, and a renderer that loads them.

#include "render/GameFiles.h"
#include "render/SceneFixtures.h"
#include "render/SkeletonFixtures.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeletonInstance.h"

#include <cstdint>
#include <doctest/doctest.h>
#include <string>

namespace jpog::test
{

// Logs what the model instance set up for its meshes.
class SkinLogMesh : public LogMesh
{
public:
	bool Render() override
	{
		Toshi::TRenderContext* context = GetRenderer()->GetCurrentRenderContext();
		auto* shader =
		    static_cast<FakeSkinShader*>(GetRenderer()->GetSystemResource(Toshi::TRenderInterface::SYSRESOURCE_SHSKIN));
		s_aLog.push_back(std::string("model mesh ") + GetName());
		LogBits("alpha ", shader->GetAlpha());
		LogBits("clip flags ", context->GetClipFlags());
		REQUIRE(context->GetSkeletonInstance() != nullptr);
		if (context->GetSkeletonInstance()->GetSkeleton()->GetAutoBoneCount() > 0)
			LogBits("first bone ", *context->GetSkeletonInstance()->GetBone(0));
		return LogMesh::Render();
	}
};

inline FakeClass<SkinLogMesh> s_oSkinLogMeshClass("TSkinLogMesh", Toshi::TMesh::m_sClass);

// Has three LODs with one mesh each instead of those in the file.
class TestModel : public Toshi::TModel
{
public:
	using LoadFunction = bool (*)(TestModel& model, const char* path);
	using DeleteFunction = void (*)(Toshi::TSkeleton* skeleton);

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

	using Toshi::TModel::LoadTMD;

private:
	static bool LoadOurs(TestModel& model, const char* path) { return model.LoadTMD(path); }
	static void DeleteOurs(Toshi::TSkeleton* skeleton) { skeleton->Delete(); }

	bool LoadTMDHAL(Toshi::TFile*) override
	{
		static const char* const NAMES[] = {"lod0", "lod1", "lod2"};
		m_iLODCount = 3;
		for (int i = 0; i < m_iLODCount; ++i)
		{
			m_apMeshes[i] = static_cast<Toshi::TMesh*>(
			    Toshi::TRenderInterface::GetRenderer()->CreateResource(&s_oSkinLogMeshClass, NAMES[i], nullptr));
			m_aLODs[i].m_iMeshCount = 1;
			m_aLODs[i].m_apMeshes = &m_apMeshes[i];
		}
		return true;
	}

	LoadFunction m_fnLoad;
	DeleteFunction m_fnDeleteSkeleton;
	Toshi::TMesh* m_apMeshes[3] = {};
};

inline Bytes MakeModel(const Bytes& skeleton)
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
inline Bytes MakeLibrary()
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

class ModelRenderer : public SceneRenderer
{
public:
	Toshi::TModel* CreateModel(const char* path, bool load) override
	{
		auto* model = new TestModel(m_fnLoad, m_fnDelete);
		if (model->Create(path, load))
			return model;
		model->Delete();
		return nullptr;
	}

	TestModel::LoadFunction m_fnLoad = [](TestModel& model, const char* path) { return model.LoadTMD(path); };
	TestModel::DeleteFunction m_fnDelete = [](Toshi::TSkeleton* skeleton) { skeleton->Delete(); };
};

} // namespace jpog::test

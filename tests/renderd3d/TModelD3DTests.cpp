#include "render/GameFiles.h"
#include "renderd3d/D3DRenderer.h"
#include "toshi/render/TSkinMesh.h"
#include "toshi/renderd3d/TModelD3D.h"

#include <algorithm>
#include <cctype>
#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::test;
using namespace Toshi;
namespace fs = std::filesystem;

namespace
{

// Indices that are logged when they are written.
class ModelIndexPool : public TIndexPoolResourceInterface
{
public:
	bool Lock(LockBuffer* buffer) override
	{
		m_aIndices.assign(0x10000, 0);
		buffer->uiOffset = 0;
		buffer->pIndices = m_aIndices.data();
		return true;
	}
	void Unlock(unsigned short count) override { Log("indices", count, BytesText(m_aIndices.data(), count * 2u)); }

private:
	std::vector<unsigned short> m_aIndices;
};
FakeClass<ModelIndexPool> s_oIndexPoolClass("TModelIndexPool", TIndexPoolResourceInterface::m_sClass);

class ModelIndexFactory : public TIndexFactoryResourceInterface
{
public:
	TIndexPoolResourceInterface* CreatePool(unsigned short count, unsigned int flags) override
	{
		Log("CreatePool", count, flags);
		return static_cast<TIndexPoolResourceInterface*>(
		    GetRenderer()->CreateResource(&s_oIndexPoolClass, nullptr, this));
	}
};
FakeClass<ModelIndexFactory> s_oModelIndexFactoryClass("TModelIndexFactory", TIndexFactoryResourceInterface::m_sClass);

class ModelMesh : public TSkinMesh
{
public:
	bool Render() override { return true; }
	bool Create(unsigned int flags, unsigned short maxVertices, unsigned int numSubMeshes) override
	{
		m_aStorage.resize(numSubMeshes);
		m_aSubMeshes = m_aStorage.data();
		Log("mesh", flags, maxVertices, numSubMeshes);
		return true;
	}
	bool Lock(TVertexPoolResourceInterface::LockBuffer* buffer) override
	{
		m_aVertices.assign(0x10000 * std::size_t{VERTEX_SIZE}, 0);
		buffer->apStreams[0] = m_aVertices.data();
		return true;
	}
	void Unlock(unsigned short numVertices) override
	{
		Log("vertices", numVertices, BytesText(m_aVertices.data(), std::size_t{numVertices} * VERTEX_SIZE));
	}
	void DestroyResource() override
	{
		Log("mesh destroyed");
		TSkinMesh::DestroyResource();
	}

private:
	std::vector<SubMesh> m_aStorage;
	std::vector<unsigned char> m_aVertices;
};
FakeClass<ModelMesh> s_oMeshClass("TModelMesh", TMesh::m_sClass);

class ModelShader : public FakeSkinShader
{
public:
	TSkinMesh* CreateMesh(const char*) override
	{
		return static_cast<TSkinMesh*>(GetRenderer()->CreateResource(&s_oMeshClass, nullptr, this));
	}
};
FakeClass<ModelShader> s_oModelShaderClass("TModelShader", TShader::m_sClass);

// The renderer models are loaded for.
class ModelRenderer : public SceneRenderer
{
public:
	ModelRenderer()
	{
		m_apSystemResources[SYSRESOURCE_SHSKIN] = CreateResource(&s_oModelShaderClass, "skin", nullptr);
		m_apSystemResources[SYSRESOURCE_IFSYS] = CreateResource(&s_oModelIndexFactoryClass, "indices", nullptr);
	}
};

class ModelSide : public D3DSide
{
public:
	explicit ModelSide(bool original) : D3DSide(original)
	{
		if (!original)
		{
			m_pModel = new TModelD3D();
			return;
		}
		REQUIRE(OriginalModule::TRenderD3DInterface().IsLoaded());
		*OriginalRender<TRenderInterface**>("?s_Interface@TRenderInterface@Toshi@@0PAV12@A") = &m_oRenderer;
		// From the original's heap, because Delete gives it back.
		using Allocate = void*(__stdcall*)(int, char*, int);
		void* memory = OriginalModule::Kernel().Get<Allocate>("?tmalloc@@YGPAXHPADH@Z")(sizeof(TModelD3D), nullptr, -1);
		OriginalModule::TRenderD3DInterface().Get<Method<void*>>("??0TModelD3D@Toshi@@QAE@XZ")(memory);
		m_pModel = static_cast<TModelD3D*>(memory);
	}
	~ModelSide()
	{
		m_pModel->Delete();
		m_oRenderer.FlushDyingResources();
		if (IsOriginal())
			*OriginalRender<TRenderInterface**>("?s_Interface@TRenderInterface@Toshi@@0PAV12@A") = nullptr;
	}

	TModelD3D* operator->() { return m_pModel; }

private:
	ModelRenderer m_oRenderer;
	TModelD3D* m_pModel;
};

void LogModel(TModel& model)
{
	Log("model", model.GetFlags(), model.GetLODCount(), model.GetSkeleton() != nullptr);
	LogBits("radius ", model.GetCoarseBoundingRadius());
	for (int i = 0; i < model.GetLODCount(); ++i)
	{
		TModelLOD& lod = model.GetLOD(i);
		Log("lod", lod.GetMeshCount());
		LogBits("sphere ", lod.GetVisSphere());
		for (int j = 0; j < lod.GetMeshCount(); ++j)
		{
			auto* mesh = static_cast<ModelMesh*>(lod.GetMesh(j));
			auto* material = static_cast<TSkinMaterial*>(mesh->GetMaterial());
			REQUIRE(material != nullptr);
			Log("material", material->GetFlags(), material->GetBlendMode(), material->m_apTextures[0]);
		}
	}
}

std::vector<std::string> LoadModel(bool original, const std::string& path)
{
	s_aLog.clear();
	{
		ModelSide model(original);
		Log("created", model->Create(path.c_str(), true));
		LogModel(*model.operator->());
		CHECK(model->Load(path.c_str())); // it is already
		model->Unload();
		Log("unloaded", model->GetFlags());
	}
	return std::exchange(s_aLog, {});
}

// Files the original can't load either: it reads their meshes wrongly and writes over other memory, or draws a mesh
// that isn't there.
bool IsOldFormat(const fs::path& path)
{
	const std::string name = path.stem().string();
	return name == "HuntPlat" || name == "STurret" || name.starts_with("VentP90");
}

} // namespace

TEST_SUITE_BEGIN("TModelD3D");

TEST_CASE("the game's models are loaded as by the original" *
          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	const fs::path folder = OriginalModuleDirectory() / "Data" / "Models";
	const LocalFiles files(folder);
	const OriginalLocalFiles originalFiles(folder);
	int count = 0;
	for (const auto& entry : fs::directory_iterator(folder))
	{
		std::string extension = entry.path().extension().string();
		std::ranges::transform(extension, extension.begin(),
		                       [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
		if (extension != ".tmd" || IsOldFormat(entry.path()))
			continue;
		const std::string path = "local:" + entry.path().filename().string();
		CAPTURE(path);
		const std::vector<std::string> original = LoadModel(true, path);
		const std::vector<std::string> ours = LoadModel(false, path);
		REQUIRE(original.size() > 5);
		REQUIRE(ours.size() == original.size());
		for (std::size_t i = 0; i < ours.size(); ++i)
			if (ours[i] != original[i])
				FAIL("line " << i << ": " << ours[i].substr(0, 200) << " instead of " << original[i].substr(0, 200));
		++count;
	}
	CHECK(count > 300);
}

TEST_CASE("models in an older format don't crash" * doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	const fs::path folder = OriginalModuleDirectory() / "Data" / "Models";
	const LocalFiles files(folder);
	for (const char* name : {"local:HuntPlat.tmd", "local:STurret.tmd"})
	{
		ModelSide model(false);
		CHECK_FALSE(model->Create(name, true));
	}
	ModelSide model(false);
	CHECK(model->Create("local:VentP90.tmd", true));
	CHECK(model->GetLOD(0).GetMeshCount() == 0);
}

TEST_CASE("damaged models are refused")
{
	const TemporaryFolder folder("jpog_d3d_model_tests");
	const LocalFiles files(folder.Get());
	folder.Write("empty.tmd", {});
	folder.Write("noise.tmd", Bytes(1000, 0xFF));
	for (const char* path : {"local:empty.tmd", "local:noise.tmd", "local:missing.tmd"})
	{
		CAPTURE(path);
		ModelSide model(false);
		CHECK_FALSE(model->Create(path, true));
		CHECK_FALSE(model->IsCreated());
		CHECK(model->Create(path, false));
		CHECK(model->IsCreated());
	}
}

TEST_CASE("a model file that ends too early is refused" *
          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	std::ifstream file(OriginalModuleDirectory() / "Data" / "Models" / "ABeacon.tmd", std::ios::binary);
	const Bytes bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	REQUIRE(bytes.size() > 100);
	const TemporaryFolder folder("jpog_d3d_model_tests");
	const LocalFiles files(folder.Get());
	for (std::size_t size = 10; size < bytes.size(); size += bytes.size() / 40)
	{
		CAPTURE(size);
		folder.Write("short.tmd", Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)));
		ModelSide model(false);
		CHECK_FALSE(model->Create("local:short.tmd", true));
	}
}

TEST_SUITE_END();

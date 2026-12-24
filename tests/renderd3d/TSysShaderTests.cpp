#include "renderd3d/D3DRenderer.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"
#include "toshi/renderd3d/TVertexBlockResource.h"
#include "toshi/sysshader/TSysShader.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

// The terrain shader as far as the function that gives its sun, slot 48.
#define JPOG_EMPTY_SLOTS(name) \
	virtual void name##0() \
	{ \
	} \
	virtual void name##1() \
	{ \
	} \
	virtual void name##2() \
	{ \
	} \
	virtual void name##3() \
	{ \
	} \
	virtual void name##4() \
	{ \
	} \
	virtual void name##5() \
	{ \
	}
class FakeTerrainShader : public TShader
{
public:
	void Render(TRenderPacket*) override {}
	JPOG_EMPTY_SLOTS(Slot1)
	JPOG_EMPTY_SLOTS(Slot2)
	JPOG_EMPTY_SLOTS(Slot3)
	JPOG_EMPTY_SLOTS(Slot4)
	JPOG_EMPTY_SLOTS(Slot5)
	JPOG_EMPTY_SLOTS(Slot6)
	virtual TSun* GetSun() { return &m_oSun; }

private:
	TSun m_oSun{0.7f, 80.0f};
};
#undef JPOG_EMPTY_SLOTS
FakeClass<FakeTerrainShader> s_oTerrainClass("TTestTerrainShader", TShader::m_sClass);

class SysRenderer : public D3DRenderer
{
public:
	SysRenderer() { m_bInScene = true; }
	void SetSystemResource(SYSRESOURCES index, TResource* resource) { m_apSystemResources[index] = resource; }
};

// The original's system shader or ours, on our renderer with a fake device.
class SysSide : public D3DSide
{
public:
	SysSide(bool original, InputGenerator& random) : D3DSide(original)
	{
		if (original)
		{
			REQUIRE(OriginalModule::TSysShaderD3D().IsLoaded());
			SetOriginalInterface(&m_oRenderer);
		}
		TVertexFactoryFormat format = {};
		format.m_uiNumStreams = 1;
		format.m_aStreams[0].uiVertexSize = TSysMesh::VERTEX_SIZE;
		auto* vertices = Create<TVertexFactoryResource>("TVertexFactoryResource");
		static_cast<TVertexFactoryResourceInterface*>(vertices)->Create(&format, 200, 0);
		auto* indices = Create<TIndexFactoryResource>("TIndexFactoryResource");
		static_cast<TIndexFactoryResourceInterface*>(indices)->Create(500, 0);
		m_oRenderer.SetSystemResource(TRenderInterface::SYSRESOURCE_VFSYSVNDUV1, vertices);
		m_oRenderer.SetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS, indices);
		m_pTextures = Create<TTextureFactoryHAL>("TTextureFactoryHAL");
		m_oRenderer.CreateResource(&s_oTerrainClass, random.NextInt(0, 9) == 0 ? "other" : "SHTERRAIN", nullptr);
		m_pShaders = m_oRenderer.CreateResource(&s_oTerrainClass, "shaders", nullptr);
		m_oRenderer.SetSystemResource(TRenderInterface::SYSRESOURCE_SHADERS, m_pShaders);

		m_apResources = {m_pTextures, vertices, indices, m_pShaders};

		m_oContext.SetViewportParameters({0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f});
		m_oContext.SetProjectionParameters({320.0f, 240.0f, random.NextFloat(100.0f, 900.0f),
		                                    random.NextFloat(100.0f, 900.0f), 1.0f, random.NextFloat(50.0f, 900.0f)});
		m_oContext.SetModelViewMatrix(RandomMatrix(random));
		m_oContext.SetFogColour(random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f),
		                        random.NextFloat(0.0f, 1.0f));
		m_oContext.SetAmbientColour(random.NextFloat(0.0f, 1.0f), 0.25f, 0.5f);
		m_oContext.SetFogDistance(random.NextFloat(0.0f, 50.0f), random.NextFloat(60.0f, 900.0f));
		m_oContext.GetSun().Set(random.NextFloat(0.0f, 1.5f), random.NextFloat(1.0f, 100.0f),
		                        TVector3(0.1f, 0.2f, 0.3f), 0.5f);
		m_oContext.GetAtmosphere().SetNear(random.NextFloat(0.0f, 0.4f));
		m_oContext.GetAtmosphere().SetFar(random.NextFloat(0.5f, 1.0f));
		m_oContext.GetAtmosphere().SetAtmHGg(random.NextFloat(0.0f, 0.9f));
		m_oContext.Update();
		m_oRenderer.SetCurrentRenderContext(&m_oContext);
	}

	~SysSide()
	{
		for (TResource* resource : m_apResources)
		{
			m_oRenderer.DestroyResource(resource);
			m_oRenderer.FlushDyingResources();
		}
		if (IsOriginal())
			SetOriginalInterface(nullptr);
	}

	SysRenderer& GetRenderer() { return m_oRenderer; }
	TRenderContextD3D& GetContext() { return m_oContext; }

	TResource* GetShaders() { return m_pShaders; }

	template <class Class> Class* Create(const char* name, TResource* parent = nullptr)
	{
		return static_cast<Class*>(
		    m_oRenderer.CreateResource(FindClass(*this, name, Class::m_sClass), nullptr, parent));
	}
	TTextureResource* CreateTexture(unsigned int size)
	{
		m_aPixels.resize(std::size_t{size} * size * 4);
		TTextureResource* texture = m_pTextures->CreateEx(m_aPixels.data(), static_cast<unsigned int>(m_aPixels.size()),
		                                                  size, size, 1, TEXTUREFORMAT_A8R8G8B8, 0);
		return texture;
	}

	// The opaque materials first, then the blended ones; only the renderer can ask for those.
	void FlushShaders()
	{
		if (IsOriginal())
			OriginalRender<Method<void>>("?FlushShaders@TRenderInterface@Toshi@@QAEXXZ")(&m_oRenderer);
		else
			m_oRenderer.FlushShaders();
	}

	// The functions that aren't virtual.
	template <class Class, class Result, class... Parameters, class... Arguments>
	Result CallShader(Result (Class::*ours)(Parameters...), const char* theirs, Class* object, Arguments... arguments)
	{
		if (!IsOriginal())
			return (object->*ours)(arguments...);
		const auto function = OriginalModule::TSysShaderD3D().Get<Method<Result, Parameters...>>(theirs);
		REQUIRE_MESSAGE(function != nullptr, "export not found: " << doctest::String(theirs));
		return function(object, arguments...);
	}

	static TMatrix44 RandomMatrix(InputGenerator& random)
	{
		TMatrix44 matrix(TMatrix44::IDENTITY);
		for (unsigned int row = 0; row < 4; ++row)
			for (unsigned int column = 0; column < 3; ++column)
				matrix(row, column) = random.NextFloat(-3.0f, 3.0f);
		return matrix;
	}

private:
	std::vector<unsigned char> m_aPixels;
	SysRenderer m_oRenderer;
	TRenderContextD3D m_oContext{*m_oRenderer.Get()};
	TTextureFactoryHAL* m_pTextures;
	TResource* m_pShaders;
	std::vector<TResource*> m_apResources;
};

std::vector<std::string> UseShader(bool original, unsigned int seed)
{
	const GamePrecisionScope precision;
	InputGenerator random(seed);
	SysSide side(original, random);
	FakeDevice& device = side.GetRenderer().GetFakeDevice();
	constexpr DWORD VERSIONS[] = {0xFFFE0000, 0xFFFE0100, 0xFFFE0101, 0xFFFE0101, 0xFFFE0101, 0xFFFE0200};
	device.m_uiVertexShaderVersion = VERSIONS[random.NextInt(0, 5)];
	device.m_uiPixelShaderVersion = VERSIONS[random.NextInt(0, 5)];
	device.m_eCreatePixelShader = random.NextInt(0, 9) == 0 ? E_FAIL : S_OK;
	device.m_eCreateVertexShader = random.NextInt(0, 9) == 0 ? E_FAIL : S_OK;
	s_aLog.clear();
	auto* shader = side.Create<TSysShaderHAL>("TSysShaderHAL", side.GetShaders());
	CHECK(shader->Create());
	Log("created", shader->IsValid(), shader->IsLightScattering());
	Log("capable",
	    side.CallShader(&TSysShaderHAL::IsCapableHighEnd, "?IsCapableHighEnd@TSysShaderHAL@Toshi@@QAE_NXZ", shader),
	    side.CallShader(&TSysShaderHAL::IsCapableLightScattering,
	                    "?IsCapableLightScattering@TSysShaderHAL@Toshi@@QAE_NXZ", shader),
	    side.CallShader(&TSysShaderHAL::GetVertexShaderHandle, "?GetVertexShaderHandle@TSysShaderHAL@Toshi@@QAEKXZ",
	                    shader));
	if (random.NextInt(0, 2) == 0)
		shader->SetLightScattering(random.NextInt(0, 1) != 0);
	if (random.NextInt(0, 4) == 0)
		side.CallShader(&TSysShaderHAL::EnableHighEnd, "?EnableHighEnd@TSysShaderHAL@Toshi@@QAEX_N@Z", shader,
		                random.NextInt(0, 1) != 0);
	Log("scattering", shader->IsLightScattering());
	std::vector<TSysMaterial*> materials;
	for (int i = 0; i < 6; ++i)
	{
		TSysMaterial* material = shader->CreateMaterial("material");
		material->Create(3);
		material->SetBlendMode(random.NextInt(0, 4));
		material->SetFlags(static_cast<unsigned int>(random.NextInt(0, 3)));
		if (random.NextInt(0, 3) != 0)
		{
			material->m_apTextures[0] = side.CreateTexture(4u << random.NextInt(0, 3));
			material->m_apTextures[0]->SetAddressModeMode(
			    static_cast<TTextureResource::ADDRESSMODE>(random.NextInt(0, 1)));
		}
		for (float& channel : material->m_afColour)
			channel = random.NextFloat(0.0f, 1.0f);
		materials.push_back(material);
	}
	std::vector<TSysMesh*> meshes;
	for (int i = 0; i < 8; ++i)
	{
		TSysMesh* mesh = shader->CreateMesh("mesh");
		constexpr unsigned int USAGE[] = {1, 1, 2, 4};
		const unsigned int flags = USAGE[random.NextInt(0, 3)] | USAGE[random.NextInt(0, 3)] << 3 |
		                           (random.NextInt(0, 1) != 0 ? TSysMesh::FLAG_STRIP : 0u);
		CHECK_FALSE(mesh->Validate()); // nothing in it
		CHECK(mesh->Create(flags, 12, 30));
		TSysMesh::LockBuffer buffer = {};
		CHECK(mesh->Lock(&buffer));
		const auto numVertices = static_cast<unsigned short>(random.NextInt(3, 12));
		const auto numIndices = static_cast<unsigned short>(random.NextInt(3, 30));
		for (int j = 0; j < numVertices * TSysMesh::VERTEX_SIZE; ++j)
			static_cast<unsigned char*>(buffer.oVertices.apStreams[0])[j] =
			    static_cast<unsigned char>(random.NextInt(0, 255));
		for (int j = 0; j < numIndices; ++j)
			buffer.oIndices.pIndices[j] = static_cast<unsigned short>(random.NextInt(0, numVertices - 1));
		mesh->Unlock(numVertices, numIndices);
		if (random.NextInt(0, 3) == 0)
		{
			CHECK(mesh->Lock(&buffer));
			mesh->Unlock(TSysMesh::ALL, TSysMesh::ALL);
		}
		mesh->SetMaterial(materials[static_cast<std::size_t>(random.NextInt(0, 5))]);
		mesh->SetZBias(random.NextInt(0, 16));
		CHECK(mesh->Validate());
		Log("mesh", mesh->IsValid(),
		    side.CallShader(&TSysMeshHAL::GetZBias, "?GetZBias@TSysMeshHAL@Toshi@@QAEKXZ",
		                    static_cast<TSysMeshHAL*>(mesh)));
		meshes.push_back(mesh);
	}
	for (int frame = 0; frame < 3; ++frame)
	{
		for (int i = 0; i < 12; ++i)
		{
			TSysMesh* mesh = meshes[static_cast<std::size_t>(random.NextInt(0, static_cast<int>(meshes.size()) - 1))];
			side.GetContext().SetModelViewMatrix(SysSide::RandomMatrix(random));
			CHECK(mesh->Render());
		}
		if (frame == 1)
		{
			// Another program took the screen.
			CHECK(shader->OnLostDevice());
			Log("lost", shader->IsValid());
			CHECK(shader->OnResetDevice());
			meshes.back()->DestroyResource(); // it is still to be drawn
			meshes.pop_back();
		}
		side.FlushShaders();
	}
	meshes[0]->Invalidate();
	Log("invalid", meshes[0]->IsValid(), meshes[0]->GetVertexPool(), meshes[0]->GetIndexPool());
	shader->DestroyResource();
	side.GetRenderer().FlushDyingResources();
	return std::move(s_aLog);
}

} // namespace

TEST_SUITE("TSysShader" * doctest::skip(!OriginalModule::TSysShaderD3D().IsLoaded()))
{
	TEST_CASE("draws as the original")
	{
		std::map<std::string, int> calls;
		for (unsigned int seed = 1; seed <= 300; ++seed)
		{
			INFO("seed ", seed);
			const std::vector<std::string> original = UseShader(true, seed);
			const std::vector<std::string> ours = UseShader(false, seed);
			for (std::size_t i = 0; i < std::min(original.size(), ours.size()); ++i)
			{
				CAPTURE(i);
				REQUIRE(ours[i] == original[i]);
			}
			REQUIRE(ours.size() == original.size());
			for (const std::string& line : ours)
				++calls[line.substr(0, line.find(' '))];
		}
		// Everything was really used.
		for (const char* name : {"CreateVertexShader", "CreatePixelShader", "DeleteVertexShader", "DeletePixelShader",
		                         "SetVertexShaderConstant", "SetTransform", "SetTexture", "DrawIndexedPrimitive"})
		{
			CAPTURE(name);
			CHECK(calls[name] > 100);
		}
	}

	TEST_CASE("classes")
	{
		const auto compare = [](const TClass& ours, const char* symbol)
		{
			const auto* theirs = OriginalModule::TSysShaderD3D().Get<const TClass*>(symbol);
			REQUIRE(theirs != nullptr);
			for (const TClass* mine = &ours; mine != nullptr; mine = mine->GetParent(), theirs = theirs->GetParent())
			{
				REQUIRE(theirs != nullptr);
				CHECK(std::string(theirs->GetName()) == mine->GetName());
				CHECK(theirs->GetVersion() == mine->GetVersion());
			}
		};
		compare(TSysMaterialHAL::m_sClass, "?m_sClass@TSysMaterialHAL@Toshi@@2VTClass@2@A");
		compare(TSysMeshHAL::m_sClass, "?m_sClass@TSysMeshHAL@Toshi@@2VTClass@2@A");
		compare(TSysShaderHAL::m_sClass, "?m_sClass@TSysShaderHAL@Toshi@@2VTClass@2@A");
	}
}

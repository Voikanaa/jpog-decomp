#include "renderd3d/ShaderFixtures.h"
#include "toshi/sysshader/TSysShader.h"

#include <doctest/doctest.h>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

std::vector<std::string> UseShader(bool original, unsigned int seed)
{
	const GamePrecisionScope precision;
	InputGenerator random(seed);
	ShaderSide side(OriginalModule::TSysShaderD3D(), original, random);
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
			side.GetContext().SetModelViewMatrix(ShaderSide::RandomMatrix(random));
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
		CompareShaders(300, UseShader,
		               {"CreateVertexShader", "CreatePixelShader", "DeleteVertexShader", "DeletePixelShader",
		                "SetVertexShaderConstant", "SetTransform", "SetTexture", "DrawIndexedPrimitive"});
	}

	TEST_CASE("classes")
	{
		OriginalModule& module = OriginalModule::TSysShaderD3D();
		CompareClasses(module, TSysMaterialHAL::m_sClass, "?m_sClass@TSysMaterialHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TSysMeshHAL::m_sClass, "?m_sClass@TSysMeshHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TSysShaderHAL::m_sClass, "?m_sClass@TSysShaderHAL@Toshi@@2VTClass@2@A");
	}
}

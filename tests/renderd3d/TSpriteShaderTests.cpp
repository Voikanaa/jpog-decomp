#include "renderd3d/ShaderFixtures.h"
#include "toshi/spriteshader/TSpriteShaderHAL.h"

#include <doctest/doctest.h>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

TVector2 RandomPoint(InputGenerator& random)
{
	return {random.NextFloat(-100.0f, 800.0f), random.NextFloat(-100.0f, 800.0f)};
}

TVector4 RandomVector4(InputGenerator& random)
{
	return {random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f), 1.0f};
}

// Draws a random figure with the shader's current states.
void RenderFigure(TSpriteShader* shader, InputGenerator& random)
{
	const TVector2 a = RandomPoint(random);
	const TVector2 b = RandomPoint(random);
	const TVector2 c = RandomPoint(random);
	const TVector2 uv(random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f));
	const float z = random.NextFloat(0.0f, 1.0f);
	switch (random.NextInt(0, 7))
	{
	case 0:
		shader->RenderTriangle(a, uv, b, a, c, b, z);
		break;
	case 1:
		shader->RenderTexturedTriangle(a.x, a.y, b.x, b.y, c.x, c.y, z, uv.x, uv.y, 0.1f, 0.2f, 0.3f, 0.4f);
		break;
	case 2:
		shader->RenderRectangle(a, uv, b, c, z);
		break;
	case 3:
	case 4:
		shader->RenderTexturedRectangle(a.x, a.y, b.x, b.y, z, uv.x, uv.y, c.x, c.y);
		break;
	case 5:
		shader->RenderLine(a, b, z);
		break;
	case 6:
		shader->RenderLineBetween(a.x, a.y, b.x, b.y, z);
		break;
	default:
		shader->RenderOutline(a, b, z);
		break;
	}
}

std::vector<std::string> UseShader(bool original, unsigned int seed)
{
	const GamePrecisionScope precision;
	InputGenerator random(seed);
	ShaderSide side(OriginalModule::TSpriteShaderD3D(), original, random);
	FakeDevice& device = side.GetRenderer().GetFakeDevice();
	device.m_eCreateVertexShader = random.NextInt(0, 2) == 0 ? E_FAIL : S_OK;
	device.m_uiRasterCaps = random.NextInt(0, 2) == 0 ? 0u : 0x2000u;
	s_aLog.clear();

	auto* shader = side.Create<TSpriteShaderHAL>("TSpriteShaderHAL", side.GetShaders());
	CHECK(shader->Create());
	Log("created", shader->IsValid(),
	    side.CallShader(&TSpriteShaderHAL::GetVertexShaderHandle,
	                    "?GetVertexShaderHandle@TSpriteShaderHAL@Toshi@@QAEKXZ", shader));
	std::vector<TSpriteMaterial*> materials;
	for (int i = 0; i < 5; ++i)
	{
		TSpriteMaterial* material = shader->CreateMaterial("material");
		material->SetBlendMode(random.NextInt(0, 7));
		material->SetFlag(1, random.NextInt(0, 1) != 0);
		if (random.NextInt(0, 3) != 0)
		{
			material->m_pTexture = side.CreateTexture(4u << random.NextInt(0, 3));
			material->m_pTexture->SetAddressModeMode(static_cast<TTextureResource::ADDRESSMODE>(random.NextInt(0, 1)));
		}
		materials.push_back(material);
	}

	for (int frame = 0; frame < 3; ++frame)
	{
		shader->BeginMeshGeneration();
		shader->SetMaterial(materials[0]);
		// Sometimes more than the 256 meshes, sometimes more than there is room for.
		const int numFigures = random.NextInt(0, 20) == 0 ? random.NextInt(300, 1800) : random.NextInt(0, 40);
		for (int i = 0; i < numFigures; ++i)
		{
			const int action = random.NextInt(0, 11);
			if (action <= 2)
				shader->SetMaterial(materials[static_cast<std::size_t>(random.NextInt(0, 4))]);
			else if (action == 3)
				shader->SetColour({static_cast<unsigned char>(random.NextInt(0, 255)),
				                   static_cast<unsigned char>(random.NextInt(0, 255)), 7, 200});
			else if (action == 4)
				shader->SetTransform(ShaderSide::RandomMatrix(random));
			else if (action == 5)
			{
				shader->SetColourScale(RandomVector4(random));
				shader->SetColourOffset(RandomVector4(random));
			}
			RenderFigure(shader, random);
		}
		shader->EndMeshGeneration();
		TSpriteShaderOrderTable* table =
		    side.CallShader(&TSpriteShaderHAL::GetOrderTable,
		                    "?GetOrderTable@TSpriteShaderHAL@Toshi@@QAEPAVTSpriteShaderOrderTable@2@XZ", shader);
		Log("packets",
		    side.CallShader(&TSpriteShaderOrderTable::GetNumRendPackets,
		                    "?GetNumRendPackets@TSpriteShaderOrderTable@Toshi@@QAEIXZ", table),
		    side.CallShader(&TSpriteShaderOrderTable::GetMaxRendPackets,
		                    "?GetMaxRendPackets@TSpriteShaderOrderTable@Toshi@@QAEIXZ", table));
		side.FlushShaders();
		if (frame == 0)
		{
			// Another program took the screen.
			CHECK(shader->OnLostDevice());
			Log("lost", shader->IsValid());
			side.GetRenderer().FlushDyingResources();
			CHECK(shader->OnResetDevice());
		}
	}
	shader->DestroyResource();
	side.GetRenderer().FlushDyingResources();
	return std::move(s_aLog);
}

} // namespace

TEST_SUITE("TSpriteShader" * doctest::skip(!OriginalModule::TSpriteShaderD3D().IsLoaded()))
{
	TEST_CASE("draws as the original")
	{
		CompareShaders(300, UseShader,
		               {"CreateVertexShader", "DeleteVertexShader", "SetVertexShaderConstant", "SetTransform",
		                "SetTexture", "Unlock", "DrawIndexedPrimitive"});
	}

	TEST_CASE("classes")
	{
		OriginalModule& module = OriginalModule::TSpriteShaderD3D();
		CompareClasses(module, TSpriteMaterialHAL::m_sClass, "?m_sClass@TSpriteMaterialHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TSpriteMeshHAL::m_sClass, "?m_sClass@TSpriteMeshHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TSpriteShaderHAL::m_sClass, "?m_sClass@TSpriteShaderHAL@Toshi@@2VTClass@2@A");
	}
}

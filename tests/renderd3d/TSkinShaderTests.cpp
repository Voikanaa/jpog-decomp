#include "renderd3d/ShaderFixtures.h"
#include "toshi/render/TSkeletonInstance.h"
#include "toshi/skinshader/TSkinShaderHAL.h"

#include <array>
#include <cstring>
#include <doctest/doctest.h>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

constexpr unsigned int NUM_BONES = 40;

// A skeleton instance with random bones; the shader only asks for those.
class FakeSkeleton
{
public:
	explicit FakeSkeleton(InputGenerator& random) : m_aBones(NUM_BONES)
	{
		for (TSkeletonInstanceBone& bone : m_aBones)
			bone.m_oTransform = ShaderSide::RandomMatrix(random);
		TSkeletonInstanceBone* bones = m_aBones.data();
		std::memcpy(m_aBytes.data() + 0x28, &bones, sizeof(bones));
		REQUIRE(Get()->GetBones() == bones);
	}
	TSkeletonInstance* Get() { return reinterpret_cast<TSkeletonInstance*>(m_aBytes.data()); }

private:
	alignas(4) std::array<unsigned char, sizeof(TSkeletonInstance)> m_aBytes = {};
	std::vector<TSkeletonInstanceBone> m_aBones;
};

float RandomUnit(InputGenerator& random)
{
	return random.NextFloat(0.0f, 1.0f);
}

// Moved, rotated and scaled by at most a bit.
TMatrix44 RandomPlace(InputGenerator& random)
{
	TMatrix44 matrix(TMatrix44::IDENTITY);
	matrix.RotateX(random.NextFloat(-3.0f, 3.0f));
	matrix.RotateY(random.NextFloat(-3.0f, 3.0f));
	for (unsigned int column = 0; column < 3; ++column)
		matrix(3, column) = random.NextFloat(-50.0f, 50.0f);
	return matrix;
}

void WriteVertex(unsigned char* vertex, unsigned int numBones, InputGenerator& random)
{
	float numbers[10];
	for (float& number : numbers)
		number = random.NextFloat(-2.0f, 2.0f);
	std::memcpy(vertex, numbers, sizeof(numbers));
	unsigned char* weights = vertex + 24;
	std::memset(weights, 0, 8);
	int left = 255;
	const int numWeights = random.NextInt(1, 4);
	for (int i = 0; i < numWeights; ++i)
	{
		const int weight = i == numWeights - 1 ? left : random.NextInt(0, left);
		weights[i] = static_cast<unsigned char>(weight);
		weights[4 + i] = static_cast<unsigned char>(3 * random.NextInt(0, static_cast<int>(numBones) - 1));
		left -= weight;
	}
}

TSkinMesh* CreateMesh(ShaderSide& side, TSkinShader* shader, TSkinMaterial* material, InputGenerator& random)
{
	TSkinMesh* mesh = shader->CreateMesh("mesh");
	const auto numSubMeshes = static_cast<unsigned int>(random.NextInt(0, 9) == 0 ? 0 : random.NextInt(1, 3));
	REQUIRE(mesh->Create(3, 60, numSubMeshes));
	mesh->SetMaterial(material);
	TVertexPoolResourceInterface::LockBuffer vertices = {};
	REQUIRE(mesh->Lock(&vertices));
	Log("locked", mesh->m_uiFlags, mesh->m_uiMaxVertices, mesh->m_uiNumSubMeshes);
	auto* factory = static_cast<TIndexFactoryResourceInterface*>(
	    side.GetRenderer().GetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS));
	auto* target = static_cast<unsigned char*>(vertices.apStreams[0]);
	const bool rigid = random.NextInt(0, 2) == 0;
	int numVertices = 0;
	for (unsigned int i = 0; i < numSubMeshes; ++i)
	{
		TSkinMesh::SubMesh& subMesh = mesh->m_aSubMeshes[i];
		subMesh.pMesh = mesh;
		subMesh.uiNumBones = rigid ? 1u : static_cast<unsigned int>(random.NextInt(1, TSkinMesh::MAX_BONES));
		for (unsigned int bone = 0; bone < subMesh.uiNumBones; ++bone)
			subMesh.aBones[bone] = static_cast<unsigned int>(random.NextInt(0, NUM_BONES - 1));
		subMesh.uiNumVertices = static_cast<unsigned short>(random.NextInt(1, 20));
		for (int j = 0; j < subMesh.uiNumVertices; ++j, ++numVertices)
			WriteVertex(target + numVertices * TSkinMesh::VERTEX_SIZE, subMesh.uiNumBones, random);
		subMesh.pIndexPool = factory->CreatePool(30, 9);
		TIndexPoolResourceInterface::LockBuffer indices = {};
		REQUIRE(subMesh.pIndexPool->Lock(&indices));
		const auto numIndices = static_cast<unsigned short>(random.NextInt(3, 30));
		for (int j = 0; j < numIndices; ++j)
			indices.pIndices[j] = static_cast<unsigned short>(random.NextInt(0, 19));
		subMesh.pIndexPool->Unlock(numIndices);
	}
	mesh->Unlock(static_cast<unsigned short>(numVertices));
	Log("unlocked", mesh->m_uiFlags, mesh->GetVertexPool() == mesh->m_pVertexPool);
	return mesh;
}

void LogState(TSkinShaderHAL* shader)
{
	Log("state", shader->IsValid(), shader->IsHighEndSkinning(), shader->IsLightScattering(),
	    shader->IsCapableHighEndSkinning(), shader->IsCapableScattering(), shader->IsEnableRenderEnvMap(),
	    shader->IsAlphaBlendMaterial());
}

// Leaves out what differs on purpose.
std::vector<std::string> Normalise(std::vector<std::string> log, bool original)
{
	std::vector<std::string> result;
	for (std::string& line : log)
	{
		// The fourth part of the light's direction is whatever was in the memory; no shader reads it.
		if (line.starts_with("SetVertexShaderConstant 89 "))
			line.resize(line.size() - 8);
		// The second vertex shader, which the original forgets.
		if (!original && line.starts_with("DeleteVertexShader") && !result.empty() &&
		    result.back().starts_with("DeleteVertexShader"))
			continue;
		// The original sets the second texture twice.
		const std::size_t size = result.size();
		if (line.starts_with("SetTexture") && size >= 2 && (line == result[size - 1] || line == result[size - 2]))
			continue;
		result.push_back(std::move(line));
	}
	return result;
}

std::vector<std::string> UseShader(bool original, unsigned int seed, HRESULT createVertexBuffer = S_OK)
{
	const GamePrecisionScope precision;
	InputGenerator random(seed);
	ShaderSide side(OriginalModule::TSkinShaderD3D(), original, random);
	ShaderRenderer& renderer = side.GetRenderer();
	FakeDevice& device = renderer.GetFakeDevice();
	const bool highEnd = random.NextInt(0, 1) != 0;
	device.m_uiDevCaps = highEnd ? D3D8DEVCAPS_HWTRANSFORMANDLIGHT : 0;
	device.m_uiVertexShaderVersion = random.NextInt(0, 9) == 0 ? 0xFFFE0100 : 0xFFFE0101;
	device.m_uiPixelShaderVersion = random.NextInt(0, 3) == 0 ? 0xFFFF0100 : 0xFFFF0101;
	device.m_eCreateVertexShader = random.NextInt(0, 15) == 0 ? E_FAIL : S_OK;
	device.m_eCreatePixelShader = random.NextInt(0, 7) == 0 ? E_FAIL : S_OK;
	renderer.GetCard().m_bHardwareTransform = random.NextInt(0, 3) != 0;
	if (random.NextInt(0, 2) == 0)
		renderer.GetCard().m_sDescription = "Radeon 8500 / Radeon 8500LE";
	s_aLog.clear();

	auto* shader = side.Create<TSkinShaderHAL>("TSkinShaderHAL", side.GetShaders());
	CHECK(shader->Create());
	shader->EnableRenderEnvMap(false); // the original leaves this and the second alpha undefined
	shader->SetTextureAlphas(128, 64, 0, 0);
	LogState(shader);
	shader->SetAlphaBlendMaterial(random.NextInt(0, 1) != 0);
	std::vector<TSkinMaterial*> materials;
	for (int i = 0; i < 3; ++i)
	{
		TSkinMaterial* material = shader->CreateMaterial("material");
		CHECK(material->Create(random.NextInt(0, 2)));
		Log("material", material->GetFlags(), material->m_iBlendMode);
		material->SetFlag(1, random.NextInt(0, 1) != 0);
		const int numTextures = random.NextInt(0, 2);
		material->SetNumTextures(static_cast<unsigned int>(numTextures));
		for (int j = 0; j < numTextures; ++j)
			material->m_apTextures[j] = side.CreateTexture(4u << random.NextInt(0, 2));
		material->InitAlphaMaterial();
		materials.push_back(material);
	}
	Log("handles",
	    side.CallShader(&TSkinShaderHAL::GetVertexShaderHandle, "?GetVertexShaderHandle@TSkinShaderHAL@Toshi@@QAEKXZ",
	                    shader),
	    side.CallShader(&TSkinShaderHAL::GetPixelShaderHandle, "?GetPixelShaderHandle@TSkinShaderHAL@Toshi@@QAEKXZ",
	                    shader));
	std::vector<TSkinMesh*> meshes;
	for (int i = 0; i < 4; ++i)
		meshes.push_back(CreateMesh(side, shader, materials[static_cast<std::size_t>(random.NextInt(0, 2))], random));
	FakeSkeleton skeleton(random);

	// The original doesn't free everything if this changes while it has shaders or buffers.
	const bool softwareOnGoodCard = random.NextInt(0, 7) == 0;
	for (int frame = 0; frame < 4; ++frame)
	{
		if (softwareOnGoodCard)
			shader->EnableHighEndSkinning(false);
		else if (random.NextInt(0, 2) == 0)
			shader->SetLightScattering(random.NextInt(0, 1) != 0);
		shader->EnableRenderEnvMap(random.NextInt(0, 2) == 0);
		LogState(shader);
		renderer.SetLightColourMatrix(
		    TMatrix44(RandomUnit(random), random.NextFloat(0.0f, 1.3f), 0.3f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1));
		renderer.SetLightDirectionMatrix(RandomPlace(random));
		TRenderContextD3D& context = side.GetContext();
		context.SetWorldViewMatrix(RandomPlace(random));
		context.SetModelViewMatrix(RandomPlace(random));
		context.Update();
		const int numMeshes = random.NextInt(0, 8);
		for (int i = 0; i < numMeshes; ++i)
		{
			context.SetModelViewMatrix(RandomPlace(random));
			context.SetSkeletonInstance(random.NextInt(0, 9) == 0 ? nullptr : skeleton.Get());
			if (random.NextInt(0, 1) == 0)
				Log("stages", shader->SetTextureStages(random.NextInt(0, 1), random.NextInt(0, 3), 2, 3));
			if (random.NextInt(0, 2) == 0)
				shader->SetTextureAlphasDirect(static_cast<unsigned int>(random.NextInt(0, 1000)));
			if (random.NextInt(0, 2) == 0)
				Log("alphas", shader->SetTextureAlphas(static_cast<unsigned char>(random.NextInt(60, 255)),
				                                       static_cast<unsigned char>(random.NextInt(0, 128)), 1, 2));
			Log("rendered", meshes[static_cast<std::size_t>(random.NextInt(0, 3))]->Render());
		}
		s_iFailingLocks = random.NextInt(0, 3) == 0 ? random.NextInt(1, 3) : 0;
		device.m_eCreateVertexBuffer = createVertexBuffer;
		side.FlushShaders();
		device.m_eCreateVertexBuffer = S_OK;
		s_iFailingLocks = 0;
		if (frame == 1 && !softwareOnGoodCard)
		{
			// Another program took the screen.
			CHECK(shader->OnLostDevice());
			LogState(shader);
			CHECK(shader->OnResetDevice());
			LogState(shader);
		}
	}
	if (!softwareOnGoodCard)
	{
		shader->DestroyResource();
		renderer.FlushDyingResources();
		return Normalise(std::move(s_aLog), original);
	}
	std::vector<std::string> log = Normalise(std::move(s_aLog), original);
	shader->DestroyResource();
	renderer.FlushDyingResources();
	return log;
}

} // namespace

TEST_SUITE("TSkinShader" * doctest::skip(!OriginalModule::TSkinShaderD3D().IsLoaded()))
{
	// The original crashes.
	TEST_CASE("without memory for vertices")
	{
		int numFailures = 0;
		for (unsigned int seed = 1; seed <= 30; ++seed)
			for (const std::string& line : UseShader(false, seed, E_FAIL))
				numFailures += line == "CreateVertexBuffer failed";
		CHECK(numFailures > 10);
	}

	TEST_CASE("draws as the original")
	{
		CompareShaders(400, [](bool original, unsigned int seed) { return UseShader(original, seed); },
		               {"CreateVertexShader", "DeleteVertexShader", "CreatePixelShader", "SetVertexShaderConstant",
		                "SetPixelShaderConstant", "SetTransform", "SetLight", "SetTexture", "CreateVertexBuffer",
		                "Unlock", "Release", "DrawIndexedPrimitive"});
	}

	TEST_CASE("the numbers of the sun and the air")
	{
		const GamePrecisionScope precision;
		const auto use = [&](bool original)
		{
			InputGenerator numbers(5);
			ShaderSide side(OriginalModule::TSkinShaderD3D(), original, numbers);
			auto* shader = side.Create<TSkinShaderHAL>("TSkinShaderHAL", side.GetShaders());
			s_aLog.clear();
			for (int i = 0; i < 20; ++i)
			{
				LogBits("sun ", shader->GetSunTheta());
				LogBits("intensity ", shader->GetSunIntensity());
				LogBits("rayleigh ", shader->GetBetaRayMult());
				LogBits("mie ", shader->GetBetaMieMult());
				LogBits("inscattering ", shader->GetInscatteringMult());
				LogBits("hg ", shader->GetHG());
				LogBits("reflectance ", shader->GetReflectance());
				shader->SetSunTheta(numbers.NextFloat(0.0f, 1.5f));
				shader->SetSunIntensity(numbers.NextFloat(0.0f, 100.0f));
				shader->SetBetaRayMult(numbers.NextFloat(0.0f, 2.0f));
				shader->SetBetaMieMult(numbers.NextFloat(0.0f, 2.0f));
				shader->SetInscatteringMult(numbers.NextFloat(0.0f, 2.0f));
				shader->SetHG(numbers.NextFloat(0.0f, 0.9f));
				shader->SetReflectance(numbers.NextFloat(0.0f, 9.0f));
			}
			std::vector<std::string> log = std::move(s_aLog);
			shader->DestroyResource();
			side.GetRenderer().FlushDyingResources();
			return log;
		};
		const std::vector<std::string> theirs = use(true);
		const std::vector<std::string> ours = use(false);
		REQUIRE(theirs.size() == ours.size());
		for (std::size_t i = 0; i < ours.size(); ++i)
			CHECK(ours[i] == theirs[i]);
	}

	TEST_CASE("classes")
	{
		OriginalModule& module = OriginalModule::TSkinShaderD3D();
		CompareClasses(module, TSkinMaterialHAL::m_sClass, "?m_sClass@TSkinMaterialHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TSkinMeshHAL::m_sClass, "?m_sClass@TSkinMeshHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TSkinShaderHAL::m_sClass, "?m_sClass@TSkinShaderHAL@Toshi@@2VTClass@2@A");
	}
}

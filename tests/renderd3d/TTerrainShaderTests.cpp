#include "render/GameFiles.h"
#include "renderd3d/ShaderFixtures.h"
#include "toshi/terrainshader/TTerrainShaderHAL.h"
#include "toshi/terrainshader/TWaterShaderHAL.h"

#include <cstdlib>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

constexpr unsigned int NUM_VERTICES = 17 * 17;

// The shader loads its textures itself.
class GameFolderScope
{
public:
	GameFolderScope()
	{
		std::filesystem::current_path(JPOG_ORIGINAL_DIR);
		TFileManager::GetFileManager()->SetSystemPath("local");
	}
	~GameFolderScope() { std::filesystem::current_path(m_oOld); }

private:
	std::filesystem::path m_oOld = std::filesystem::current_path();
	LocalFiles m_oFiles{JPOG_ORIGINAL_DIR};
};

// Graphics cards from the worst to the best.
enum CARD
{
	CARD_ONE_TEXTURE,
	CARD_TWO_TEXTURES,
	CARD_PIXEL_SHADERS, // without volume textures: only the water is high end
	CARD_VOLUME_TEXTURES,
	CARD_VOLUME_MIPMAPS,
	NUM_CARDS,
};

void SetCard(FakeDevice& device, unsigned int card, InputGenerator& random)
{
	device.m_uiMaxSimultaneousTextures = card == CARD_ONE_TEXTURE ? 1 : card == CARD_TWO_TEXTURES ? 2 : 4;
	device.m_uiTextureOpCaps = D3D8TEXOPCAPS_MODULATE;
	device.m_uiVertexShaderVersion = card >= CARD_PIXEL_SHADERS ? 0xFFFE0101 : 0xFFFE0000;
	device.m_uiPixelShaderVersion = card >= CARD_PIXEL_SHADERS ? 0xFFFF0101 : 0xFFFF0000;
	device.m_uiTextureAddressCaps = static_cast<DWORD>(random.NextInt(0, 7));
	device.m_uiMaxTextureWidth = 1u << random.NextInt(9, 12);
	if (card >= CARD_VOLUME_TEXTURES)
	{
		device.m_uiTextureCaps = D3D8PTEXTURECAPS_VOLUMEMAP | D3DPTEXTURECAPS_MIPMAP | D3DPTEXTURECAPS_MIPVOLUMEMAP;
		device.m_uiMaxVolumeExtent = 256;
	}
	if (card == CARD_VOLUME_MIPMAPS)
		device.m_uiTextureFilterCaps = 0xFFFFFFFF;
}

// The original has its own C runtime.
void SeedRandom(bool original, unsigned int seed)
{
	if (!original)
	{
		std::srand(seed);
		return;
	}
	const auto* seedOriginal =
	    reinterpret_cast<void(__cdecl*)(unsigned int)>(GetProcAddress(GetModuleHandleW(L"msvcrt.dll"), "srand"));
	REQUIRE(seedOriginal != nullptr);
	seedOriginal(seed);
}

// The original loads each slice of a volume texture as a texture of its own first. Leaves those out, and numbers the
// others as if they hadn't been there.
std::vector<std::string> LeaveOutSlices(const std::vector<std::string>& log)
{
	std::vector<std::string> result;
	std::map<std::string, std::string> numbers;
	bool inVolume = false;
	for (const std::string& line : log)
	{
		inVolume = line.starts_with("LockBox") || (inVolume && !line.starts_with("UnlockBox"));
		std::istringstream words(line);
		std::string name;
		words >> name;
		const bool creates =
		    name == "CreateTexture" || name == "CreateVolumeTexture" || name == "CreateDepthStencilSurface";
		if (creates && inVolume)
			continue;
		std::string text = name;
		for (std::string word; words >> word;)
		{
			if (creates && text == name)
				word = numbers[word] = std::to_string(numbers.size() + 1);
			for (const char* prefix : {"t", "depth"})
			{
				if (!word.starts_with(prefix))
					continue;
				const std::size_t end = word.find('-');
				const std::size_t start = std::strlen(prefix);
				const auto number = numbers.find(word.substr(start, end == std::string::npos ? end : end - start));
				if (number != numbers.end())
					word = prefix + number->second + (end == std::string::npos ? "" : word.substr(end));
			}
			text += ' ' + word;
		}
		result.push_back(std::move(text));
	}
	return result;
}

void LogState(TTerrainShaderHAL* shader)
{
	Log("state", shader->IsHighEndTerrain(), shader->IsTerrainDetailPass(), shader->IsHighEndWater(),
	    shader->IsCapableGrass(), shader->IsValid(), shader->GetNumRendPackets());
	LogBits("size ", shader->GetDropletMinSize());
	LogBits("size ", shader->GetDropletMaxSize());
	LogBits("frequency ", shader->GetDropletFreq());
	LogBits("wind ", shader->GetWindX());
	LogBits("wind ", shader->GetWindY());
}

std::vector<std::string> UseShader(bool original, unsigned int seed)
{
	const GamePrecisionScope precision;
	const GameFolderScope folder;
	InputGenerator random(seed);
	ShaderSide side(OriginalModule::TTerrainShaderD3D(), original, random);
	ShaderRenderer& renderer = side.GetRenderer();
	SetCard(renderer.GetFakeDevice(), seed % NUM_CARDS, random);
	if (random.NextInt(0, 2) == 0)
		renderer.GetCard().m_sDescription = "Radeon 8500 / Radeon 8500LE";
	FakeKernel kernel(renderer);
	SeedRandom(original, seed);
	s_aLog.clear();

	renderer.CreateResource(&s_oTerrainClass, "other", side.GetShaders());
	auto* shader = side.Create<TTerrainShaderHAL>("TTerrainShaderHAL", side.GetShaders());
	Log("capable", shader->IsCapableHighEndTerrain(), shader->IsCapableTerrainDetailPass(),
	    shader->IsCapableHighEndWater());
	CHECK(shader->Create());
	Log("first", side.GetShaders()->Child() == shader);
	LogState(shader);
	if (random.NextInt(0, 4) == 0)
		shader->EnableHighEndTerrain(false);
	if (random.NextInt(0, 4) == 0)
		shader->EnableHighEndWater(false);
	FakeDevice& device = renderer.GetFakeDevice();
	const int failure = random.NextInt(0, 15);
	device.m_eCreateVertexShader = failure == 0 ? E_FAIL : S_OK;
	device.m_eCreatePixelShader = failure == 1 ? E_FAIL : S_OK;
	Log("valid", shader->Validate());
	device.m_eCreateVertexShader = S_OK;
	device.m_eCreatePixelShader = S_OK;
	LogState(shader);
	shader->SetDropletFreq(random.NextFloat(0.0f, 1.5f));
	shader->SetDropletMinMaxSize(0.1f, random.NextFloat(0.2f, 0.9f));
	shader->SetWindX(random.NextFloat(-0.1f, 0.1f));
	shader->SetWindY(random.NextFloat(-0.1f, 0.1f));

	TTerrainMaterial* material = shader->CreateMaterial("material");
	Log("decal", shader->CreateDecalMaterial("decal") == nullptr);
	std::vector<TTerrainMesh*> meshes;
	for (int i = 0; i < 3; ++i)
	{
		TTerrainMesh* mesh = shader->CreateMesh("mesh");
		mesh->SetMaterial(material);
		Log("create", mesh->Create(1, NUM_VERTICES, 10));
		TTerrainMesh::LockBuffer buffer;
		REQUIRE(mesh->Lock(&buffer));
		std::memset(buffer.oVertices.apStreams[0], i,
		            NUM_VERTICES * (shader->IsHighEndTerrain()      ? 4
		                            : shader->IsTerrainDetailPass() ? 28
		                                                            : 20));
		std::memset(buffer.oIndices.pIndices, i, 10 * sizeof(unsigned short));
		mesh->Unlock(NUM_VERTICES, 10);
		constexpr std::size_t POSITION_OFFSET = 0x38;
		const float x = 16.0f * static_cast<float>(random.NextInt(0, 63));
		const float z = 16.0f * static_cast<float>(random.NextInt(0, 63));
		Write(mesh, POSITION_OFFSET, TVector3(x, random.NextFloat(-20.0f, 20.0f), z));
		meshes.push_back(mesh);
	}

	const auto call = [&](void (TTerrainShaderHAL::*ours)(), const char* theirs)
	{ side.CallShader(ours, theirs, shader); };
	for (int frame = 0; frame < 4; ++frame)
	{
		CAPTURE(frame);
		Log("frame", frame);
		kernel.SetTimeDelta(random.NextFloat(0.0f, 0.2f));
		side.GetContext().SetModelViewMatrix(ShaderSide::RandomMatrix(random));
		TMatrix44 worldView = ShaderSide::RandomMatrix(random);
		side.GetContext().SetWorldViewMatrix(worldView);
		TVector3 ambient(random.NextFloat(0.0f, 1.0f), 0.5f, 0.25f);
		TVector3 sun(random.NextFloat(0.0f, 1.0f), 0.75f, 0.125f);
		shader->SetLightColours(ambient, sun);
		shader->SetSkyBlend(random.NextInt(0, 4), random.NextInt(0, 4), random.NextFloat(-0.1f, 1.1f));

		for (TTerrainMesh* mesh : meshes)
		{
			const auto lod = [&] { return static_cast<unsigned char>(random.NextInt(0, 3)); };
			unsigned char lods[5];
			for (unsigned char& value : lods)
				value = lod();
			mesh->SetLODs(lods[0], lods[1], lods[2], lods[3], lods[4], random.NextInt(0, 2) == 0);
			Log("rendered", mesh->Render());

			std::vector<unsigned char> arrays[3];
			for (std::vector<unsigned char>& values : arrays)
				for (unsigned int i = 0; i < NUM_VERTICES; ++i)
					values.push_back(static_cast<unsigned char>(random.NextInt(0, 255)));
			shader->RenderToTexture(mesh, static_cast<unsigned int>(random.NextInt(0, 15)), arrays[0].data(),
			                        arrays[1].data(), arrays[2].data());
		}
		const bool envMap = random.NextInt(0, 2) == 0;
		if (envMap)
			shader->EnableRenderEnvMap(true);
		shader->Flush();
		call(&TTerrainShaderHAL::RenderWater, "?RenderWater@TTerrainShaderHAL@Toshi@@QAEXXZ");
		if (envMap)
			shader->EnableRenderEnvMap(false);
		call(&TTerrainShaderHAL::RenderSky, "?RenderSky@TTerrainShaderHAL@Toshi@@QAEXXZ");

		if (frame == 1)
		{
			shader->ClearEnvMap(0x12345678);
			// Another program took the screen.
			CHECK(shader->OnLostDevice());
			CHECK(shader->OnResetDevice());
			LogState(shader);
		}
		if (frame == 2)
		{
			shader->SetSkySize(static_cast<unsigned int>(random.NextInt(3, 30)),
			                   static_cast<unsigned int>(random.NextInt(2, 30)), random.NextFloat(1.0f, 100.0f),
			                   random.NextFloat(1.0f, 200.0f));
			shader->SetWaterSize(static_cast<unsigned int>(random.NextInt(3, 30)),
			                     static_cast<unsigned int>(random.NextInt(1, 30)), random.NextFloat(0.1f, 2.0f),
			                     random.NextFloat(0.1f, 2.0f));
			TVector3 colours[4];
			for (TVector3& colour : colours)
				colour =
				    TVector3(random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f));
			shader->SetLowEndSkyCols(colours[0], colours[1], colours[2], colours[3]);
			call(&TTerrainShaderHAL::RenderEnvMap, "?RenderEnvMap@TTerrainShaderHAL@Toshi@@QAEXXZ");
		}
	}

	shader->DestroyResource();
	renderer.FlushDyingResources();
	std::vector<std::string> log = LeaveOutSlices(s_aLog);
	if (!original)
	{
		// The original forgets to release the two buffers of the sky.
		for (int i = 0; i < 2; ++i)
		{
			REQUIRE(log.back().starts_with("Release "));
			log.pop_back();
		}
	}
	return log;
}

std::string ReadFile(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return {std::istreambuf_iterator(file), {}};
}

} // namespace

TEST_SUITE("TTerrainShader" * doctest::skip(!OriginalModule::TTerrainShaderD3D().IsLoaded()))
{
	TEST_CASE("draws as the original")
	{
		CompareShaders(50, [](bool original, unsigned int seed) { return UseShader(original, seed); },
		               {"CreateVertexShader", "CreatePixelShader", "SetVertexShaderConstant", "SetPixelShaderConstant",
		                "SetTransform", "SetTexture", "SetTextureStageState", "SetRenderState", "CreateTexture",
		                "Unlock", "Release", "DrawIndexedPrimitive", "DrawPrimitive"});
	}

	TEST_CASE("the numbers of the sun and the air")
	{
		CompareUnusedSky<TTerrainShaderHAL>(OriginalModule::TTerrainShaderD3D(), "TTerrainShaderHAL");
		CompareUnusedSky<TWaterShaderHAL>(OriginalModule::TTerrainShaderD3D(), "TWaterShaderHAL");
	}

	TEST_CASE("the picture of the sky's colours")
	{
		const auto draw = [](bool original)
		{
			const GamePrecisionScope precision;
			InputGenerator random(7);
			ShaderSide side(OriginalModule::TTerrainShaderD3D(), original, random);
			auto* shader = side.Create<TTerrainShaderHAL>("TTerrainShaderHAL", side.GetShaders());
			const std::filesystem::path path = std::filesystem::temp_directory_path() / "jpog_sky.ppm";
			std::string name = path.string();
			shader->RenderInscattering(name.data());
			std::string picture = ReadFile(path);
			std::filesystem::remove(path);
			shader->DestroyResource();
			side.GetRenderer().FlushDyingResources();
			return picture;
		};
		const std::string theirs = draw(true);
		const std::string ours = draw(false);
		REQUIRE(theirs.size() > std::size_t{1024} * 128 * 3);
		REQUIRE(ours.size() == theirs.size());
		std::size_t numDifferent = 0;
		for (std::size_t i = 0; i < ours.size(); ++i)
			numDifferent += ours[i] != theirs[i];
		CHECK(numDifferent == 0);
	}

	TEST_CASE("classes")
	{
		OriginalModule& module = OriginalModule::TTerrainShaderD3D();
		CompareClasses(module, TTerrainMaterialHAL::m_sClass, "?m_sClass@TTerrainMaterialHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TTerrainMeshHAL::m_sClass, "?m_sClass@TTerrainMeshHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TTerrainShaderHAL::m_sClass, "?m_sClass@TTerrainShaderHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TWaterMaterialHAL::m_sClass, "?m_sClass@TWaterMaterialHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TWaterMeshHAL::m_sClass, "?m_sClass@TWaterMeshHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TWaterShaderHAL::m_sClass, "?m_sClass@TWaterShaderHAL@Toshi@@2VTClass@2@A");
	}
}

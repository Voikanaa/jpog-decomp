#include "renderd3d/ShaderFixtures.h"
#include "support/ImportOverride.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrainshader/TGrassShaderHAL.h"

#include <array>
#include <cstring>
#include <doctest/doctest.h>
#include <string>
#include <utility>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

// Until our own TTerrainInterface exists (#66).
namespace Toshi
{

TTerrainShader* TTerrainInterface::GetTerrainShader()
{
	return OriginalModule::TTerrainInterface().Get<Method<TTerrainShader*>>(
	    "?GetTerrainShader@TTerrainInterface@Toshi@@QAEPAVTTerrainShader@2@XZ")(this);
}

float TTerrainInterface::GetLODHeight(float x, float z) const
{
	return OriginalModule::TTerrainInterface().Get<Method<float, float, float>>(
	    "?GetLODHeight@TTerrainInterface@Toshi@@QBEMMM@Z")(this, x, z);
}

} // namespace Toshi

namespace
{

template <class T> void Write(void* object, std::size_t offset, const T& value)
{
	std::memcpy(static_cast<unsigned char*>(object) + offset, &value, sizeof(value));
}

// The terrain shader with the functions that the grass uses, slots 51 and 60, and its two textures.
class GrassTerrainShader : public FakeTerrainShader
{
public:
	virtual void NoName49() {}
	virtual void NoName50() {}
	virtual bool IsHighEndTerrain() { return m_bHighEnd; }
	virtual void NoName52() {}
	virtual void NoName53() {}
	virtual void NoName54() {}
	virtual void NoName55() {}
	virtual void NoName56() {}
	virtual void NoName57() {}
	virtual void NoName58() {}
	virtual void NoName59() {}
	virtual bool IsCapableGrass() { return m_bCapable; }

	void SetTextures(IDirect3DTexture8* lowEnd, IDirect3DTexture8* highEnd)
	{
		Write(this, 0x204, lowEnd);
		Write(this, 0x338, highEnd);
	}

private:
	std::array<unsigned char, 0x340> m_aMembers = {};

public:
	bool m_bHighEnd = false;
	bool m_bCapable = true;
};
FakeClass<GrassTerrainShader> s_oGrassTerrainClass("TTestGrassTerrainShader", TShader::m_sClass);

// As much of the original's terrain as it needs to compute heights: 4 x 4 sections of 16 x 16 elements.
class FakeTerrain
{
public:
	static constexpr unsigned int SIZE = 4;

	FakeTerrain(TShader* shader, InputGenerator& random)
	{
		for (char& height : m_aHeights)
			height = static_cast<char>(random.NextInt(-128, 127));
		for (float& height : m_aSectionHeights)
			height = random.NextFloat(-20.0f, 20.0f);
		for (std::size_t i = 0; i < m_aSections.size(); i += 0x50)
			Write(m_aSections.data(), i + 0x18, random.NextInt(0, 3));
		Write(m_aHeightField.data(), 0x04, m_aHeights.data());
		Write(m_aHeightField.data(), 0x08, m_aSectionHeights.data());
		Write(m_aHeightField.data(), 0x2C, SIZE);
		Write(m_aHeightField.data(), 0x30, SIZE);
		Write(m_aHeightField.data(), 0x38, SIZE * 16);
		Write(m_aHeightField.data(), 0x3C, SIZE * 16);
		Write(m_aTerrain.data(), 0x28, m_aHeightField.data());
		Write(m_aTerrain.data(), 0x30, m_aSections.data());
		Write(m_aTerrain.data(), 0xD8, shader);
	}
	TTerrainInterface* Get() { return reinterpret_cast<TTerrainInterface*>(m_aTerrain.data()); }

private:
	std::array<char, SIZE * SIZE * 256> m_aHeights;
	std::array<float, SIZE * SIZE> m_aSectionHeights;
	alignas(4) std::array<unsigned char, SIZE * SIZE * 0x50> m_aSections = {};
	alignas(4) std::array<unsigned char, 0x40> m_aHeightField = {};
	alignas(4) std::array<unsigned char, 0x508> m_aTerrain = {};
};

// Gives the renderer a kernel whose time stands still.
class FakeKernel
{
public:
	explicit FakeKernel(TRenderInterface& renderer)
	{
		constexpr std::size_t KERNEL_OFFSET = 0x1C; // in the renderer
		Write(&renderer, KERNEL_OFFSET, Get());
		REQUIRE(renderer.GetKernelInterface() == Get());
	}
	void SetTime(float seconds)
	{
		Write(Get()->GetSystemTimer(), sizeof(long long), seconds);
		REQUIRE(Get()->GetSystemTimer()->GetCurrent() == seconds);
	}

private:
	TKernelInterface* Get() { return reinterpret_cast<TKernelInterface*>(m_aBytes.data()); }

	alignas(8) std::array<unsigned char, sizeof(TKernelInterface)> m_aBytes = {};
};

// Loads the texture files.
class GrassTextureFactory : public FakeTextureFactory
{
public:
	TTextureResource* CreateTextureFromFile(const char* name, unsigned int flags) override
	{
		Log("load", std::string(name), flags);
		return m_pSide->CreateTexture(16);
	}
	ShaderSide* m_pSide = nullptr;
};
FakeClass<GrassTextureFactory> s_oGrassTextureClass("TTestGrassTextureFactory", TTextureFactory::m_sClass);

// Seeds the random numbers.
BOOL WINAPI GetFixedCounter(LARGE_INTEGER* counter)
{
	counter->QuadPart = 0x123456789ABC;
	return TRUE;
}

class FixedSeed
{
	ImportOverride m_oOurs{GetModuleHandleW(nullptr), "QueryPerformanceCounter",
	                       reinterpret_cast<void*>(&GetFixedCounter)};
	ImportOverride m_oOriginal{GetModuleHandleW(L"TKernelInterface.dll"), "QueryPerformanceCounter",
	                           reinterpret_cast<void*>(&GetFixedCounter)};
};

TMatrix44 RandomCamera(InputGenerator& random)
{
	TMatrix44 matrix(TMatrix44::IDENTITY);
	matrix.RotateX(random.NextFloat(-3.0f, 3.0f));
	matrix.RotateY(random.NextFloat(-3.0f, 3.0f));
	for (unsigned int column = 0; column < 3; ++column)
		matrix(3, column) = random.NextFloat(-60.0f, 60.0f);
	return matrix;
}

void LogState(ShaderSide& side, TGrassShaderHAL* shader)
{
	Log("state", shader->IsValid(), shader->IsLightScattering(), shader->IsGrass(), shader->IsCapableGrass(nullptr),
	    side.CallShader(&TGrassShaderHAL::HighEndGrassStatus, "?HighEndGrassStatus@TGrassShaderHAL@Toshi@@QAE_NXZ",
	                    shader));
	LogBits("near ", shader->GetAlphaNear());
	LogBits("far ", shader->GetAlphaFar());
}

// Leaves out what differs on purpose.
std::vector<std::string> Normalise(std::vector<std::string> log)
{
	for (std::string& line : log)
	{
		// The fourth part of the position is whatever was in the memory; the shader doesn't read it.
		if (line.starts_with("SetVertexShaderConstant 4 "))
			line.resize(line.size() - 8);
	}
	return log;
}

std::vector<std::string> UseShader(bool original, unsigned int seed)
{
	const GamePrecisionScope precision;
	InputGenerator random(seed);
	ShaderSide side(OriginalModule::TTerrainShaderD3D(), original, random);
	ShaderRenderer& renderer = side.GetRenderer();
	FakeDevice& device = renderer.GetFakeDevice();
	device.m_uiVertexShaderVersion = random.NextInt(0, 3) == 0 ? 0xFFFE0100 : 0xFFFE0101;
	device.m_uiPixelShaderVersion = random.NextInt(0, 3) == 0 ? 0xFFFF0100 : 0xFFFF0101;
	device.m_eCreateVertexShader = random.NextInt(0, 15) == 0 ? E_FAIL : S_OK;
	device.m_eCreatePixelShader = random.NextInt(0, 15) == 0 ? E_FAIL : S_OK;
	device.m_uiMaxSimultaneousTextures = static_cast<DWORD>(random.NextInt(1, 8));
	device.m_uiTextureOpCaps = random.NextInt(0, 3) == 0 ? 0xF7 : 0x8;
	renderer.GetCard().m_bHardwareTransform = random.NextInt(0, 3) != 0;
	FakeKernel kernel(renderer);

	auto* terrainShader =
	    static_cast<GrassTerrainShader*>(renderer.CreateResource(&s_oGrassTerrainClass, "t", nullptr));
	terrainShader->m_bHighEnd = random.NextInt(0, 1) != 0;
	terrainShader->m_bCapable = random.NextInt(0, 3) != 0;
	auto* lowEndTexture = static_cast<TTextureResourceHAL*>(side.CreateTexture(4));
	auto* highEndTexture = static_cast<TTextureResourceHAL*>(side.CreateTexture(8));
	lowEndTexture->Validate();
	highEndTexture->Validate();
	const auto getTexture = [&](TTextureResourceHAL* texture)
	{
		return side.Call(&TTextureResourceHAL::GetD3DTexture,
		                 "?GetD3DTexture@TTextureResourceHAL@Toshi@@QAEPAUIDirect3DTexture8@@XZ", texture);
	};
	terrainShader->SetTextures(random.NextInt(0, 3) == 0 ? nullptr : getTexture(lowEndTexture),
	                           getTexture(highEndTexture));
	FakeTerrain terrain(terrainShader, random);
	auto* files = static_cast<GrassTextureFactory*>(renderer.CreateResource(&s_oGrassTextureClass, "f", nullptr));
	files->m_pSide = &side;
	renderer.SetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY, files);
	auto* indices = side.Create<TIndexFactoryResource>("TIndexFactoryResource");
	static_cast<TIndexFactoryResourceInterface*>(indices)->Create(5000, 0);
	renderer.SetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS, indices);
	s_aLog.clear();

	auto* shader = side.Create<TGrassShaderHAL>("TGrassShaderHAL", side.GetShaders());
	{
		const FixedSeed fixedSeed;
		CHECK(shader->Create(terrain.Get()));
	}
	LogState(side, shader);
	shader->SetLightScattering(random.NextInt(0, 3) != 0);
	Log("capable", shader->IsCapableGrass(reinterpret_cast<TTerrainShader*>(terrainShader)));
	const TVector2* centres =
	    side.CallShader(&TGrassShaderHAL::GetType1CentreArray,
	                    "?GetType1CentreArray@TGrassShaderHAL@Toshi@@QAEPAVTVector2@2@XZ", shader);
	Log("centres", BytesText(centres, 128 * sizeof(*centres)));

	std::vector<TGrassMeshHAL*> meshes;
	for (int i = 0; i < 4; ++i)
	{
		auto* mesh = static_cast<TGrassMeshHAL*>(shader->CreateMesh("mesh"));
		const TVector3 position(static_cast<float>(random.NextInt(0, 3) * 16), random.NextFloat(-5.0f, 5.0f),
		                        static_cast<float>(random.NextInt(0, 3) * 16));
		device.m_eCreateVertexBuffer = random.NextInt(0, 7) == 0 ? E_FAIL : S_OK;
		Log("create", mesh->Create(random.NextInt(0, 9) == 0 ? 1 : 0, position), mesh->IsCreated());
		device.m_eCreateVertexBuffer = S_OK;
		meshes.push_back(mesh);
	}

	for (int frame = 0; frame < 4; ++frame)
	{
		kernel.SetTime(random.NextFloat(0.0f, 500.0f));
		if (random.NextInt(0, 3) == 0)
			shader->SetLightScattering(random.NextInt(0, 1) != 0);
		if (random.NextInt(0, 3) == 0)
		{
			shader->SetAlphaNear(random.NextFloat(10.0f, 50.0f));
			shader->SetAlphaFar(random.NextFloat(60.0f, 120.0f));
		}
		if (random.NextInt(0, 3) == 0)
			shader->EnableGrass(random.NextInt(0, 1) != 0);
		if (random.NextInt(0, 7) == 0)
			shader->ResetGrass(terrain.Get());
		LogState(side, shader);
		TRenderContextD3D& context = side.GetContext();
		context.SetWorldViewMatrix(RandomCamera(random));
		context.SetModelViewMatrix(RandomCamera(random));
		context.Update();
		for (TGrassMeshHAL* mesh : meshes)
		{
			if (random.NextInt(0, 3) == 0)
				continue;
			Log("rendered", mesh->Render());
			LogBits("centre ",
			        side.CallShader(&TGrassMeshHAL::GetAverageWorldspaceCentre,
			                        "?GetAverageWorldspaceCentre@TGrassMeshHAL@Toshi@@QAEAAVTVector3@2@XZ", mesh));
		}
		side.FlushShaders();
		if (frame == 1)
		{
			// Another program took the screen.
			CHECK(shader->OnLostDevice());
			LogState(side, shader);
			CHECK(shader->OnResetDevice());
			LogState(side, shader);
			meshes[0]->Invalidate();
			if (random.NextInt(0, 1) == 0)
			{
				meshes[1]->DestroyResource();
				renderer.FlushDyingResources();
				meshes.erase(meshes.begin() + 1);
			}
		}
	}
	shader->DestroyResource();
	renderer.FlushDyingResources();
	std::vector<std::string> log = Normalise(std::move(s_aLog));
	renderer.SetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY, nullptr);
	return log;
}

} // namespace

TEST_SUITE("TGrassShader" * doctest::skip(!OriginalModule::TTerrainShaderD3D().IsLoaded()))
{
	TEST_CASE("draws as the original")
	{
		CompareShaders(200, [](bool original, unsigned int seed) { return UseShader(original, seed); },
		               {"CreateVertexShader", "DeleteVertexShader", "CreatePixelShader", "DeletePixelShader",
		                "SetVertexShaderConstant", "SetTransform", "SetTexture", "SetTextureStageState",
		                "CreateVertexBuffer", "Unlock", "Release", "DrawIndexedPrimitive", "load"});
	}

	TEST_CASE("the numbers of the sun and the air")
	{
		CompareUnusedSky<TGrassShaderHAL>(OriginalModule::TTerrainShaderD3D(), "TGrassShaderHAL");
	}

	TEST_CASE("classes")
	{
		OriginalModule& module = OriginalModule::TTerrainShaderD3D();
		CompareClasses(module, TGrassMaterialHAL::m_sClass, "?m_sClass@TGrassMaterialHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TGrassMeshHAL::m_sClass, "?m_sClass@TGrassMeshHAL@Toshi@@2VTClass@2@A");
		CompareClasses(module, TGrassShaderHAL::m_sClass, "?m_sClass@TGrassShaderHAL@Toshi@@2VTClass@2@A");
	}
}

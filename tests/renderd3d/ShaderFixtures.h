#pragma once

// What the tests of the shader DLLs (Shaders/D3D) share.

#include "renderd3d/D3DRenderer.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TSkinMesh.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TRenderContextD3D.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"
#include "toshi/renderd3d/TVertexBlockResource.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <doctest/doctest.h>
#include <map>
#include <string>
#include <vector>

namespace jpog::test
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
class FakeTerrainShader : public Toshi::TShader
{
public:
	void Render(Toshi::TRenderPacket*) override {}
	JPOG_EMPTY_SLOTS(Slot1)
	JPOG_EMPTY_SLOTS(Slot2)
	JPOG_EMPTY_SLOTS(Slot3)
	JPOG_EMPTY_SLOTS(Slot4)
	JPOG_EMPTY_SLOTS(Slot5)
	JPOG_EMPTY_SLOTS(Slot6)
	virtual Toshi::TSun* GetSun() { return &m_oSun; }

private:
	Toshi::TSun m_oSun{0.7f, 80.0f};
};
#undef JPOG_EMPTY_SLOTS
inline FakeClass<FakeTerrainShader> s_oTerrainClass("TTestTerrainShader", Toshi::TShader::m_sClass);

// A graphics card with a name, and with or without hardware for moving vertices.
class FakeCard : public Toshi::TRenderAdapter, public DisplayDevice
{
public:
	Toshi::TCString m_sDescription = "card";
	bool m_bHardwareTransform = true;

	Toshi::TRenderAdapter* GetAdapter() const override { return const_cast<FakeCard*>(this); }
	bool SupportsHardwareTransfomations() const override { return m_bHardwareTransform; }

	int GetIndex() override { return 0; }
	const Toshi::TCString& GetDriver() override { return m_sDescription; }
	const Toshi::TCString& GetDescription() override { return m_sDescription; }
	unsigned int GetProductID() override { return 0; }
	unsigned int GetVersion() override { return 0; }
	unsigned int GetSubVersion() override { return 0; }
	unsigned int GetBuild() override { return 0; }
	const Identifier* GetIdentifier() override { return nullptr; }
	int GetNumSupportedDevices() override { return 1; }
};

// Changes a member that the classes don't give access to.
template <class T> void Write(void* object, std::size_t offset, const T& value)
{
	std::memcpy(static_cast<unsigned char*>(object) + offset, &value, sizeof(value));
}

class ShaderRenderer : public D3DRenderer
{
public:
	ShaderRenderer() { m_bInScene = true; }
	Toshi::TRenderAdapter::Mode::Device* GetCurrentDevice() const override { return const_cast<FakeCard*>(&m_oCard); }
	FakeCard& GetCard() { return m_oCard; }
	void SetSystemResource(SYSRESOURCES index, Toshi::TResource* resource) { m_apSystemResources[index] = resource; }

private:
	FakeCard m_oCard;
};

// Gives the renderer a kernel whose time stands still.
class FakeKernel
{
public:
	explicit FakeKernel(Toshi::TRenderInterface& renderer)
	{
		constexpr std::size_t KERNEL_OFFSET = 0x1C; // in the renderer
		Write(&renderer, KERNEL_OFFSET, Get());
		Write(Get(), SCHEDULER_OFFSET, m_aScheduler.data());
		REQUIRE(renderer.GetKernelInterface() == Get());
	}
	void SetTimeDelta(float seconds)
	{
		Write(Get()->GetScheduler(), 0x24, seconds);
		REQUIRE(Get()->GetScheduler()->GetCurrentTimeDelta() == seconds);
	}
	void SetTime(float seconds)
	{
		Write(Get()->GetSystemTimer(), sizeof(long long), seconds);
		REQUIRE(Get()->GetSystemTimer()->GetCurrent() == seconds);
	}

private:
	Toshi::TKernelInterface* Get() { return reinterpret_cast<Toshi::TKernelInterface*>(m_aBytes.data()); }

	static constexpr std::size_t SCHEDULER_OFFSET = 0x30; // in the kernel

	alignas(8) std::array<unsigned char, sizeof(Toshi::TKernelInterface)> m_aBytes = {};
	alignas(4) std::array<unsigned char, sizeof(Toshi::TScheduler)> m_aScheduler = {};
};

// A shader DLL of the original or our code for it, on our renderer with a fake device.
class ShaderSide : public D3DSide
{
public:
	static constexpr int VERTEX_SIZE = 24; // position, colour and texture coordinates

	ShaderSide(OriginalModule& module, bool original, InputGenerator& random) : D3DSide(original), m_oModule(module)
	{
		if (original)
		{
			REQUIRE(m_oModule.IsLoaded());
			SetOriginalInterface(&m_oRenderer);
		}
		Toshi::TVertexFactoryFormat format = {};
		format.m_uiNumStreams = 1;
		format.m_aStreams[0].uiVertexSize = VERTEX_SIZE;
		auto* vertices = Create<Toshi::TVertexFactoryResource>("TVertexFactoryResource");
		static_cast<Toshi::TVertexFactoryResourceInterface*>(vertices)->Create(&format, 200, 0);
		format.m_aStreams[0].uiVertexSize = Toshi::TSkinMesh::VERTEX_SIZE;
		auto* skinVertices = Create<Toshi::TVertexFactoryResource>("TVertexFactoryResource");
		static_cast<Toshi::TVertexFactoryResourceInterface*>(skinVertices)->Create(&format, 200, 0);
		auto* indices = Create<Toshi::TIndexFactoryResource>("TIndexFactoryResource");
		static_cast<Toshi::TIndexFactoryResourceInterface*>(indices)->Create(500, 0);
		m_oRenderer.SetSystemResource(Toshi::TRenderInterface::SYSRESOURCE_VFSYSVNDUV1, vertices);
		m_oRenderer.SetSystemResource(Toshi::TRenderInterface::SYSRESOURCE_VFSKIN, skinVertices);
		m_oRenderer.SetSystemResource(Toshi::TRenderInterface::SYSRESOURCE_IFSYS, indices);
		m_pTextures = Create<Toshi::TTextureFactoryHAL>("TTextureFactoryHAL");
		m_oRenderer.CreateResource(&s_oTerrainClass, random.NextInt(0, 9) == 0 ? "other" : "SHTERRAIN", nullptr);
		m_pShaders = m_oRenderer.CreateResource(&s_oTerrainClass, "shaders", nullptr);
		m_oRenderer.SetSystemResource(Toshi::TRenderInterface::SYSRESOURCE_SHADERS, m_pShaders);

		m_apResources = {m_pTextures, vertices, skinVertices, indices, m_pShaders};

		m_oContext.SetViewportParameters({0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f});
		m_oContext.SetProjectionParameters({320.0f, 240.0f, random.NextFloat(100.0f, 900.0f),
		                                    random.NextFloat(100.0f, 900.0f), 1.0f, random.NextFloat(50.0f, 900.0f)});
		m_oContext.SetModelViewMatrix(RandomMatrix(random));
		m_oContext.SetFogColour(random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f),
		                        random.NextFloat(0.0f, 1.0f));
		m_oContext.SetAmbientColour(random.NextFloat(0.0f, 1.0f), 0.25f, 0.5f);
		m_oContext.SetFogDistance(random.NextFloat(0.0f, 50.0f), random.NextFloat(60.0f, 900.0f));
		m_oContext.GetSun().Set(random.NextFloat(0.0f, 1.5f), random.NextFloat(1.0f, 100.0f),
		                        Toshi::TVector3(0.1f, 0.2f, 0.3f), 0.5f);
		m_oContext.GetAtmosphere().SetNear(random.NextFloat(0.0f, 0.4f));
		m_oContext.GetAtmosphere().SetFar(random.NextFloat(0.5f, 1.0f));
		m_oContext.GetAtmosphere().SetAtmHGg(random.NextFloat(0.0f, 0.9f));
		m_oContext.Update();
		m_oRenderer.SetCurrentRenderContext(&m_oContext);
	}

	~ShaderSide()
	{
		for (Toshi::TResource* resource : m_apResources)
		{
			m_oRenderer.DestroyResource(resource);
			m_oRenderer.FlushDyingResources();
		}
		if (IsOriginal())
			SetOriginalInterface(nullptr);
	}

	ShaderRenderer& GetRenderer() { return m_oRenderer; }
	Toshi::TRenderContextD3D& GetContext() { return m_oContext; }

	Toshi::TResource* GetShaders() { return m_pShaders; }

	template <class Class> Class* Create(const char* name, Toshi::TResource* parent = nullptr)
	{
		return static_cast<Class*>(
		    m_oRenderer.CreateResource(FindClass(*this, name, Class::m_sClass), nullptr, parent));
	}
	Toshi::TTextureResource* CreateTexture(unsigned int size)
	{
		m_aPixels.resize(std::size_t{size} * size * 4);
		Toshi::TTextureResource* texture =
		    m_pTextures->CreateEx(m_aPixels.data(), static_cast<unsigned int>(m_aPixels.size()), size, size, 1,
		                          Toshi::TEXTUREFORMAT_A8R8G8B8, 0);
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
		const auto function = m_oModule.Get<Method<Result, Parameters...>>(theirs);
		REQUIRE_MESSAGE(function != nullptr, "export not found: " << doctest::String(theirs));
		return function(object, arguments...);
	}

	static Toshi::TMatrix44 RandomMatrix(InputGenerator& random)
	{
		Toshi::TMatrix44 matrix(Toshi::TMatrix44::IDENTITY);
		for (unsigned int row = 0; row < 4; ++row)
			for (unsigned int column = 0; column < 3; ++column)
				matrix(row, column) = random.NextFloat(-3.0f, 3.0f);
		return matrix;
	}

private:
	OriginalModule& m_oModule;
	std::vector<unsigned char> m_aPixels;
	ShaderRenderer m_oRenderer;
	Toshi::TRenderContextD3D m_oContext{*m_oRenderer.Get()};
	Toshi::TTextureFactoryHAL* m_pTextures;
	Toshi::TResource* m_pShaders;
	std::vector<Toshi::TResource*> m_apResources;
};

// Runs `use(original, seed)` on both sides and compares the logs. All of `calls` have to happen, because two empty logs
// are equal too.
template <class Use> void CompareShaders(unsigned int numSeeds, Use use, std::initializer_list<const char*> calls)
{
	std::map<std::string, int> counts;
	for (unsigned int seed = 1; seed <= numSeeds; ++seed)
	{
		INFO("seed ", seed);
		const std::vector<std::string> original = use(true, seed);
		const std::vector<std::string> ours = use(false, seed);
		for (std::size_t i = 0; i < std::min(original.size(), ours.size()); ++i)
		{
			CAPTURE(i);
			REQUIRE(ours[i] == original[i]);
		}
		REQUIRE(ours.size() == original.size());
		for (const std::string& line : ours)
			++counts[line.substr(0, line.find(' '))];
	}
	for (const char* name : calls)
	{
		CAPTURE(name);
		CHECK(counts[name] > 100);
	}
}

// The names and versions of a class and its parents.
inline void CompareClasses(OriginalModule& module, const Toshi::TClass& ours, const char* symbol)
{
	const auto* theirs = module.Get<const Toshi::TClass*>(symbol);
	REQUIRE(theirs != nullptr);
	for (const Toshi::TClass* mine = &ours; mine != nullptr; mine = mine->GetParent(), theirs = theirs->GetParent())
	{
		REQUIRE(theirs != nullptr);
		CHECK(std::string(theirs->GetName()) == mine->GetName());
		CHECK(theirs->GetVersion() == mine->GetVersion());
	}
}

// The functions for a sun and an atmosphere that the shader doesn't use.
template <class Shader> void CompareUnusedSky(OriginalModule& module, const char* name)
{
	const GamePrecisionScope precision;
	const auto use = [&](bool original)
	{
		InputGenerator numbers(5);
		ShaderSide side(module, original, numbers);
		auto* shader = side.Create<Shader>(name, side.GetShaders());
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

} // namespace jpog::test

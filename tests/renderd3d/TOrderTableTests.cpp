#include "renderd3d/D3DRenderer.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TMesh.h"
#include "toshi/renderd3d/TOrderTable.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <memory>
#include <new>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

class LogMaterial : public TMaterial
{
public:
	void PreRender() override { s_aLog.push_back(std::string("PreRender ") + GetName()); }
	void PostRender() override { s_aLog.push_back(std::string("PostRender ") + GetName()); }
};

// Draws the packets of its order table by logging them.
class TableShader : public TShader
{
public:
	void Flush() override
	{
		if (m_pTable != nullptr)
			m_pTable->Render();
	}
	void Render(TRenderPacket* packet) override
	{
		s_aLog.push_back(std::string("mesh ") + packet->GetMesh()->GetName());
		LogBits("fade ", packet->GetAlphaFade());
	}

	TOrderTable* m_pTable = nullptr;
};

class PacketMesh : public TMesh
{
public:
	bool Render() override { return true; }
	void SetTableShader(TShader* shader) { SetShader(shader); }
};

FakeClass<TableShader> s_oTableShaderClass("TTableShader", TShader::m_sClass);

} // namespace

TEST_SUITE("TOrderTable")
{
	TEST_CASE("materials")
	{
		TOrderTable table(nullptr, 2, 4);
		LogMaterial materials[3];
		CHECK(table.GetMaxMaterials() == 2);
		TRegMaterial* first = table.RegisterMaterial(&materials[0]);
		REQUIRE(first != nullptr);
		CHECK(table.RegisterMaterial(&materials[0]) == first);
		CHECK(materials[0].GetRegMaterial() == first);
		CHECK(first->GetOrderTable() == &table);
		CHECK(table.RegisterMaterial(&materials[1]) != nullptr);
		CHECK(table.RegisterMaterial(&materials[2]) == nullptr);
		CHECK(table.GetNumMaterials() == 2);
		table.DeregisterMaterial(first);
		CHECK(materials[0].GetRegMaterial() == nullptr);
		CHECK(table.GetNumMaterials() == 1);
		CHECK(table.RegisterMaterial(&materials[2]) == first);
		table.DeregisterAllMaterials();
		CHECK(table.GetNumMaterials() == 0);
	}

	TEST_CASE("a full table")
	{
		TOrderTable table(nullptr, 1, 3);
		LogMaterial material;
		PacketMesh mesh;
		TRegMaterial* registered = table.RegisterMaterial(&material);
		CHECK(registered->AddRenderPacket(&mesh) != nullptr);
		CHECK(registered->AddRenderPacket(&mesh) != nullptr);
		CHECK(registered->AddRenderPacket(&mesh) == nullptr);
		CHECK(registered->AddRenderPacket(&mesh) == nullptr);
		CHECK(table.GetNumRendPackets() == 2);
		CHECK(registered->GetRenderPackets()->GetNext() != nullptr);
	}

	TEST_CASE("packets")
	{
		TRenderPacket packet;
		CHECK(packet.GetTextureFade() == 1.0f);
		CHECK(packet.GetAlphaFade() == 1.0f);
		packet.SetTextureFade(0.5f);
		CHECK(packet.GetTextureFade() == 127 * (1.0f / 255.0f));
	}
}

namespace
{

// Uses an order table at random, in the original or in ours, and returns what it did.
std::vector<std::string> RunTable(const D3DSide& side, unsigned int seed)
{
	s_aLog.clear();
	InputGenerator random(seed);
	D3DRenderer renderer;
	renderer.CreateSystemResources();
	TResource* shaders = renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHADERS);
	auto* shader = static_cast<TableShader*>(renderer.CreateResource(&s_oTableShaderClass, "table", shaders));
	reinterpret_cast<bool*>(&renderer)[8] = true; // in a scene

	const unsigned int maxMaterials = static_cast<unsigned int>(random.NextInt(1, 8));
	alignas(TOrderTable) unsigned char memory[sizeof(TOrderTable)];
	auto* table = reinterpret_cast<TOrderTable*>(memory);
	if (side.IsOriginal())
	{
		OriginalModule::TRenderD3DInterface().Get<Method<void, TShader*, unsigned int, unsigned int>>(
		    "??0TOrderTable@Toshi@@QAE@PAVTShader@1@II@Z")(table, shader, maxMaterials, 200);
	}
	else
	{
		new (memory) TOrderTable(shader, maxMaterials, 200);
		shader->m_pTable = table;
	}

	{
		std::vector<std::unique_ptr<LogMaterial>> materials;
		std::vector<std::unique_ptr<PacketMesh>> meshes;
		for (int i = 0; i < 10; ++i)
		{
			materials.push_back(std::make_unique<LogMaterial>());
			materials.back()->SetName(("material" + std::to_string(i)).c_str());
			materials.back()->SetFlags(static_cast<unsigned int>(random.NextInt(0, 3)));
			meshes.push_back(std::make_unique<PacketMesh>());
			meshes.back()->SetName(("mesh" + std::to_string(i)).c_str());
			meshes.back()->SetTableShader(shader);
		}
		for (int frame = 0; frame < 5; ++frame)
		{
			for (int step = random.NextInt(0, 30); step > 0; --step)
			{
				TMaterial* material = materials[static_cast<std::size_t>(random.NextInt(0, 9))].get();
				TRegMaterial* registered = side.Call(
				    &TOrderTable::RegisterMaterial,
				    "?RegisterMaterial@TOrderTable@Toshi@@QAEPAVTRegMaterial@2@PAVTMaterial@2@@Z", table, material);
				s_aLog.push_back(registered == nullptr ? "full" : "registered");
				if (registered == nullptr)
					continue;
				TRenderPacket* packet =
				    side.Call(&TRegMaterial::AddRenderPacket,
				              "?AddRenderPacket@TRegMaterial@Toshi@@QAEPAVTRenderPacket@2@PAVTMesh@2@@Z", registered,
				              meshes[static_cast<std::size_t>(random.NextInt(0, 9))].get());
				packet->SetAlphaFade(random.NextFloat(0.0f, 1.0f));
			}
			LogBits("packets ", table->GetNumRendPackets());
			LogBits("materials ", table->GetNumMaterials());
			if (side.IsOriginal())
			{
				// TRenderInterface_GetFlushShaderSorted is `movzx eax, byte ptr [flag]; ret`. FlushShaders sets the
				// flag, but the original's doesn't take our shader for one.
				const auto* code = OriginalRender<const unsigned char*>("_TRenderInterface_GetFlushShaderSorted@0");
				REQUIRE((code[0] == 0x0F && code[1] == 0xB6 && code[2] == 0x05));
				bool* sorted;
				std::memcpy(&sorted, code + 3, sizeof(sorted));
				for (const bool value : {false, true})
				{
					*sorted = value;
					side.Call(&TOrderTable::Render, "?Render@TOrderTable@Toshi@@QAEXXZ", table);
				}
			}
			else
			{
				renderer.FlushShaders();
			}
			if (random.NextInt(0, 1) == 0)
			{
				TRegMaterial* registered = materials[static_cast<std::size_t>(random.NextInt(0, 9))]->GetRegMaterial();
				if (registered != nullptr)
				{
					side.Call(&TOrderTable::DeregisterMaterial,
					          "?DeregisterMaterial@TOrderTable@Toshi@@QAEXPAVTRegMaterial@2@@Z", table, registered);
				}
			}
		}
		if (side.IsOriginal())
			OriginalModule::TRenderD3DInterface().Get<Method<void>>("??1TOrderTable@Toshi@@QAE@XZ")(table);
		else
			table->~TOrderTable();
		for (const auto& material : materials)
			CHECK(material->GetRegMaterial() == nullptr);
	}
	shader->m_pTable = nullptr;
	// The other shaders of the renderer, which only ours flushes.
	std::erase_if(s_aLog, [](const std::string& line) { return line.starts_with("Flush "); });
	return std::move(s_aLog);
}

} // namespace

TEST_SUITE("TOrderTable (differential)" * doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	TEST_CASE("random use")
	{
		for (unsigned int seed = 1; seed <= 200; ++seed)
		{
			INFO("seed ", seed);
			CHECK(RunTable(D3DSide(true), seed) == RunTable(D3DSide(false), seed));
		}
	}

	TEST_CASE("packets")
	{
		alignas(TRenderPacket) unsigned char memory[sizeof(TRenderPacket)] = {};
		OriginalModule::TRenderD3DInterface().Get<Method<void>>("??0TRenderPacket@Toshi@@QAE@XZ")(memory);
		TRenderPacket ours;
		auto* theirs = reinterpret_cast<TRenderPacket*>(memory);
		CHECK(std::memcmp(&ours.GetAmbient(), &theirs->GetAmbient(), 0x28) == 0); // colours, direction and alpha fade
		const GamePrecisionScope precision;
		InputGenerator random(1);
		for (int i = 0; i < 2000; ++i)
		{
			const float fade = i < 300 ? static_cast<float>(i) / 255.0f : random.NextFloat(-2.0f, 2.0f);
			float results[2];
			for (const bool original : {true, false})
			{
				const D3DSide side(original);
				side.Call(&TRenderPacket::SetTextureFade, "?SetTextureFade@TRenderPacket@Toshi@@QAEXM@Z", &ours, fade);
				results[original] =
				    side.Call(&TRenderPacket::GetTextureFade, "?GetTextureFade@TRenderPacket@Toshi@@QAEMXZ", &ours);
			}
			CHECK(results[0] == results[1]);
		}
	}
}

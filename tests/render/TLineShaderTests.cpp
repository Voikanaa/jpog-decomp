#include "render/FakeRenderer.h"
#include "render/OriginalRender.h"
#include "support/FloatCompare.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/lineshader/TLineShader.h"

#include <cstring>
#include <doctest/doctest.h>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

// Remembers the last primitive.
class LineRenderer : public FakeRenderer
{
public:
	void RenderIndexPrimitive(PRIMITIVETYPE type, unsigned int numVertices, unsigned int numPrimitives,
	                          const unsigned short* indices, const void* vertices, unsigned short stride) override
	{
		m_aNumbers = {static_cast<unsigned int>(type), numVertices, numPrimitives, stride, indices[0], indices[1]};
		m_aVertices.resize(std::size_t{numVertices} * stride);
		std::memcpy(m_aVertices.data(), vertices, m_aVertices.size());
	}

	std::vector<unsigned int> m_aNumbers;
	std::vector<unsigned char> m_aVertices;
};

} // namespace

TEST_SUITE("TLineShader")
{
	TEST_CASE("drawing a line")
	{
		LineRenderer renderer;
		const TClass* type = TClass::Find("TLineShaderHAL", nullptr);
		REQUIRE(type == &TLineShaderHAL::m_sClass);
		auto* shader = static_cast<TLineShaderHAL*>(renderer.CreateResource(type, "SHLINE", nullptr));
		REQUIRE(shader != nullptr);
		CHECK(shader->Create());
		CHECK(shader->Validate());
		CHECK(shader->CreateMaterial("material") == nullptr);
		CHECK(shader->CreateMesh("mesh") == nullptr);
		TVector3 from(1.0f, 2.0f, 3.0f);
		TVector3 to(4.0f, 5.0f, 6.0f);
		shader->RenderLine(from, to, 0xFF112233, 0x80445566);
		CHECK(renderer.m_aNumbers == std::vector<unsigned int>{1, 2, 1, 16, 0, 1});
		REQUIRE(renderer.m_aVertices.size() == 32);
		float values[8];
		std::memcpy(values, renderer.m_aVertices.data(), sizeof(values));
		CHECK(values[1] == 2.0f);
		CHECK(values[6] == 6.0f);
		unsigned int colours[8];
		std::memcpy(colours, renderer.m_aVertices.data(), sizeof(colours));
		CHECK(colours[3] == 0xFF112233);
		CHECK(colours[7] == 0x80445566);
	}

	TEST_CASE("materials and meshes")
	{
		TLineShaderHAL shader;
		TLineMaterialHAL material;
		TLineMeshHAL mesh;
		material.SetShader(&shader);
		mesh.SetShader(&shader);
		mesh.SetMaterial(&material);
		CHECK(material.GetShader() == &shader);
		CHECK(mesh.GetShader() == &shader);
		CHECK(mesh.GetMaterial() == &material);
		CHECK(TLineMeshHAL(mesh).GetMaterial() == &material);
		CHECK(TLineMesh::m_sClass.CreateObject() == nullptr);
		CHECK(TLineMeshHAL::m_sClass.IsA(TMesh::m_sClass));
		CHECK(TLineMaterialHAL::m_sClass.IsA(TMaterial::m_sClass));
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_SUITE("TLineShader (differential)" * doctest::skip(!OriginalModule::TLineShaderD3D().IsLoaded()))
{
	TEST_CASE("RenderLine")
	{
		// The original's function on our shader: the layout is the same.
		const auto theirs =
		    OriginalModule::TLineShaderD3D().Get<Method<void, TVector3&, TVector3&, unsigned, unsigned>>(
		        "?RenderLine@TLineShaderHAL@Toshi@@UAEXAAVTVector3@2@0II@Z");
		REQUIRE(theirs != nullptr);
		LineRenderer renderer;
		auto* shader =
		    static_cast<TLineShaderHAL*>(renderer.CreateResource(&TLineShaderHAL::m_sClass, "SHLINE", nullptr));
		InputGenerator random(1);
		for (int i = 0; i < 1000; ++i)
		{
			TVector3 from(random.NextFloat(-1e6f, 1e6f), random.NextFloat(-1.0f, 1.0f), random.NextFloat(-9.0f, 9.0f));
			TVector3 to(random.NextFloat(-1e6f, 1e6f), random.NextFloat(-1.0f, 1.0f), random.NextFloat(-9.0f, 9.0f));
			const auto colour = static_cast<unsigned int>(random.NextInt(-0x7FFFFFFF, 0x7FFFFFFF));
			theirs(shader, from, to, colour, ~colour);
			const auto numbers = std::move(renderer.m_aNumbers);
			const auto vertices = std::move(renderer.m_aVertices);
			shader->RenderLine(from, to, colour, ~colour);
			REQUIRE(numbers == renderer.m_aNumbers);
			REQUIRE(vertices == renderer.m_aVertices);
		}
	}

	TEST_CASE("classes")
	{
		const auto compare = [](const TClass& ours, const char* symbol)
		{
			auto* theirs = OriginalModule::TLineShaderD3D().Get<TClass*>(symbol);
			REQUIRE(theirs != nullptr);
			CHECK(std::strcmp(theirs->GetName(), ours.GetName()) == 0);
			CHECK(std::strcmp(theirs->GetParent()->GetName(), ours.GetParent()->GetName()) == 0);
			CHECK(theirs->GetVersion() == ours.GetVersion());
		};
		compare(TLineMaterial::m_sClass, "?m_sClass@TLineMaterial@Toshi@@2VTClass@2@A");
		compare(TLineMesh::m_sClass, "?m_sClass@TLineMesh@Toshi@@2VTClass@2@A");
		compare(TLineMaterialHAL::m_sClass, "?m_sClass@TLineMaterialHAL@Toshi@@2VTClass@2@A");
		compare(TLineMeshHAL::m_sClass, "?m_sClass@TLineMeshHAL@Toshi@@2VTClass@2@A");
		compare(TLineShaderHAL::m_sClass, "?m_sClass@TLineShaderHAL@Toshi@@2VTClass@2@A");
	}
}

#endif

#include "renderd3d/D3DRenderer.h"
#include "toshi/renderd3d/TRenderContextD3D.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

class ProtectedFunctions : public TRenderD3DInterface
{
public:
	using TRenderD3DInterface::SetDefaultRenderStates;

	// Ours, not the one in the vtable of the renderer it is called on.
	void DrawIndexed(PRIMITIVETYPE type, unsigned int numVertices, unsigned int numPrimitives,
	                 const unsigned short* indices, const void* vertices, unsigned short stride)
	{
		TRenderD3DInterface::RenderIndexPrimitive(type, numVertices, numPrimitives, indices, vertices, stride);
	}
};

} // namespace

TEST_SUITE("TRenderContextD3D")
{
	TEST_CASE("perspective")
	{
		D3DRenderer renderer;
		TRenderContextD3D context(*renderer.Get());
		context.SetViewportParameters({0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f});
		context.SetProjectionParameters({320.0f, 240.0f, 320.0f, 240.0f, 1.0f, 101.0f});
		s_aLog.clear();
		context.Update();
		CHECK(s_aLog.size() == 2); // the view and the projection matrix
		const TMatrix44& matrix = context.GetViewProjectionMatrix();
		CHECK(matrix(0, 0) == 1.0f);
		CHECK(matrix(1, 1) == -1.0f);
		CHECK(matrix(2, 0) == 0.0f);
		CHECK(matrix(2, 3) == 1.0f);
		CHECK(context.GetViewPlanes()[5].d == 101.0f);
		CHECK(context.GetViewPlanes()[0].x < 0.0f); // facing outwards, to the left
	}
}

TEST_SUITE("TRenderContextD3D (differential)" * doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	TEST_CASE("Update")
	{
		const GamePrecisionScope precision;
		InputGenerator random(1);
		for (int i = 0; i < 3000; ++i)
		{
			const TRenderContext::VIEWPORTPARAMS viewport = {random.NextFloat(0.0f, 100.0f),
			                                                 random.NextFloat(0.0f, 100.0f),
			                                                 random.NextFloat(1.0f, 2000.0f),
			                                                 random.NextFloat(1.0f, 2000.0f),
			                                                 0.0f,
			                                                 1.0f};
			const TRenderContext::PROJECTIONPARAMS projection = {
			    random.NextFloat(-100.0f, 2000.0f), random.NextFloat(-100.0f, 2000.0f),
			    random.NextFloat(1.0f, 3000.0f),    random.NextFloat(1.0f, 3000.0f),
			    random.NextFloat(0.01f, 10.0f),     random.NextFloat(11.0f, 5000.0f)};
			const auto type = static_cast<TRenderContext::PROJTYPE>(random.NextInt(0, 1));
			const auto run = [&](bool original)
			{
				D3DRenderer renderer;
				TRenderContextD3D context(*renderer.Get());
				context.SetProjType(type);
				context.SetViewportParameters(viewport);
				context.SetProjectionParameters(projection);
				s_aLog.clear();
				D3DSide(original).Call(&TRenderContextD3D::Update, "?Update@TRenderContextD3D@Toshi@@UAEXXZ", &context);
				for (int plane = 0; plane < 6; ++plane)
				{
					LogBits("view plane ", context.GetViewPlanes()[plane]);
					LogBits("guard plane ", context.GetGuardPlanes()[plane]);
				}
				return std::move(s_aLog);
			};
			REQUIRE(run(true) == run(false));
		}
	}

	TEST_CASE("renderer functions")
	{
		InputGenerator random(1);
		D3DRenderer renderer;
		TRenderD3DInterface* object = renderer.Get();
		TRenderContextD3D context(*object);
		renderer.SetCurrentRenderContext(&context);
		context.SetViewportParameters({0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f});
		context.SetProjectionParameters({320.0f, 240.0f, 320.0f, 240.0f, 1.0f, 101.0f});
		context.Update();
		for (int i = 0; i < 500; ++i)
		{
			unsigned int numbers[12];
			for (unsigned int& number : numbers)
				number = static_cast<unsigned int>(random.NextInt(0, 7));
			const float depth = random.NextFloat(-0.5f, 1.5f);
			const auto run = [&](bool original)
			{
				const D3DSide side(original);
				s_aLog.clear();
				side.Call(&TRenderD3DInterface::Clear, "?Clear@TRenderD3DInterface@Toshi@@QAEXIIIIIEEEMI@Z", object, 1u,
				          2u, 3u, 4u, numbers[0], static_cast<unsigned char>(numbers[1] * 30),
				          static_cast<unsigned char>(numbers[2] * 30), static_cast<unsigned char>(numbers[3] * 30),
				          depth, numbers[4]);
				side.Call(&ProtectedFunctions::SetDefaultRenderStates,
				          "?SetDefaultRenderStates@TRenderD3DInterface@Toshi@@IAEXXZ", object);
				side.Call(&TRenderD3DInterface::SetTextureAddressMode,
				          "?SetTextureAddressMode@TRenderD3DInterface@Toshi@@QAEXII@Z", object, numbers[5], numbers[6]);
				side.Call(&TRenderD3DInterface::SetTextureColorStage,
				          "?SetTextureColorStage@TRenderD3DInterface@Toshi@@QAEXIIII@Z", object, numbers[7], numbers[8],
				          numbers[9], numbers[10]);
				side.Call(&TRenderD3DInterface::SetTextureAlphaStage,
				          "?SetTextureAlphaStage@TRenderD3DInterface@Toshi@@QAEXIIII@Z", object, numbers[7], numbers[8],
				          numbers[9], numbers[10]);
				return std::move(s_aLog);
			};
			REQUIRE(run(true) == run(false));
		}
	}

	TEST_CASE("RenderIndexPrimitive")
	{
		const unsigned short indices[] = {0, 1, 2, 3};
		const float vertices[16] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
		std::vector<std::string> logs[2];
		for (const bool original : {true, false})
		{
			D3DRenderer renderer;
			TRenderContextD3D context(*renderer.Get());
			renderer.SetCurrentRenderContext(&context);
			context.SetViewportParameters({0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f});
			context.SetProjectionParameters({320.0f, 240.0f, 320.0f, 240.0f, 1.0f, 101.0f});
			context.Update();
			s_aLog.clear();
			for (int type = 0; type < 6; ++type) // the vertex shader is only created the first time
			{
				D3DSide(original).Call(&ProtectedFunctions::DrawIndexed,
				                       "?RenderIndexPrimitive@TRenderD3DInterface@Toshi@@UAEXW4PRIMITIVETYPE@"
				                       "TRenderInterface@2@IIPBGPBXG@Z",
				                       static_cast<ProtectedFunctions*>(renderer.Get()),
				                       static_cast<TRenderInterface::PRIMITIVETYPE>(type), 4u, 2u, indices, vertices,
				                       static_cast<unsigned short>(16));
			}
			logs[original] = std::move(s_aLog);
		}
		CHECK(logs[0].size() == 1 + 6 * 5);
		CHECK(logs[0] == logs[1]);
	}
}

#include "render/SceneFixtures.h"
#include "toshi/kernel/math/TMath.h"

#include <cstring>
#include <doctest/doctest.h>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

class LogNode : public TSceneObject
{
public:
	// The original only recurses into what is one of its own scene objects.
	inline static TClass* s_pClass = &TSceneObject::m_sClass;
	TClass& GetClass() const override { return *s_pClass; }

	bool Update(TScene& scene) override
	{
		s_aLog.push_back(std::string("update ") + GetName());
		return TSceneObject::Update(scene);
	}
	bool Render(TScene& scene) override
	{
		s_aLog.push_back(std::string("render ") + GetName());
		return TSceneObject::Render(scene);
	}
};

FakeClass<LogNode> s_oLogNodeClass("TLogNode", TSceneObject::m_sClass);

TScene* CreateScene(TRenderInterface& renderer)
{
	auto* scene = static_cast<TScene*>(renderer.CreateResource(&TScene::m_sClass, "scene", nullptr));
	scene->Create();
	return scene;
}

} // namespace

TEST_SUITE("TScene")
{
	TEST_CASE("cameras render the scene into their viewports")
	{
		SceneRenderer renderer;
		s_aLog.clear();
		TScene* scene = CreateScene(renderer);
		CHECK(scene->IsCreated());
		CHECK(std::string(scene->GetDefaultCamera(TScene::DEFCAMERA_USER)->GetName()) == "CamUser");
		auto* node = static_cast<TSceneObject*>(renderer.CreateResource(&s_oLogNodeClass, "node", scene));
		auto* child = static_cast<TSceneObject*>(renderer.CreateResource(&s_oLogNodeClass, "child", node));

		TViewport* viewport = scene->CreateViewport("view", nullptr, true);
		CHECK(viewport->Parent() == scene->GetViewportRoot());
		CHECK(s_aLog == std::vector<std::string>{"default handlers"});
		CHECK(viewport->GetWidth() == -1.0f);
		TCameraObject* camera = scene->GetDefaultCamera(TScene::DEFCAMERA_LEFT);
		CHECK(camera->SetViewport(viewport) == viewport);
		CHECK(camera->Parent() == camera->GetTransformObject());

		s_aLog.clear();
		scene->Update(1.0f);
		scene->Render();
		CHECK(s_aLog.empty()); // not between Begin and End
		scene->Begin();
		scene->Update(0.5f);
		scene->Update(0.25f);
		CHECK(s_aLog == std::vector<std::string>{"update node", "update child", "update node", "update child"});
		CHECK(scene->GetAbsoluteTime() == 0.75f);
		CHECK(scene->GetDeltaTime() == 0.25f);
		s_aLog.clear();
		scene->Render();
		REQUIRE(s_aLog.size() == 7);
		CHECK(s_aLog[5] == "render node");
		CHECK(s_aLog[6] == "render child");
		CHECK(viewport->GetWidth() == 1024.0f);
		CHECK(viewport->GetHeight() == 768.0f);
		CHECK(viewport->GetRenderContext()->GetProjectionParameters().fCentreX == 512.0f);
		CHECK(scene->GetCurrentCamera() == nullptr);

		child->SetFlags(0);
		viewport->Enable(false);
		s_aLog.clear();
		scene->Render();
		CHECK(s_aLog.empty());
		viewport->Enable(true);
		scene->Render();
		CHECK(s_aLog.back() == "render node");
		camera->Enable(false);
		s_aLog.clear();
		scene->Render();
		CHECK(s_aLog.empty());
		scene->End();
		CHECK(scene->GetSceneStamp() == 1);
	}

	TEST_CASE("transforms")
	{
		TTransformObject transform;
		CHECK(transform.GetMode() == TTransformData::MODE_QUATERNION);
		TMatrix44 matrix;
		transform.GetLocalMatrix(matrix);
		CHECK(std::memcmp(&matrix, &TMatrix44::IDENTITY, sizeof(matrix)) == 0);
		transform.SetTranslate(TVector3(1.0f, 2.0f, 3.0f));
		transform.SetScale(2.0f);
		transform.GetLocalMatrix(matrix);
		CHECK(matrix(0, 0) == 2.0f);
		CHECK(matrix(3, 1) == 2.0f);
		transform.SetMatrix(matrix);
		transform.SetTranslate(TVector3(5.0f, 6.0f, 7.0f));
		CHECK(transform.GetMatrix()(3, 2) == 7.0f);
		CHECK(transform.GetTranslate().x == 5.0f);
		const TTransformObject copy(transform);
		TTransformObject assigned;
		assigned = copy;
		CHECK(assigned.GetMode() == TTransformData::MODE_MATRIX);
		CHECK(assigned.GetTranslate().z == 7.0f);
	}

	TEST_CASE("the matrix stack stays within its bounds")
	{
		SceneRenderer renderer;
		SceneContext context(renderer);
		renderer.SetCurrentRenderContext(&context);
		TScene* scene = CreateScene(renderer);
		auto* transform =
		    static_cast<TTransformObject*>(renderer.CreateResource(&TTransformObject::m_sClass, "transform", scene));
		transform->SetTranslate(TVector3(1.0f, 0.0f, 0.0f));
		scene->Begin();
		for (int i = 0; i < 30; ++i)
			transform->Push(*scene);
		CHECK(scene->GetDeltaTime() == 0.0f);
		for (int i = 0; i < 30; ++i)
			transform->Pop(*scene);
		CHECK(scene->GetRenderMatrixStack().Top()(3, 0) == 0.0f);
		transform->Pop(*scene);
		CHECK(scene->GetRenderMatrixStack().Top()(3, 0) == 0.0f);
		renderer.SetCurrentRenderContext(nullptr);
	}

	TEST_CASE("camera limits")
	{
		TCameraObject camera;
		CHECK(camera.GetFOV() == doctest::Approx(TMath::PI / 2.0f));
		camera.SetFOV(0.0f);
		CHECK(camera.GetFOV() == doctest::Approx(TMath::PI / 180.0f));
		camera.SetFOV(10.0f);
		CHECK(camera.GetFOV() == doctest::Approx(TMath::PI));
		CHECK(camera.SetProjectionCentreX(2.0f) == 0.5f);
		CHECK(camera.SetProjectionCentreX(-2.0f) == 1.0f);
		CHECK(camera.GetProjectionCentreX() == 0.0f);
	}

	TEST_CASE("handlers belong to the viewport")
	{
		static int s_iDeleted;
		s_iDeleted = 0;
		class Handler : public TViewport::THandler
		{
		public:
			using THandler::THandler;
			~Handler() override { ++s_iDeleted; }
		};
		{
			TViewport viewport;
			auto* handler = new Handler(viewport);
			new Handler(viewport);
			CHECK(&handler->GetViewport() == &viewport);
			CHECK(viewport.GetHandlers().Count() == 2);
			viewport.DeleteHandlers();
			CHECK(s_iDeleted == 2);
			new Handler(viewport);
		}
		CHECK(s_iDeleted == 3);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

// Adds a random node with children below `parent`.
void AddNodes(const Side& side, TRenderInterface& renderer, TResource* parent, InputGenerator& random, int depth)
{
	const int count = random.NextInt(1, 3);
	for (int i = 0; i < count; ++i)
	{
		TSceneObject* node = nullptr;
		switch (random.NextInt(0, 5))
		{
		case 0:
		{
			auto* light = side.Create<TLightingNode>(renderer, "light", parent);
			node = light;
			side.Call(&TLightingNode::SetLightDirectionMatrix,
			          "?SetLightDirectionMatrix@TLightingNode@Toshi@@QAEXABVTMatrix44@2@@Z", light,
			          RandomMatrix(random));
			side.Call(&TLightingNode::SetLightColourMatrix,
			          "?SetLightColourMatrix@TLightingNode@Toshi@@QAEXABVTMatrix44@2@@Z", light, RandomMatrix(random));
			const float red = random.NextFloat(0.0f, 1.0f);
			side.Call(static_cast<void (TLightingNode::*)(float, float, float)>(&TLightingNode::SetAmbientColour),
			          "?SetAmbientColour@TLightingNode@Toshi@@QAEXMMM@Z", light, red, 0.5f, 0.25f);
			break;
		}
		case 1:
			node = static_cast<TSceneObject*>(renderer.CreateResource(&s_oLogNodeClass, "log", parent));
			break;
		case 2:
			renderer.CreateResource(&TNullResource::m_sClass, "other", parent); // not a scene object
			break;
		default:
		{
			auto* transform = side.Create<TTransformObject>(renderer, "transform", parent);
			node = transform;
			RandomizeTransform(side, transform, random);
			auto* mesh = side.Create<TSceneSysMesh>(renderer, "mesh", transform);
			side.Call(&TSceneSysMesh::SetMesh, "?SetMesh@TSceneSysMesh@Toshi@@QAE_NPAVTMesh@2@@Z", mesh,
			          static_cast<TMesh*>(renderer.CreateResource(&s_oLogMeshClass, "log mesh", nullptr)));
		}
		}
		if (node == nullptr)
			continue;
		if (random.NextInt(0, 9) == 0)
			side.Call(&TSceneObject::SetFlags, "?SetFlags@TSceneObject@Toshi@@QAEII@Z", node, 1u);
		if (depth > 0)
			AddNodes(side, renderer, node, random, depth - 1);
	}
}

std::vector<std::string> RunScene(bool original, unsigned int seed)
{
	const Side side(original);
	InputGenerator random(seed);
	SceneRenderer renderer;
	if (original) // the original's cameras ask this one for the aspect ratio
	{
		*OriginalRender<TRenderInterface**>("?s_Interface@TRenderInterface@Toshi@@0PAV12@A") = &renderer;
		LogNode::s_pClass = OriginalRender<TClass*>("?m_sClass@TSceneObject@Toshi@@2VTClass@2@A");
	}
	s_aLog.clear();
	auto* scene = side.Create<TScene>(renderer, "scene", nullptr);
	scene->Create();
	side.Call(static_cast<void (TScene::*)(float, float, float)>(&TScene::SetAmbientColour),
	          "?SetAmbientColour@TScene@Toshi@@QAEXMMM@Z", scene, 0.1f, 0.2f, 0.3f);
	AddNodes(side, renderer, scene, random, 3);

	const int viewports = random.NextInt(1, 3);
	for (int i = 0; i < viewports; ++i)
	{
		TViewport* viewport =
		    side.Call(&TScene::CreateViewport, "?CreateViewport@TScene@Toshi@@QAEPAVTViewport@2@PBDPAVTResource@2@_N@Z",
		              scene, "view", nullptr, i == 0);
		const auto set = [&](float (TViewport::*ours)(float), const char* name, float value)
		{
			const std::string symbol = std::string("?") + name + "@TViewport@Toshi@@QAEMM@Z";
			LogBits(name, side.Call(ours, symbol.c_str(), viewport, value));
		};
		set(&TViewport::SetX, "SetX", random.NextFloat(0.0f, 100.0f));
		set(&TViewport::SetY, "SetY", random.NextFloat(0.0f, 100.0f));
		if (i != 0)
			set(&TViewport::SetWidth, "SetWidth", random.NextFloat(10.0f, 1600.0f));
		if (i != 1)
			set(&TViewport::SetHeight, "SetHeight", random.NextFloat(10.0f, 1200.0f));
		set(&TViewport::SetMinZ, "SetMinZ", random.NextFloat(0.0f, 0.5f));
		set(&TViewport::SetMaxZ, "SetMaxZ", random.NextFloat(0.5f, 1.0f));
		TCameraObject* camera = side.Call(&TScene::GetDefaultCamera,
		                                  "?GetDefaultCamera@TScene@Toshi@@QAEPAVTCameraObject@2@W4DEFCAMERA@12@@Z",
		                                  scene, static_cast<TScene::DEFCAMERA>(i));
		RandomizeCamera(side, camera, random);
		side.Call(&TCameraObject::SetViewport, "?SetViewport@TCameraObject@Toshi@@QAEPAVTViewport@2@PAV32@@Z", camera,
		          viewport);
	}

	for (int frame = 0; frame < 3; ++frame)
	{
		side.Call(&TScene::Begin, "?Begin@TScene@Toshi@@QAE_NXZ", scene);
		side.Call(&TScene::Update, "?Update@TScene@Toshi@@QAE_NM@Z", scene, random.NextFloat(0.0f, 0.1f));
		side.Call(&TScene::Render, "?Render@TScene@Toshi@@QAE_NXZ", scene);
		side.Call(&TScene::Recurse, "?Recurse@TScene@Toshi@@QAE_NM@Z", scene, 0.0f);
		side.Call(&TScene::End, "?End@TScene@Toshi@@QAE_NXZ", scene);
	}
	// Everything between the resource and the viewport root: counters, times and the matrix stack's index.
	const auto* bytes = reinterpret_cast<const unsigned char*>(scene);
	for (std::size_t offset = 0x30; offset < 0x54; offset += 4)
	{
		if (offset != 0x40) // a bool and padding
			LogBits("scene ", *reinterpret_cast<const unsigned int*>(bytes + offset));
	}
	const std::vector<std::string> log = s_aLog;
	scene->DestroyResource();
	renderer.FlushDyingResources();
	if (original)
	{
		*OriginalRender<TRenderInterface**>("?s_Interface@TRenderInterface@Toshi@@0PAV12@A") = nullptr;
		LogNode::s_pClass = &TSceneObject::m_sClass;
	}
	return log;
}

} // namespace

TEST_SUITE("TScene (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("random scenes")
	{
		const GamePrecisionScope precision;
		std::size_t meshes = 0;
		for (unsigned int seed = 1; seed <= 150; ++seed)
		{
			INFO("seed ", seed);
			const std::vector<std::string> theirs = RunScene(true, seed);
			const std::vector<std::string> ours = RunScene(false, seed);
			REQUIRE(theirs.size() == ours.size());
			for (std::size_t i = 0; i < ours.size(); ++i)
			{
				INFO("line ", i);
				REQUIRE(theirs[i] == ours[i]);
				meshes += ours[i].rfind("mesh ", 0) == 0 ? 1 : 0;
			}
		}
		CHECK(meshes > 1000);
	}
}

#endif

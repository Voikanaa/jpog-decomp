#pragma once

// What the tests of the scene graph and of models share: a renderer that logs what is drawn with what, and
// calls of the original's functions or of ours.

#include "render/FakeRenderer.h"
#include "render/OriginalRender.h"
#include "support/FloatCompare.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TScene.h"

#include <string>
#include <utility>

namespace jpog::test
{

template <class T> void LogBits(const char* what, const T& value)
{
	std::string line = what;
	const auto* bytes = reinterpret_cast<const unsigned char*>(&value);
	for (std::size_t i = 0; i < sizeof(T); ++i)
	{
		line += "0123456789ABCDEF"[bytes[i] >> 4];
		line += "0123456789ABCDEF"[bytes[i] & 15];
	}
	s_aLog.push_back(line);
}

class DisplayDevice : public Toshi::TRenderAdapter::Mode::Device, public Toshi::TRenderAdapter::Mode
{
public:
	Mode* GetMode() const override { return const_cast<DisplayDevice*>(this); }
	int Unknown2() const override { return 0; }
	const char* GetTypeString() const override { return "HAL"; }
	bool IsSoftware() const override { return false; }
	bool CanRenderWindowed() const override { return true; }
	bool SupportsHardwareTransfomations() const override { return true; }
	bool IsDepthStencilFormatSupported(DEPTHSTENCILFORMAT) const override { return true; }

	void* Unknown1() const override { return nullptr; }
	int GetIndex() const override { return 0; }
	unsigned int GetWidth() const override { return 1024; }
	unsigned int GetHeight() const override { return 768; }
	bool Is32Bit() const override { return true; }
	bool Is16Bit() const override { return false; }
	unsigned int GetRefreshRate() const override { return 60; }
	Toshi::TRenderAdapter::Mode::Device* GetDevice(int) override { return this; }
};

class SceneContext : public FakeRenderContext
{
public:
	using FakeRenderContext::FakeRenderContext;
	void Update() override
	{
		LogBits("projection ", GetProjectionParameters());
		LogBits("viewport ", GetViewportParameters());
		LogBits("projection type ", GetProjType());
		LogBits("world-view ", GetWorldViewMatrix());
		LogBits("model-view ", GetModelViewMatrix());
	}
};

class SceneRenderer : public FakeRenderer
{
public:
	Toshi::TRenderAdapter::Mode::Device* GetCurrentDevice() const override
	{
		static DisplayDevice device;
		return &device;
	}
	Toshi::TRenderContext* CreateRenderContext() override { return new SceneContext(*this); }
	void ConnectDefaultViewportHandlers(Toshi::TViewport&) override { s_aLog.push_back("default handlers"); }
	float GetPixelAspectRatio() override { return 1.1f; }
};

// Logs what it is drawn with.
class LogMesh : public Toshi::TMesh
{
public:
	bool Render() override
	{
		Toshi::TRenderContext* context = GetRenderer()->GetCurrentRenderContext();
		LogBits("mesh ", context->GetModelViewMatrix());
		LogBits("ambient ", context->GetAmbientColour());
		LogBits("light ", GetRenderer()->GetLightDirectionMatrix());
		LogBits("light colour ", GetRenderer()->GetLightColourMatrix());
		return true;
	}
};

inline FakeClass<LogMesh> s_oLogMeshClass("TLogMesh", Toshi::TMesh::m_sClass);

#if JPOG_HAS_ORIGINAL_MODULES

// Calls a function of the original DLL or the same one of ours.
class Side
{
public:
	explicit Side(bool original) : m_bOriginal(original) {}

	template <class Class, class Result, class... Parameters, class... Arguments>
	Result Call(Result (Class::*ours)(Parameters...), const char* theirs, Class* object, Arguments&&... arguments) const
	{
		if (m_bOriginal)
			return OriginalRender<Method<Result, Parameters...>>(theirs)(object, std::forward<Arguments>(arguments)...);
		return (object->*ours)(std::forward<Arguments>(arguments)...);
	}

	// Creates a resource of the original's class or of ours.
	template <class Class>
	Class* Create(Toshi::TRenderInterface& renderer, const char* name, Toshi::TResource* parent) const
	{
		const Toshi::TClass* type = &Class::m_sClass;
		if (m_bOriginal)
		{
			const std::string symbol = std::string("?m_sClass@") + type->GetName() + "@Toshi@@2VTClass@2@A";
			type = OriginalRender<const Toshi::TClass*>(symbol.c_str());
		}
		return static_cast<Class*>(renderer.CreateResource(type, name, parent));
	}

private:
	bool m_bOriginal;
};

inline Toshi::TVector3 RandomVector(InputGenerator& random, float size)
{
	const float x = random.NextFloat(-size, size);
	const float y = random.NextFloat(-size, size);
	const float z = random.NextFloat(-size, size);
	return {x, y, z};
}

inline Toshi::TMatrix44 RandomMatrix(InputGenerator& random)
{
	Toshi::TMatrix44 matrix;
	for (unsigned int row = 0; row < 4; ++row)
	{
		for (unsigned int column = 0; column < 4; ++column)
			matrix(row, column) = random.NextFloat(-2.0f, 2.0f);
	}
	return matrix;
}

inline void RandomizeTransform(const Side& side, Toshi::TTransformObject* transform, InputGenerator& random)
{
	using Transform = Toshi::TTransformObject;
	using Data = Toshi::TTransformData;
	switch (random.NextInt(0, 3))
	{
	case 0:
	{
		Toshi::TQuaternion quat(RandomVector(random, 1.0f), random.NextFloat(-3.0f, 3.0f));
		side.Call(&Transform::SetQuat, "?SetQuat@TTransformObject@Toshi@@QAEXABVTQuaternion@2@@Z", transform, quat);
		break;
	}
	case 1:
		side.Call(&Transform::SetMatrix, "?SetMatrix@TTransformObject@Toshi@@QAEXABVTMatrix44@2@@Z", transform,
		          RandomMatrix(random));
		break;
	default:
	{
		const auto axis = [&] { return static_cast<Data::EROT>(random.NextInt(0, 3)); }; // 3 is none
		const Data::EROT first = axis(), second = axis(), third = axis();
		side.Call(&Transform::SetEulerOrder, "?SetEulerOrder@TTransformObject@Toshi@@QAEXW4EROT@TTransformData@2@00@Z",
		          transform, first, second, third);
		side.Call(&Transform::SetEuler, "?SetEuler@TTransformObject@Toshi@@QAEXABVTVector3@2@@Z", transform,
		          RandomVector(random, 4.0f));
	}
	}
	side.Call(&Transform::SetTranslate, "?SetTranslate@TTransformObject@Toshi@@QAEXABVTVector3@2@@Z", transform,
	          RandomVector(random, 100.0f));
	side.Call(static_cast<void (Transform::*)(const Toshi::TVector3&)>(&Transform::SetScale),
	          "?SetScale@TTransformObject@Toshi@@QAEXABVTVector3@2@@Z", transform, RandomVector(random, 3.0f));
	Toshi::TMatrix44 matrix;
	transform->GetLocalMatrix(matrix); // virtual, so it is the right side's
	LogBits("local ", matrix);
	LogBits("translate ", side.Call(&Transform::GetTranslate,
	                                "?GetTranslate@TTransformObject@Toshi@@QAEABVTVector3@2@XZ", transform));
}

inline void RandomizeCamera(const Side& side, Toshi::TCameraObject* camera, InputGenerator& random)
{
	using Camera = Toshi::TCameraObject;
	const auto set = [&](float (Camera::*ours)(float), const char* name, float value)
	{
		const std::string symbol = std::string("?") + name + "@TCameraObject@Toshi@@QAEMM@Z";
		LogBits(name, side.Call(ours, symbol.c_str(), camera, value));
	};
	set(&Camera::SetNear, "SetNear", random.NextFloat(0.1f, 10.0f));
	set(&Camera::SetFar, "SetFar", random.NextFloat(20.0f, 1000.0f));
	set(&Camera::SetFOV, "SetFOV", random.NextFloat(-0.5f, 4.0f));
	set(&Camera::SetProjectionCentreX, "SetProjectionCentreX", random.NextFloat(-0.5f, 1.5f));
	set(&Camera::SetProjectionCentreY, "SetProjectionCentreY", random.NextFloat(-0.5f, 1.5f));
	side.Call(&Camera::SetFOVMode, "?SetFOVMode@TCameraObject@Toshi@@QAE?AW4FOVMODE@12@W4312@@Z", camera,
	          static_cast<Camera::FOVMODE>(random.NextInt(0, 1)));
	side.Call(&Camera::SetProjType, "?SetProjType@TCameraObject@Toshi@@QAEXW4PROJTYPE@12@@Z", camera,
	          static_cast<Camera::PROJTYPE>(random.NextInt(0, 2)));
	side.Call(&Camera::Enable, "?Enable@TCameraObject@Toshi@@QAE_N_N@Z", camera, random.NextInt(0, 5) != 0);
	RandomizeTransform(side,
	                   side.Call(&Camera::GetTransformObject,
	                             "?GetTransformObject@TCameraObject@Toshi@@QAEPAVTTransformObject@2@XZ", camera),
	                   random);
}

#endif

} // namespace jpog::test

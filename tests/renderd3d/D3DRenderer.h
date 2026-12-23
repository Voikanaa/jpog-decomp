#pragma once

// A renderer for the tests of the Direct3D 8 renderer's parts, which draws on a FakeDevice.

#include "render/SceneFixtures.h"
#include "renderd3d/FakeDevice.h"
#include "support/OriginalModule.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

namespace jpog::test
{

// Laid out like the start of TRenderD3DInterface, as far as its device.
class D3DRenderer : public SceneRenderer
{
public:
	Toshi::TRenderD3DInterface* Get() { return reinterpret_cast<Toshi::TRenderD3DInterface*>(this); }
	FakeDevice& GetFakeDevice() { return m_oDevice; }

private:
	IDirect3D8* m_pD3D = nullptr;
	IDirect3DDevice8* m_pDevice = &m_oDevice;
	FakeDevice m_oDevice;
};

static_assert(sizeof(SceneRenderer) == 0x174);

// Calls a function of the original TRenderD3DInterface.dll or the same one of ours.
class D3DSide
{
public:
	explicit D3DSide(bool original) : m_bOriginal(original) {}

	bool IsOriginal() const { return m_bOriginal; }

	template <class Class, class Result, class... Parameters, class... Arguments>
	Result Call(Result (Class::*ours)(Parameters...), const char* theirs, Class* object, Arguments&&... arguments) const
	{
		if (!m_bOriginal)
			return (object->*ours)(std::forward<Arguments>(arguments)...);
		const auto function = OriginalModule::TRenderD3DInterface().Get<Method<Result, Parameters...>>(theirs);
		REQUIRE_MESSAGE(function != nullptr, "export not found: " << doctest::String(theirs));
		return function(object, std::forward<Arguments>(arguments)...);
	}

private:
	bool m_bOriginal;
};

} // namespace jpog::test

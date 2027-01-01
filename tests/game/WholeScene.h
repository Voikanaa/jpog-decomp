#pragma once

// The scene of the fake renderers is an empty resource. With this it is a real one; derive a fixture from
// WholeSceneClass before the renderer is created.

#include "render/FakeRenderer.h"
#include "toshi/render/TScene.h"

namespace jpog::test
{

class WholeScene : public Toshi::TScene
{
};

// The class registered last is the one the renderer finds.
struct WholeSceneClass
{
	WholeSceneClass() { static FakeClass<WholeScene> s_oClass("TScene", Toshi::TResource::m_sClass); }
};

} // namespace jpog::test

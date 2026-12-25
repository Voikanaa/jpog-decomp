#include "game/AWallSceneNode.h"

#include "game/AWallManager.h"
#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_CLASS(AWallSceneNode, TSceneObject)

AWallSceneNode::AWallSceneNode() = default;

AWallSceneNode::~AWallSceneNode() = default;

bool AWallSceneNode::Update(TScene& scene)
{
	return TSceneObject::Update(scene);
}

bool AWallSceneNode::Render(TScene& scene)
{
	if (AWallManager* walls = AWallManager::GetWallManager())
		walls->RenderScene(scene);
	return TSceneObject::Render(scene);
}

} // namespace Toshi

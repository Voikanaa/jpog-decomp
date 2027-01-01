#include "game/ATreeSceneNode.h"

#include "game/AParkManager.h"
#include "game/ATreeManager.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

JPOG_DEFINE_CLASS(ATreeSceneNode, TSceneObject)

ATreeSceneNode::ATreeSceneNode() = default;

ATreeSceneNode::~ATreeSceneNode() = default;

bool ATreeSceneNode::Update(TScene& scene)
{
	return TSceneObject::Update(scene);
}

bool ATreeSceneNode::Render(TScene& scene)
{
	AParkManager::GetTreeManager()->RenderScene(scene);
	return TSceneObject::Render(scene);
}

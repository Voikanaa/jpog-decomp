#pragma once

#include "game/DeclareClass.h"
#include "toshi/render/TSceneObject.h"

namespace Toshi
{

// The place of the trees in the scene (SimJP.exe): draws those of the ATreeManager, then its children.
class ATreeSceneNode : public TSceneObject
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ATreeSceneNode();
	~ATreeSceneNode() override;

	bool Update(TScene& scene) override;
	bool Render(TScene& scene) override;
};

} // namespace Toshi

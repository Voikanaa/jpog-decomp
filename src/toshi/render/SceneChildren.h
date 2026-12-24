#pragma once

// Walks the scene objects below a resource (private to toshi_render).

#include "toshi/render/TSceneObject.h"

namespace Toshi
{

// Calls `function` for each child that is a scene object, and returns how many children are not.
// `function` may destroy its child.
template <class Function> unsigned int ForEachSceneChild(const TResource& parent, const Function& function)
{
	unsigned int others = 0;
	TResource* first = parent.Child();
	for (TResource* child = first; child != nullptr;)
	{
		TResource* next = child->Next() != first ? child->Next() : nullptr;
		if (child->IsSceneObject())
			function(static_cast<TSceneObject&>(*child));
		else
			++others;
		child = next;
	}
	return others;
}

} // namespace Toshi

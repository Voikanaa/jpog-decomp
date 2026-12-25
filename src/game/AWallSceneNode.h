#pragma once

#include "common/abi.h"
#include "toshi/render/TSceneObject.h"

namespace Toshi
{

// Draws the fences as a part of the park's scene (SimJP.exe).
class AWallSceneNode : public TSceneObject
{
public:
	AWallSceneNode();
	~AWallSceneNode() override;

	TClass& GetClass() const override;
	static TClass m_sClass;

	bool Update(TScene& scene) override;
	bool Render(TScene& scene) override;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

} // namespace Toshi
